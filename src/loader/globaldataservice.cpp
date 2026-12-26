#include "loader/globaldataservice.h"

#include <QCoreApplication>
#include <QSet>
#include <algorithm>
#include <string_view>

#include "actor.h"
#include "bedrock_level.h"
#include "loguru/loguru.hpp"
#include "nbt.h"

namespace {
    void collectPlayers(GlobalNBTLoadResult& result, const std::atomic_bool& stop) {
        for (const auto& [key, root] : result.playerData.data()) {
            if (stop) return;
            if (!root) continue;
            const auto* pos = root->get("Pos");
            const auto* uid = root->get("UniqueID");
            const auto* dimension = dynamic_cast<const bl::nbt::int_tag*>(root->get("DimensionId"));
            if (!pos || !uid || (!dimension && root->get("DimensionId"))) continue;
            // Player saves can omit the actor identifier. Build a minimal actor without changing the editable record.
            bl::nbt::compound_tag data("");
            data.put(new bl::nbt::string_tag("identifier", "minecraft:player"));
            data.put(pos->copy());
            data.put(uid->copy());
            bl::actor player;
            if (!player.deserialize(&data)) continue;
            const auto position = player.pos();
            result.playerMarkers.push_back(
                {QString::fromStdString(key), dimension ? dimension->value : 0, position.x, position.y, position.z, player.uid()});
        }
    }

    void scan(bl::bedrock_level& level, int limit, bool filterEmptyMaps, GlobalNBTLoadResult& result, std::atomic_bool& stop) {
        std::string value;
        if (stop) return;
        LOG_F(INFO, "Loading Global Data(Others)");
        for (const auto key : bl::global_key::other_keys()) {
            const std::string key_string(key);
            if (level.load_raw(key_string, value)) {
                if (stop) return;
                result.otherData.append_nbt(key_string, value);
            }
        }

        if (stop) return;
        LOG_F(INFO, "Loading Global Data(Portal)");
        if (level.load_raw("portals", value)) {
            result.portalData.append_nbt("portals", value);
        }

        if (stop) return;
        LOG_F(INFO, "Loading Global Data(Village)");
        level.foreach_key_with_prefix(
            "VILLAGE_",
            [&result](std::string_view key, std::string_view value) {
                // Preserve the actual database key, including optional dimension segments.
                if (bl::village_key::parse(key).valid()) result.villageData.append_nbt(key, value);
            },
            stop, limit);

        if (stop) return;
        LOG_F(INFO, "Loading Global Data(Map)");
        level.foreach_key_with_prefix(
            "map_", [&result](const auto& key, const auto& value) { result.mapData.append_nbt(key, value); }, stop, limit);
        if (stop) return;
        if (filterEmptyMaps) {
            std::erase_if(result.mapData.data(), [](const auto& record) {
                const auto* tag = record.second->get("colors");
                const auto* colors = tag ? tag->template as<const bl::nbt::byte_array_tag*>() : nullptr;
                if (!colors || !std::ranges::all_of(colors->value, [](int8_t byte) { return byte == 0; })) return false;
                // The collection owns the parsed tags. Only remove the in-memory record.
                delete record.second;
                return true;
            });
        }

        if (stop) return;
        LOG_F(INFO, "Loading Global Data(Structures)");
        level.foreach_key_with_prefix(
            "structuretemplate_",
            [&result](const auto& key, const auto& value) {
                result.structuresData.emplace_back(std::string(key), QByteArray(value.data(), static_cast<qsizetype>(value.size())));
            },
            stop, limit);

        if (stop) return;
        LOG_F(INFO, "Loading Global Data(Player)");

        std::string local_player;
        if (level.load_raw("~local_player", local_player)) {
            result.playerData.append_nbt("~local_player", local_player);
        }
        level.foreach_key_with_prefix(
            "player_", [&result](std::string_view key, std::string_view value) { result.playerData.append_nbt(key, value); }, stop, limit);
        collectPlayers(result, stop);
    }

    QString keyTagText(const bl::nbt::abstract_tag* tag) {
        if (!tag) return {};
        if (const auto* value = tag->as<const bl::nbt::string_tag*>()) return QString::fromStdString(value->value).trimmed();
        if (const auto* value = tag->as<const bl::nbt::byte_tag*>()) return QString::number(value->value);
        if (const auto* value = tag->as<const bl::nbt::short_tag*>()) return QString::number(value->value);
        if (const auto* value = tag->as<const bl::nbt::int_tag*>()) return QString::number(value->value);
        if (const auto* value = tag->as<const bl::nbt::long_tag*>()) return QString::number(value->value);
        return {};
    }

}  // namespace

NbtKeyResolver GlobalDataService::playerKeyResolver() {
    return [](bl::nbt::compound_tag* root, int, const QString& existing) {
        if (existing == QStringLiteral("~local_player") || existing.startsWith(QStringLiteral("player_"))) return existing;
        const QString server_id = keyTagText(root->get_by_path("ServerId"));
        return server_id.startsWith(QStringLiteral("player_")) ? server_id : QString{};
    };
}

NbtKeyResolver GlobalDataService::mapKeyResolver() {
    return [](bl::nbt::compound_tag* root, int, const QString& existing) {
        if (existing.startsWith(QStringLiteral("map_"))) return existing;
        const QString map_id = keyTagText(root->get_by_path("mapId"));
        return map_id.isEmpty() ? QString{} : QStringLiteral("map_") + map_id;
    };
}

NbtKeyResolver GlobalDataService::otherKeyResolver() {
    return [](bl::nbt::compound_tag*, int, const QString& existing) {
        return !existing.isEmpty() && bl::global_key::is_other_key(existing.toStdString()) ? existing : QString{};
    };
}

void GlobalDataService::load(bl::bedrock_level& level, int limit, bool filterEmptyMaps, GlobalNBTLoadResult& result,
                             std::atomic_bool& stop) {
    result.clear();
    if (stop) return;
    if (!level.is_open()) {
        result.error = QCoreApplication::translate("WorldSession", "The world database is not open.");
        return;
    }
    try {
        scan(level, limit, filterEmptyMaps, result, stop);
        if (stop) result.clear();
    } catch (...) {
        result.clear();
        result.error = QCoreApplication::translate("GlobalDataController", "Failed to load global data.");
    }
}

NbtLevelDbPlan NbtLevelDbPlan::prepare(std::span<const NbtWriteRecord> items, const QStringList& originalKeys,
                                       const NbtKeyResolver& resolveKey, bool dirty) {
    NbtLevelDbPlan plan;

    plan.prepared = true;
    plan.records.reserve(items.size());
    if (!dirty) {
        for (const auto& item : items) plan.records.push_back({item.id, item.revision, item.raw_key});
        return plan;
    }

    QSet<QString> current_keys;
    for (size_t index = 0; index < items.size(); ++index) {
        const auto& item = items[index];
        if (!item.root) {
            plan.records.push_back({item.id, item.revision, {}});
            continue;
        }
        QString key = item.raw_key;
        if (!item.persisted || key.isEmpty()) {
            if (!resolveKey) {
                return NbtLevelDbPlan{
                    .error = QCoreApplication::translate("NbtDocumentController", "No LevelDB key rule is configured for record %1.")
                                 .arg(index)};
            }
            key = resolveKey(item.root, static_cast<int>(index), key).trimmed();
            if (key.isEmpty()) {
                return NbtLevelDbPlan{
                    .error = QCoreApplication::translate("NbtDocumentController", "Cannot generate a LevelDB key for record %1.")
                                 .arg(item.label.isEmpty() ? QString::number(index) : item.label)};
            }
        }
        if (current_keys.contains(key)) {
            return NbtLevelDbPlan{.error = QCoreApplication::translate("NbtDocumentController", "Duplicate LevelDB key: %1.").arg(key)};
        }
        current_keys.insert(key);
        plan.records.push_back({item.id, item.revision, key});
        if (item.modified || !item.persisted || item.raw_key.isEmpty()) {
            plan.changes[key.toStdString()] = item.root->serialize();
        }
    }
    for (const auto& key : originalKeys) {
        if (!key.isEmpty() && !current_keys.contains(key)) plan.changes[key.toStdString()] = {};
    }
    return plan;
}
