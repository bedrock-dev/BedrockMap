#include "export/mapexporter.h"

#include <rhi/qrhi_platform.h>

#include <QDateTime>
#include <QDir>
#include <QOffscreenSurface>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <condition_variable>
#include <future>

#include "gpu/offscreenrenderer.h"
#include "io/documentio.h"
#include "loader/asynclevelloader.h"
#include "loguru/loguru.hpp"
#include "maptilewriter.h"

namespace {
    QString writeMapPng(const QUrl& url, OffscreenRenderer& renderer, const MapExportRequest& request, MapExportProgress& progress) {
        QString failure;
        int row = 0;
        // The QRhi stays on its owning thread. The encoder consumes one strip
        // while we render the next, with no backlog of uncompressed strips.
        QElapsedTimer total;
        total.start();
        std::mutex mutex;
        std::condition_variable changed;
        QImage ready;
        bool finished = false;
        io::DocumentIo::PngTimings png;
        qint64 encoderWait = 0;
        auto close = [&] {
            std::lock_guard lock(mutex);
            finished = true;
            changed.notify_all();
        };
        auto encoder = std::async(std::launch::async, [&] {
            auto guard = qScopeGuard(close);
            // Magnified terrain repeats rows. Up encodes those runs as zeros
            // without evaluating every PNG filter on every scanline.
            using Filter = io::DocumentIo::PngFilter;
            const auto filter = request.output.pixelsPerChunk >= 16 * 16 ? Filter::Up : Filter::Adaptive;
            return io::DocumentIo::writePngStrips(
                url, request.size,
                [&] {
                    QElapsedTimer wait;
                    wait.start();
                    std::unique_lock lock(mutex);
                    changed.wait(lock, [&] { return finished || !ready.isNull(); });
                    encoderWait += wait.nsecsElapsed();
                    auto strip = std::exchange(ready, QImage{});
                    changed.notify_one();
                    return strip;
                },
                progress.canceled, filter, progress.timings ? &png : nullptr);
        });
        {
            auto guard = qScopeGuard(close);
            while (row < request.size.height() && !progress.canceled) {
                std::unique_lock lock(mutex);
                changed.wait(lock, [&] { return finished || ready.isNull(); });
                if (finished) break;
                lock.unlock();
                QImage strip(request.size.width(), std::min(renderer.blockHeight(), request.size.height() - row), QImage::Format_RGBA8888);
                if (strip.isNull()) break;
                strip.fill(request.output.transparent ? Qt::transparent : Qt::white);
                failure = renderer.renderInto({0, row}, strip);
                if (!failure.isEmpty() || progress.canceled) break;
                row += strip.height();

                lock.lock();
                ready = std::move(strip);
                changed.notify_one();
            }
        }
        auto error = encoder.get();
        if (auto* stats = progress.timings) {
            stats->encode += png.encodeNs;
            stats->write += png.writeNs;
            stats->encoderWait += png.waitNs;
        }
        LOG_F(INFO, "Map PNG: total=%lld ms, PNG active=%lld ms", total.elapsed(), (total.nsecsElapsed() - encoderWait) / 1000000);
        if (!failure.isEmpty()) return failure;

        return error;
    }
}  // namespace

MapExporter::MapExporter() {
#if !defined(Q_OS_WIN) && QT_CONFIG(opengl)
    // Some platforms require native surface creation and destruction on the GUI thread.
    surface_.reset(QRhiGles2InitParams::newFallbackSurface(), [](QOffscreenSurface* fallback) {
        if (fallback) fallback->deleteLater();
    });
#endif
}

bool MapExporter::isValid() const {
#if !defined(Q_OS_WIN) && QT_CONFIG(opengl)
    if (!surface_ || !surface_->isValid()) return false;
#endif
    return true;
}

QString MapExporter::operator()(AsyncLevelLoader& loader, const MapExportJob& job, MapExportProgress& progress) const {
    if (!isValid() || !loader.isOpen()) return QCoreApplication::translate("MapExporter", "Map exporter or world is unavailable.");
    std::vector<MapExportRequest> requests;
    if (auto error = job.prepare(loader, requests); !error.isEmpty()) return error;
    const bool batch = job.forceBatch || requests.size() > 1;
    auto& fs = io::fileSystem();
    std::unique_ptr<QTemporaryDir> staging;
    QString parent;
    if (batch || job.output.tiled()) {
        parent = fs.resolveNativeDirectory(job.output.destination);
        if (parent.isEmpty()) return QCoreApplication::translate("MapExporter", "Choose a writable local folder for map export.");
        staging = std::make_unique<QTemporaryDir>(QDir(parent).filePath(QStringLiteral(".bedrockmap-XXXXXX")));
        if (!staging->isValid()) return staging->errorString();
    }
    progress.mapCount = int(requests.size());
    for (int i = 0; i < progress.mapCount; ++i) {
        if (progress.canceled) return {};
        progress.mapIndex = i;
        progress.report(0);
        const auto& request = requests[i];
        const int edge = request.output.tiled() ? request.output.tileSize : 0;
        QUrl target = job.output.destination;
        if (staging) {
            QString path = staging->path();
            if (batch) path = staging->filePath(edge ? request.id : request.id + QStringLiteral(".png"));
            target = QUrl::fromLocalFile(path);
            if (batch && edge) {
                if (auto error = fs.makeDirectory(target); !error.isEmpty()) return error;
            }
        }
        const QSize limit =
            edge ? QSize(edge, edge) : request.size.boundedTo({request.size.width(), MapOutputConfig::maxPngWidth / request.size.width()});
        QElapsedTimer init;
        if (progress.timings) init.start();
        OffscreenRenderer renderer(loader, request, progress);
        if (!renderer.initialize(surface_.get(), limit, !edge))
            return QCoreApplication::translate("OffscreenRenderer", "Could not initialize the offscreen terrain renderer.");
        if (progress.timings) progress.timings->rendererInit += init.nsecsElapsed();
        auto timings = qScopeGuard([&] { renderer.logTimings(); });
        auto error = edge ? writeMapTiles(target, loader, request, progress, renderer.workers(), requests,
                                          [&](QPoint origin, QImage& image) { return renderer.renderInto(origin, image); })
                          : writeMapPng(target, renderer, request, progress);
        if (!error.isEmpty()) return error;
    }
    if (progress.canceled) return {};
    if (staging) {
        if (batch && job.output.tiled() && job.output.leaflet) {
            const auto page = requests.front().id.toHtmlEscaped() + "/index.html";
            const auto worldName = QString::fromStdString(loader.level().dat().level_name()).toHtmlEscaped();
            const auto html = QStringLiteral(R"(<!doctype html><meta charset="utf-8"><title>%2</title>
<meta http-equiv="refresh" content="0;url=./%1"><a href="./%1">%2</a>)")
                                  .arg(page, worldName);
            const auto index = QUrl::fromLocalFile(staging->filePath("index.html"));
            if (auto error = io::DocumentIo::writeBytes(index, html.toUtf8()); !error.isEmpty()) return error;
        }
        const auto name = QStringLiteral("BedrockMap-") + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz"));
        const auto target = QUrl::fromLocalFile(QDir(parent).filePath(name));
        if (auto error = fs.rename(QUrl::fromLocalFile(staging->path()), target); !error.isEmpty()) return error;
        staging->setAutoRemove(false);
        progress.destination = target;
        LOG_F(INFO, "Map export: %s", qPrintable(target.toLocalFile()));
    } else
        progress.destination = job.output.destination;
    progress.percent = 100;
    return {};
}
