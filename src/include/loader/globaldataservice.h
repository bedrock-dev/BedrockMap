#pragma once

#include <QByteArray>
#include <QStringList>
#include <atomic>
#include <functional>
#include <span>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "global.h"

namespace bl {
    class bedrock_level;
}

struct PlayerMarker {
    QString key;
    int dimension;
    float x, y, z;
    qint64 uid;
};

struct GlobalNBTLoadResult {
    // The underlying collections own raw NBT tags and cannot be shallow-copied.
    GlobalNBTLoadResult() = default;
    GlobalNBTLoadResult(const GlobalNBTLoadResult&) = delete;
    GlobalNBTLoadResult& operator=(const GlobalNBTLoadResult&) = delete;
    QString error;
    bl::general_kv_nbts villageData;
    bl::general_kv_nbts portalData;
    bl::general_kv_nbts playerData;
    std::vector<PlayerMarker> playerMarkers;
    bl::general_kv_nbts mapData;
    std::vector<std::pair<std::string, QByteArray>> structuresData;
    bl::general_kv_nbts otherData;

    void clear() {
        error.clear();
        villageData.clear_data();
        portalData.clear_data();
        playerData.clear_data();
        playerMarkers.clear();
        mapData.clear_data();
        structuresData.clear();
        otherData.clear_data();
    }
};

using NbtKeyResolver = std::function<QString(bl::nbt::compound_tag*, int index, const QString& existingKey)>;

// The caller retains ownership of the root throughout synchronous planning.
struct NbtWriteRecord {
    bl::nbt::compound_tag* root{};
    QString label;
    QString raw_key;
    quint64 id{};
    quint64 revision{};
    bool modified{false};
    bool persisted{true};
};

struct NbtLevelDbPlan {
    static NbtLevelDbPlan prepare(std::span<const NbtWriteRecord> items, const QStringList& originalKeys, const NbtKeyResolver& resolveKey,
                                  bool dirty);

    struct Record {
        quint64 id;
        quint64 revision;
        QString key;
    };

    std::unordered_map<std::string, std::string> changes;
    std::vector<Record> records;
    bool prepared{false};
    QString error;
};

namespace GlobalDataService {
    // Keep the world open until the scan finishes. Discard cancelled results.
    void load(bl::bedrock_level& level, int limit, bool filterEmptyMaps, GlobalNBTLoadResult& result, std::atomic_bool& stop);
    NbtKeyResolver playerKeyResolver();
    NbtKeyResolver mapKeyResolver();
    NbtKeyResolver otherKeyResolver();
}  // namespace GlobalDataService
