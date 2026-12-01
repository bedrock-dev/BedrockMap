#include "loader/worldscanservice.h"

#include <QDebug>
#include <QElapsedTimer>
#include <QHash>
#include <QSet>
#include <QtConcurrent>
#include <exception>
#include <utility>

#include "base/config.h"
#include "base/platform.h"
#include "io/documentio.h"
#include "loader/worldsource.h"

namespace {

    WorldScanResult collectWorlds(const QStringList& customPaths, bool scanLeviPath, const QStringList& recentPaths, bool scanSources) {
        QElapsedTimer timer;
        timer.start();
        const auto sources = scanSources ? makeWorldSources(customPaths, scanLeviPath) : std::vector<WorldSource>{};
        qInfo() << "[WorldScan] Scan started: scanSources=" << scanSources << "sources=" << sources.size()
                << "customPaths=" << customPaths.size() << "recentPaths=" << recentPaths.size();
#ifdef Q_OS_ANDROID
        qInfo().noquote() << "[WorldScan] Permissions: allFiles=" << platform::hasAllFilesPermission()
                          << "shizuku=" << platform::shizukuPermission() << "root=" << platform::rootPermission();
#endif

        WorldScanResult result;
        QHash<QString, std::size_t> seen;
        for (const auto& source : sources) {
            for (auto& info : scanWorldSource(source)) {
                const auto path = io::DocumentIo::canonicalLocalPath(QString::fromStdString(info.path));
                if (path.isEmpty() || seen.contains(path)) continue;
                seen.insert(path, result.worlds.size());
                info.path = path.toStdString();
                result.worlds.push_back(std::move(info));
            }
        }
        QSet<QString> recent_seen;
        for (const auto& path : recentPaths) {
            const QString normalized = io::DocumentIo::canonicalLocalPath(path);
            if (normalized.isEmpty() || recent_seen.contains(normalized)) continue;
            recent_seen.insert(normalized);
            const auto found = seen.constFind(normalized);
            auto info = found != seen.cend() ? result.worlds[found.value()] : readWorldMetadata(normalized);
            if (info.isValid) result.recentWorlds.push_back(std::move(info));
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

bool WorldScanService::start(const QStringList& recentPaths, bool scanSources) {
    recent_paths_ = recentPaths;
    scan_sources_ = scanSources;
    if (loading_) {
        // Keep only the newest request; the scan type and paths can differ.
        restart_pending_ = true;
        qInfo() << "[WorldScan] Refresh queued while scan is running";
        return false;
    }
    setError({});
    result_ = {};
    setLoading(true);
    active_scan_sources_ = scanSources;
    const QStringList custom_paths = setting::current().customWorldPaths;
    const bool scan_levi = setting::current().scanLeviPath;
    watcher_.setFuture(QtConcurrent::run(
        [custom_paths, scan_levi, recentPaths, scanSources] { return collectWorlds(custom_paths, scan_levi, recentPaths, scanSources); }));
    return true;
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
    setLoading(false);
    emit finished(scanned_sources);
    if (restart_pending_) {
        restart_pending_ = false;
        start(recent_paths_, scan_sources_);
    }
}
