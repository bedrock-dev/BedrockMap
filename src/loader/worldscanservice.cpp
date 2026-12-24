#include "loader/worldscanservice.h"

#include <QDebug>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QSet>
#include <QtConcurrent>
#include <algorithm>
#include <exception>
#include <functional>
#include <iterator>
#include <utility>

#include "base/config.h"
#include "base/platform.h"
#include "io/vfs.h"
#include "loader/recentworldstore.h"
#include "loader/worldsource.h"

namespace {

    using PublishWorlds = std::function<void(std::vector<WorldMetadata>)>;

    WorldScanResult collectWorlds(const QStringList& customPaths, bool scanLeviPath, const QStringList& recentPaths, bool scanSources,
                                  std::vector<WorldSource> knownSources, const PublishWorlds& publishRecent,
                                  const PublishWorlds& publishPartials) {
        QElapsedTimer timer;
        timer.start();
        WorldScanResult result;
        result.sources = scanSources ? makeWorldSources(customPaths, scanLeviPath) : std::move(knownSources);
        qInfo() << "[WorldScan] Scan started: scanSources=" << scanSources << "sources=" << result.sources.size()
                << "customPaths=" << customPaths.size() << "recentPaths=" << recentPaths.size();
#ifdef Q_OS_ANDROID
        qInfo().noquote() << "[WorldScan] Permissions: allFiles=" << platform::hasAllFilesPermission()
                          << "shizuku=" << platform::shizukuPermission();
#endif

        QSet<QString> recent_seen;
        for (const auto& path : recentPaths) {
            const QString normalized = io::canonicalLocalPath(path);
            if (normalized.isEmpty() || recent_seen.contains(normalized)) continue;
            recent_seen.insert(normalized);
            auto info = readWorldMetadata(normalized);
            if (!info.isValid) {
                if (scanSources && RecentWorldStore::isMissing(path)) result.missingRecentPaths.append(path);
                continue;
            }
            const QString parent = QFileInfo(normalized).absolutePath();
            const auto source = std::find_if(result.sources.begin(), result.sources.end(),
                                             [&parent](const WorldSource& source) { return source.path == parent; });
            if (source != result.sources.end()) info.sourceKind = source->kind;
            result.recentWorlds.push_back(std::move(info));
        }
        publishRecent(result.recentWorlds);
        qInfo() << "[WorldScan] Recent worlds ready: count=" << result.recentWorlds.size() << "elapsedMs=" << timer.elapsed();

        if (scanSources) {
            QSet<QString> seen;
            for (auto& source : result.sources) {
                std::vector<WorldMetadata> accepted;
                for (auto& info : scanWorldSource(source, &source.scanError, result.recentWorlds)) {
                    const auto path = QString::fromStdString(info.path);
                    if (seen.contains(path)) continue;
                    seen.insert(path);
                    accepted.push_back(info);
                    result.worlds.push_back(std::move(info));
                }
                if (!accepted.empty()) publishPartials(std::move(accepted));
            }
        }
        qInfo() << "[WorldScan] Scan complete: scanSources=" << scanSources << "worlds=" << result.worlds.size()
                << "recentWorlds=" << result.recentWorlds.size() << "elapsedMs=" << timer.elapsed();
        return result;
    }

}  // namespace

WorldScanService::WorldScanService(QObject* parent) : QObject(parent) {
    connect(&watcher_, &QFutureWatcher<WorldScanResult>::finished, this, &WorldScanService::onFinished);
}

WorldScanService::~WorldScanService() {
    if (watcher_.isRunning()) watcher_.waitForFinished();
}

bool WorldScanService::start(const QStringList& recentPaths, bool scanSources, bool publishPartials) {
    const auto& settings = setting::saved();
    Request request{recentPaths, scanSources, publishPartials, settings.customWorldPaths, settings.scanLeviPath};
    if (loading_) {
        // Keep only the newest request; the scan type and paths can differ.
        pending_ = std::move(request);
        qInfo() << "[WorldScan] Refresh queued while scan is running";
        return false;
    }
    launch(std::move(request));
    return true;
}

void WorldScanService::launch(Request request) {
    const auto generation = ++scan_generation_;
    active_scan_sources_ = request.scanSources;
    auto known_sources = request.scanSources ? std::vector<WorldSource>{} : std::move(result_.sources);
    result_ = {};
    setLoading(true);
    setError({});
    const auto publishRecent = [this, generation](std::vector<WorldMetadata> worlds) {
        QMetaObject::invokeMethod(
            this,
            [this, generation, worlds = std::move(worlds)]() mutable {
                if (!loading_ || generation != scan_generation_) return;
                result_.recentWorlds = std::move(worlds);
                emit recentWorldsChanged();
            },
            Qt::QueuedConnection);
    };
    const auto publish = [this, generation, publishPartials = request.publishPartials](std::vector<WorldMetadata> worlds) {
        if (!publishPartials) return;
        QMetaObject::invokeMethod(
            this, [this, generation, worlds = std::move(worlds)]() mutable { appendPartialWorlds(generation, std::move(worlds)); },
            Qt::QueuedConnection);
    };
    watcher_.setFuture(
        QtConcurrent::run([request = std::move(request), known_sources = std::move(known_sources), publishRecent, publish]() mutable {
            return collectWorlds(request.customPaths, request.scanLevi, request.recentPaths, request.scanSources, std::move(known_sources),
                                 publishRecent, publish);
        }));
}

void WorldScanService::setLoading(bool value) {
    if (loading_ == value) return;
    loading_ = value;
    emit loadingChanged();
}

void WorldScanService::setError(const QString& value) {
    if (error_ == value) return;
    error_ = value;
    emit errorChanged();
}

void WorldScanService::appendPartialWorlds(quint64 generation, std::vector<WorldMetadata> worlds) {
    if (!loading_ || generation != scan_generation_ || worlds.empty()) return;
    result_.worlds.insert(result_.worlds.end(), std::make_move_iterator(worlds.begin()), std::make_move_iterator(worlds.end()));
    emit partialWorldsChanged();
}

void WorldScanService::onFinished() {
    try {
        result_ = watcher_.result();
    } catch (const std::exception& ex) {
        qWarning() << "[WorldScan] Scan failed:" << ex.what();
        setError(QString::fromUtf8(ex.what()));
    } catch (...) {
        qWarning() << "[WorldScan] Scan failed with an unknown exception";
        setError(QStringLiteral("World scan failed."));
    }
    const bool scanned_sources = active_scan_sources_;
    // A newer request may have reopened a path while this scan was running.
    if (!pending_ && !result_.missingRecentPaths.isEmpty()) emit missingRecentPathsFound(result_.missingRecentPaths);
    auto pending = std::exchange(pending_, std::nullopt);
    const auto generation = scan_generation_;
    setLoading(false);
    emit finished(scanned_sources);
    // A refresh started by a signal handler supersedes the queued request.
    if (pending && generation == scan_generation_) launch(std::move(*pending));
}
