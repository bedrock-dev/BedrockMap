#include "maptilewriter.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QPainter>
#include <QScopeGuard>
#include <QSemaphore>
#include <QThreadPool>
#include <bit>
#include <mutex>

#include "io/documentio.h"
#include "json/json.hpp"
#include "loader/asynclevelloader.h"
#include "render/oblique.h"

namespace {
    class TileWriter {
        Q_DECLARE_TR_FUNCTIONS(TileWriter)
       public:
        TileWriter(AsyncLevelLoader& loader, const MapExportRequest& request, MapExportProgress& progress, QThreadPool& workers,
                   const RenderMapTile& render)
            : loader_(loader),
              r_(request),
              progress_(progress),
              render_(render),
              workers_(workers),
              edge_(r_.output.tileSize),
              maxZoom_(std::bit_width(unsigned((std::max(r_.size.width(), r_.size.height()) - 1) / edge_))),
              // Bound queued and active images to two per worker and 32 MiB total.
              slots_(std::min(2 * workers.maxThreadCount(), 32 * 1024 * 1024 / (4 * edge_ * edge_))) {}

        QString run(const QUrl& folder, std::span<const MapExportRequest> maps) {
            total_ = positions(r_.size, 0);
            root_ = QDir(folder.toLocalFile());
            {
                // Join on every exit before the writer or staging directory is released.
                auto join = qScopeGuard([&] {
                    QElapsedTimer wait;
                    if (progress_.timings) wait.start();
                    workers_.waitForDone();
                    if (progress_.timings) progress_.timings->tileQueueWait += wait.nsecsElapsed();
                });
                visit(0, 0, 0);
            }
            if (!writeError_.isEmpty()) return writeError_;
            if (progress_.canceled || !error_.isEmpty()) return error_;
            return metadata(maps);
        }

       private:
        QUrl url(const QString& path) const { return QUrl::fromLocalFile(root_.filePath(path)); }
        QString write(const QString& path, const QByteArray& data) {
            const int slash = path.lastIndexOf('/');
            if (slash >= 0) {
                if (auto e = io::fileSystem().makeDirectory(url(path.left(slash))); !e.isEmpty()) return e;
            }
            return io::DocumentIo::writeBytes(url(path), data);
        }
        QString metadata(std::span<const MapExportRequest> maps) {
            const auto plane = oblique::projection(r_.content.filter, r_.content.filter.cave_mode_);
            nlohmann::json config{{"version", 1},
                                  {"dimension", r_.content.dimension},
                                  {"layer", r_.content.layer},
                                  {"projection", r_.content.oblique() ? "oblique" : "topdown"},
                                  {"tileSize", edge_},
                                  {"minZoom", r_.output.pyramid ? 0 : maxZoom_},
                                  {"maxZoom", maxZoom_},
                                  {"width", r_.size.width()},
                                  {"height", r_.size.height()},
                                  {"pixelsPerBlock", r_.output.pixelsPerChunk / 16.0},
                                  {"originX", r_.originBlocks.x()},
                                  {"originY", r_.originBlocks.y()},
                                  {"url", "tiles/{z}/{x}/{y}.png"}};
            if (r_.content.oblique()) {
                config["referenceY"] = plane.origin;
                config["projectionScale"] = oblique::pixelScale;
            } else
                config["originZ"] = r_.originBlocks.y();
            const auto json = QByteArray::fromStdString(config.dump(4));
            if (auto e = write("map.json", json); !e.isEmpty()) return e;
            if (!r_.output.leaflet) return {};
            // Embed sibling links for offline file:// use without fetching a manifest.
            if (maps.size() > 1) {
                auto pages = nlohmann::json::array();
                for (const auto& map : maps) pages.push_back({{"id", map.id.toStdString()}, {"dimension", map.content.dimension}});
                config["pages"] = std::move(pages);
                config["id"] = r_.id.toStdString();
            }
            if (auto e = write("map.js", "window.MAP_CONFIG = " + QByteArray::fromStdString(config.dump(4)) + ";\n"); !e.isEmpty())
                return e;
            const QString prefix = QStringLiteral(":/bedrockmap/mapviewer/");
            QDirIterator it(prefix, QDir::Files, QDirIterator::Subdirectories);
            while (it.hasNext()) {
                QFile file(it.next());
                if (!file.open(QIODevice::ReadOnly)) return file.errorString();
                const auto path = file.fileName().mid(prefix.size());
                auto bytes = file.readAll();
                if (path == "index.html") {
                    const auto name = QString::fromStdString(loader_.level().dat().level_name());
                    bytes.replace("{{WORLD_NAME}}", name.toHtmlEscaped().toUtf8());
                }
                if (auto e = write(path, bytes); !e.isEmpty()) return e;
            }
            return io::fileSystem().stat(url("index.html")).info.isFile ? QString{} : tr("The offline map viewer is missing.");
        }

        bool intersects(QRect pixels) const {
            auto bounds = r_.blockRect(pixels);
            if (r_.content.oblique())
                bounds = oblique::projection(r_.content.filter, r_.content.filter.cave_mode_).sourceBounds(bounds.adjusted(-2, -2, 2, 2));
            const auto chunks = QRectF(bounds.topLeft() / 16, bounds.size() / 16).toAlignedRect();
            if (!r_.selection.isEmpty() && !r_.selection.intersects(chunks)) return false;
            return !loader_.chunkCoordsReady() || !loader_.preloadAllChunkCoords() ||
                   loader_.chunkCoords().intersectsChunks(r_.content.dimension, chunks);
        }

        static bool empty(const QImage& image) {
            for (int y = 0; y < image.height(); ++y) {
                const uchar* row = image.constScanLine(y);
                for (int x = 0; x < image.width(); ++x)
                    if (row[4 * x + 3]) return false;
            }
            return true;
        }

        // Count partial edge tiles and all requested descendants of a pruned subtree.
        qint64 positions(QSize size, int z) const {
            qint64 count = 0;
            for (qint64 span = edge_;; span *= 2) {
                count += ((size.width() + span - 1) / span) * ((size.height() + span - 1) / span);
                if (!r_.output.pyramid || z++ == maxZoom_) return count;
            }
        }

        void advance(qint64 count = 1, const io::DocumentIo::PngTimings* written = nullptr) {
            // Skips and completed writes publish one ordered progress sequence.
            std::lock_guard lock(progressMutex_);
            if (written) {
                if (auto* stats = progress_.timings) {
                    stats->encode += written->encodeNs;
                    stats->write += written->writeNs;
                }
                ++progress_.writtenTiles;
            }
            processed_ += count;
            progress_.report(100.0 * processed_ / total_);
        }

        // Depth-first traversal keeps only one partially assembled parent per level.
        QImage visit(int z, int x, int y) {
            const qint64 span = qint64(edge_) << (maxZoom_ - z);
            const qint64 left = x * span, top = y * span;
            if (left >= r_.size.width() || top >= r_.size.height() || stopped()) return {};
            const QRect rect(int(left), int(top), int(std::min(span, r_.size.width() - left)), int(std::min(span, r_.size.height() - top)));
            if (!intersects(rect)) {
                advance(positions(rect.size(), z));
                return {};
            }
            QImage tile;
            if (z == maxZoom_) {
                QImage image(rect.size(), QImage::Format_RGBA8888);
                if (image.isNull()) {
                    error_ = tr("Could not allocate a map tile.");
                    return {};
                }
                image.fill(Qt::transparent);
                error_ = render_(rect.topLeft(), image);
                if (stopped()) return {};
                if (empty(image)) {
                    advance();
                    return {};
                }
                tile = image.size() == QSize(edge_, edge_) ? std::move(image) : image.copy(0, 0, edge_, edge_);
                if (tile.isNull()) {
                    error_ = tr("Could not allocate a map tile.");
                    return {};
                }
            } else {
                for (int i = 0; i < 4; ++i) {
                    auto child = visit(z + 1, x * 2 + i % 2, y * 2 + i / 2);
                    if (stopped()) return {};
                    if (child.isNull() || !r_.output.pyramid) continue;
                    QElapsedTimer combine;
                    if (progress_.timings) combine.start();
                    auto record = qScopeGuard([&] {
                        if (progress_.timings) progress_.timings->combine += combine.nsecsElapsed();
                    });
                    if (tile.isNull()) {
                        tile = QImage(edge_, edge_, QImage::Format_RGBA8888_Premultiplied);
                        if (tile.isNull()) {
                            error_ = tr("Could not allocate a map tile.");
                            return {};
                        }
                        tile.fill(Qt::transparent);
                    }
                    const int half = edge_ / 2;
                    QPainter painter(&tile);
                    painter.setRenderHint(QPainter::SmoothPixmapTransform);
                    painter.drawImage(QRect(i % 2 * half, i / 2 * half, half, half), child);
                }
            }
            if (tile.isNull()) {
                if (r_.output.pyramid) advance();
                return {};
            }
            const auto target = url(QStringLiteral("tiles/%1/%2/%3.png").arg(z).arg(x).arg(y));
            enqueue(target, tile);
            return tile;
        }

        void enqueue(const QUrl& target, const QImage& tile) {
            QElapsedTimer wait;
            if (progress_.timings) wait.start();
            slots_.acquire();
            if (progress_.timings) progress_.timings->tileQueueWait += wait.nsecsElapsed();
            if (stopped()) {
                slots_.release();
                return;
            }
            // The producer can immediately downsample its copy into the parent.
            // QImage shares the immutable pixel buffer with the encoding worker.
            workers_.start([this, target, tile] {
                QSemaphoreReleaser release(slots_);
                if (progress_.canceled || failed_) return;
                io::DocumentIo::PngTimings png;
                QString error;
                try {
                    error = io::DocumentIo::writePng(target, tile, progress_.timings ? &png : nullptr);
                } catch (...) {
                    error = tr("Could not encode or write the map tile.");
                }
                if (!error.isEmpty()) {
                    if (!failed_.exchange(true)) writeError_ = target.toLocalFile() + "  " + error;
                    return;
                }
                advance(1, &png);
            });
        }

        bool stopped() const { return progress_.canceled || failed_ || !error_.isEmpty(); }
        AsyncLevelLoader& loader_;
        const MapExportRequest& r_;
        MapExportProgress& progress_;
        const RenderMapTile& render_;
        QThreadPool& workers_;
        const int edge_, maxZoom_;
        QSemaphore slots_;
        std::mutex progressMutex_;
        qint64 total_{}, processed_{};
        std::atomic_bool failed_{false};
        QString writeError_;
        QDir root_;
        QString error_;
    };
}  // namespace
QString writeMapTiles(const QUrl& folder, AsyncLevelLoader& loader, const MapExportRequest& request, MapExportProgress& progress,
                      QThreadPool& workers, std::span<const MapExportRequest> maps, const RenderMapTile& render) {
    return TileWriter(loader, request, progress, workers, render).run(folder, maps);
}
