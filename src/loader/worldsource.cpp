#include "loader/worldsource.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QStandardPaths>
#include <algorithm>
#include <utility>

#include "base/platform.h"
#include "io/vfs.h"
#include "json/json.hpp"
#include "level_dat.h"
#include "loader/leveldbxor.h"
#include "loader/leveloperator.h"

namespace {
    QUrl fileUrl(const QString& path) { return QUrl::fromLocalFile(path); }

    QByteArray readAll(const QString& path) {
        const auto read = io::fileSystem().readAll(fileUrl(path));
        return read.ok() ? read.data : QByteArray{};
    }

    /// Child directories in name order. Launcher folders may be links or
    /// junctions, so a link counts when its target can be listed.
    QStringList childDirectories(const QString& path) {
        QStringList result;
        const auto children = io::fileSystem().list(fileUrl(path));
        if (!children.ok()) return result;
        for (const auto& name : children.names) {
            const QString entry = QDir(path).filePath(name);
            const auto status = io::fileSystem().stat(fileUrl(entry));
            if (!status.ok()) continue;
            if (status.info.isDirectory || (status.info.isLink && io::fileSystem().list(fileUrl(entry)).ok())) result.push_back(entry);
        }
        return result;
    }

    WorldMetadata readMetadata(const QString& path) {
        WorldMetadata info;
        info.path = path.toStdString();
        const QDir directory(path);
        const auto child = [&](const char* name) { return directory.filePath(QString::fromLatin1(name)); };
        bl::level_dat dat;
        if (!LevelOperator::loadLevelDat(path, dat)) return info;
        info.levelName = dat.level_name();
        info.version = dat.min_compat_version().to_string();
        info.xorEncrypted = leveldb_xor::isEncrypted(path);
        const QByteArray nameRaw = readAll(child("levelname.txt"));
        if (!nameRaw.isEmpty()) {
            const auto name = QString::fromUtf8(nameRaw).trimmed();
            if (!name.isEmpty()) info.levelName = name.toStdString();
        }
        const QByteArray thumbnail = readAll(child("world_icon.jpeg"));
        if (!thumbnail.isEmpty()) {
            info.thumbnailDataUrl = "data:image/jpeg;base64," + thumbnail.toBase64().toStdString();
        }
        if (const auto tree = io::fileSystem().treeStats(fileUrl(path)); tree.ok()) {
            info.sizeBytes = static_cast<std::int64_t>(tree.stats.size);
            info.lastModified = tree.stats.modified;
        }
        info.isValid = true;
        return info;
    }

    /// Bedrock's worlds directory below an installation data root.
    QString bedrockWorlds(const QString& root) { return QDir(root).filePath(QStringLiteral("games/com.mojang/minecraftWorlds")); }

    void appendWindowsWorldSources(std::vector<WorldSource>& sources, bool scanLeviPath) {
        const QString local = qEnvironmentVariable("LOCALAPPDATA");
        if (!local.isEmpty()) {
            for (const char* package : {"Microsoft.MinecraftUWP_8wekyb3d8bbwe", "Microsoft.MinecraftWindowsBeta_8wekyb3d8bbwe"}) {
                const QString root = QDir(local).filePath(QStringLiteral("Packages/%1/LocalState").arg(QLatin1StringView(package)));
                sources.push_back({.path = bedrockWorlds(root), .kind = WorldSourceKind::Legacy});
            }
        }

        const QString appData = qEnvironmentVariable("APPDATA");
        if (appData.isEmpty()) return;
        sources.push_back(
            {.path = QDir(appData).filePath(QStringLiteral("MinecraftPC_Netease_PB/minecraftWorlds")), .kind = WorldSourceKind::NetEase});

        // GDK builds keep one data root per signed-in user.
        const auto appendUserWorldSources = [&](const QString& base, WorldSourceKind kind) {
            for (const char* product : {"Minecraft Bedrock", "Minecraft Bedrock Preview"}) {
                for (const auto& user : childDirectories(QDir(base).filePath(QStringLiteral("%1/Users").arg(QLatin1StringView(product)))))
                    sources.push_back({.path = bedrockWorlds(user), .kind = kind});
            }
        };
        appendUserWorldSources(appData, WorldSourceKind::Release);

        if (!scanLeviPath) return;
        QStringList leviRoots;
        const auto appendConfiguredRoot = [&](const QString& configPath) {
            const auto config = io::fileSystem().readAll(fileUrl(configPath), 1 << 20);
            if (!config.ok()) return;
            const auto doc = nlohmann::json::parse(config.data.constBegin(), config.data.constEnd(), nullptr, false);
            const auto base = doc.find("base_root");
            if (base == doc.end() || !base->is_string()) return;
            const QString root = QString::fromStdString(base->get<std::string>());
            if (!root.isEmpty() && !leviRoots.contains(root, Qt::CaseInsensitive)) leviRoots.push_back(root);
        };
        appendConfiguredRoot(QDir(appData).filePath(QStringLiteral("LeviLauncher.exe/config.json")));

        if (!local.isEmpty()) {
            const QString instances = QDir(local).filePath(QStringLiteral("LeviLauncher/Instances"));
            if (!leviRoots.contains(instances, Qt::CaseInsensitive)) leviRoots.push_back(instances);
        }

        for (const auto& root : leviRoots) {
            for (const auto& version : childDirectories(QDir(root).filePath(QStringLiteral("versions")))) {
                appendUserWorldSources(version, WorldSourceKind::Levi);
            }
            if (QFileInfo(root).fileName().compare(QStringLiteral("Instances"), Qt::CaseInsensitive) == 0) {
                for (const auto& instance : childDirectories(root)) appendUserWorldSources(instance, WorldSourceKind::Levi);
            }
        }
    }

    void appendAndroidWorldSources(std::vector<WorldSource>& sources) {
        sources.push_back(
            {.path = bedrockWorlds(QStringLiteral("/data/data/com.mojang.minecraftpe/files")), .kind = WorldSourceKind::Release});
        const QString storage = platform::externalStorageDirectory();
        if (storage.isEmpty()) return;
        sources.push_back({.path = bedrockWorlds(QDir(storage).filePath(QStringLiteral("Android/data/com.mojang.minecraftpe/files"))),
                           .kind = WorldSourceKind::Release});
        sources.push_back({.path = QDir(storage).filePath(QStringLiteral("Android/data/com.netease.x19/files/minecraftWorlds")),
                           .kind = WorldSourceKind::NetEase});
        sources.push_back({.path = bedrockWorlds(storage), .kind = WorldSourceKind::Legacy});
        // Levi locations on Android are not discovered yet.
    }
}  // namespace

std::vector<WorldSource> makeWorldSources(const QStringList& customPaths, bool scanLeviPath) {
    std::vector<WorldSource> candidates;
    if (const QString appData = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation); !appData.isEmpty())
        candidates.push_back({.path = QDir(appData).filePath(QStringLiteral("worlds")), .kind = WorldSourceKind::AppInternal});
#if defined(Q_OS_WIN)
    appendWindowsWorldSources(candidates, scanLeviPath);
#elif defined(Q_OS_ANDROID)
    Q_UNUSED(scanLeviPath);
    appendAndroidWorldSources(candidates);
#else
    Q_UNUSED(scanLeviPath);
#endif
    for (const auto& path : customPaths) candidates.push_back({.path = path, .kind = WorldSourceKind::Other});

    // Keep one entry per directory; built-in kinds come first and win.
    std::vector<WorldSource> sources;
    QHash<QString, std::size_t> source_indices;
    for (auto& source : candidates) {
        const QString custom_path = source.kind == WorldSourceKind::Other ? source.path : QString{};
        source.path = io::canonicalLocalPath(source.path);
        if (source.path.isEmpty()) continue;
        const auto existing = source_indices.constFind(source.path);
        if (existing != source_indices.cend()) {
            if (!custom_path.isEmpty()) sources[existing.value()].customPaths.append(custom_path);
            continue;
        }
        if (!custom_path.isEmpty()) source.customPaths.append(custom_path);
        source_indices.insert(source.path, sources.size());
        sources.push_back(std::move(source));
    }
    return sources;
}

WorldMetadata readWorldMetadata(const QString& path) {
    const auto normalized = io::canonicalLocalPath(path);
    if (normalized.isEmpty()) return {};
    return readMetadata(normalized);
}

std::vector<WorldMetadata> scanWorldSource(const WorldSource& source, QString* error, const std::vector<WorldMetadata>& cachedWorlds) {
    if (error) error->clear();
    std::vector<WorldMetadata> result;
    if (source.path.isEmpty()) return result;
    const auto children = io::fileSystem().list(fileUrl(source.path));
    if (!children.ok()) {
        if (error) *error = children.error;
        qInfo().noquote() << "[WorldScan] Source unavailable: path=" << source.path << "error=" << children.error;
        return result;
    }
    for (const auto& name : children.names) {
        const QString path = QDir(source.path).filePath(name);
        const auto status = io::fileSystem().stat(fileUrl(path));
        if (!status.ok() || !status.info.isDirectory || status.info.isLink) continue;
        const auto normalized = io::canonicalLocalPath(path);
        if (normalized.isEmpty()) continue;
        const auto normalizedPath = normalized.toStdString();
        const auto cached = std::find_if(cachedWorlds.begin(), cachedWorlds.end(),
                                         [&normalizedPath](const auto& world) { return world.path == normalizedPath; });
        auto world = cached != cachedWorlds.end() ? *cached : readMetadata(normalized);
        if (!world.isValid) continue;
        world.sourceKind = source.kind;
        result.push_back(std::move(world));
    }
    qInfo().noquote() << "[WorldScan] Source complete: path=" << source.path << "accepted=" << result.size();
    return result;
}

QString worldSourceLabel(WorldSourceKind kind) {
    switch (kind) {
        case WorldSourceKind::Release:
            return QString::fromUtf8(QT_TRANSLATE_NOOP("WorldSource", "Release"));
        case WorldSourceKind::Legacy:
            return QString::fromUtf8(QT_TRANSLATE_NOOP("WorldSource", "Legacy"));
        case WorldSourceKind::NetEase:
            return QString::fromUtf8(QT_TRANSLATE_NOOP("WorldSource", "NetEase"));
        case WorldSourceKind::Levi:
            return QString::fromUtf8(QT_TRANSLATE_NOOP("WorldSource", "Levi"));
        case WorldSourceKind::AppInternal:
            return QString::fromUtf8(QT_TRANSLATE_NOOP("WorldSource", "App internal"));
        case WorldSourceKind::Other:
            return QString::fromUtf8(QT_TRANSLATE_NOOP("WorldSource", "Other"));
    }
    return {};
}
