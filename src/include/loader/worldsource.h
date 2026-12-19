#ifndef BEDROCKMAP_WORLDSOURCE_H
#define BEDROCKMAP_WORLDSOURCE_H

#include <QString>
#include <QStringList>
#include <cstdint>
#include <string>
#include <vector>

/// Where a world source comes from. Release and Legacy name the storage
/// layout generation, not a game channel: Windows UWP and Android shared
/// storage are Legacy, Windows GDK and Android app storage are Release.
enum class WorldSourceKind {
    Release,
    Legacy,
    NetEase,
    Levi,
    AppInternal,
    /// Every user-configured folder.
    Other,
};

// UI-independent metadata describing a Bedrock world on disk.
struct WorldMetadata {
    std::string path;
    std::string levelName;
    std::string version;
    // Loaded on the scan worker so QML never opens world files directly.
    std::string thumbnailDataUrl;
    std::int64_t lastModified{0};
    std::int64_t sizeBytes{0};
    bool isValid{false};
    bool xorEncrypted{false};
    WorldSourceKind sourceKind{WorldSourceKind::Other};

    bool operator==(const WorldMetadata&) const = default;
};

/// A parent directory containing world folders, also displayed in source settings.
struct WorldSource {
    QString path;
    WorldSourceKind kind{WorldSourceKind::Other};
    /// Configured spellings mapped to this canonical directory.
    QStringList customPaths{};
    QString scanError{};
};

/// Builds the ordered, de-duplicated source list for the current platform.
/// Custom folders are passed in so the worker never reads mutable settings.
/// Discovering launcher directories touches the filesystem; call on a worker.
[[nodiscard]] std::vector<WorldSource> makeWorldSources(const QStringList& customPaths, bool scanLeviPath = true);
/// Reads valid worlds from the source directory's direct child folders, reusing metadata collected in the same scan.
[[nodiscard]] std::vector<WorldMetadata> scanWorldSource(const WorldSource& source, QString* error = nullptr,
                                                         const std::vector<WorldMetadata>& cachedWorlds = {});
/// Validates the world files and reads metadata; isValid is false on failure.
[[nodiscard]] WorldMetadata readWorldMetadata(const QString& path);
/// Stable translation source text; QML translates it when displaying a label.
[[nodiscard]] QString worldSourceLabel(WorldSourceKind kind);

#endif  // BEDROCKMAP_WORLDSOURCE_H
