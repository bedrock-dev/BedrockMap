#ifndef BEDROCKMAP_WORLDSCANSERVICE_H
#define BEDROCKMAP_WORLDSCANSERVICE_H

#include <QFutureWatcher>
#include <QObject>
#include <QString>
#include <QStringList>
#include <optional>
#include <vector>

#include "loader/worldsource.h"

struct WorldScanResult {
    /// Last discovered sources, reused for classifying recent-only scans.
    std::vector<WorldSource> sources;
    std::vector<WorldMetadata> worlds;
    std::vector<WorldMetadata> recentWorlds;
    QStringList missingRecentPaths;
};

class WorldScanService final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool loading READ isLoading NOTIFY loadingChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

   public:
    explicit WorldScanService(QObject* parent = nullptr);
    ~WorldScanService() override;

    [[nodiscard]] bool isLoading() const { return loading_; }
    [[nodiscard]] QString error() const { return error_; }
    [[nodiscard]] const std::vector<WorldSource>& sources() const { return result_.sources; }
    [[nodiscard]] const std::vector<WorldMetadata>& worlds() const { return result_.worlds; }
    [[nodiscard]] const std::vector<WorldMetadata>& recentWorlds() const { return result_.recentWorlds; }

    /// Scan recent worlds and optionally all configured world sources.
    bool start(const QStringList& recentPaths = {}, bool scanSources = true, bool publishPartials = false);

   signals:
    void loadingChanged();
    void errorChanged();
    void recentWorldsChanged();
    void missingRecentPathsFound(const QStringList& paths);
    void partialWorldsChanged();
    void finished(bool scannedSources);

   private:
    void setLoading(bool value);
    void setError(const QString& value);
    void appendPartialWorlds(quint64 generation, std::vector<WorldMetadata> worlds);
    void onFinished();

    QFutureWatcher<WorldScanResult> watcher_;
    WorldScanResult result_;
    struct Request {
        QStringList recentPaths;
        bool scanSources;
        bool publishPartials;
        QStringList customPaths;
        bool scanLevi;
    };
    void launch(Request request);
    std::optional<Request> pending_;
    bool active_scan_sources_{true};
    bool loading_{false};
    quint64 scan_generation_{0};
    QString error_;
};

#endif  // BEDROCKMAP_WORLDSCANSERVICE_H
