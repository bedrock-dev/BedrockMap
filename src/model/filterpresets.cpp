#include "model/filterpresets.h"

#include <algorithm>
#include <climits>
#include <optional>
#include <set>

#include "base/apppaths.h"
#include "io/documentio.h"
#include "io/vfs.h"
#include "json/json.hpp"
#include "model/mapfilteroptions.h"

namespace {
    QUrl presetFile() { return QUrl::fromLocalFile(app_paths::configDirectory() + QStringLiteral("/filter-presets.json")); }

    using nlohmann::json;
    const QString defaultName = QStringLiteral("default");

    bool validInt(const json& value) {
        return value.is_number_integer() && value.get<double>() >= INT_MIN && value.get<double>() <= INT_MAX;
    }

    std::optional<MapFilter> decodeRules(const json& entry) {
        MapFilter filter;
        if (!entry.is_object()) return {};
        if (entry.contains("layer")) {
            const auto& y = entry.at("layer");
            if (!validInt(y) || y.get<int>() < -64 || y.get<int>() > 320) return {};
            // Older versions allowed 320, one block above the build limit.
            filter.layer = std::min(y.get<int>(), 319);
        }
        if (entry.contains("layerEnabled")) {
            if (!entry.at("layerEnabled").is_boolean()) return {};
            filter.enable_layer_ = entry.at("layerEnabled").get<bool>();
        }
        for (const std::string prefix : {"block", "actor", "biome"}) {
            const auto mode = entry.find(prefix + "BlackMode");
            const auto list = entry.find(prefix + "List");
            if (mode == entry.end() || !mode->is_boolean() || list == entry.end() || !list->is_array()) return {};
            if (prefix == "biome") {
                filter.biome_black_mode_ = mode->get<bool>();
                for (const auto& id : *list) {
                    if (!validInt(id)) return {};
                    filter.biomes_list_.insert(id.get<int>());
                }
            } else {
                const bool blocks = prefix == "block";
                (blocks ? filter.block_black_mode_ : filter.actor_black_mode_) = mode->get<bool>();
                auto& names = blocks ? filter.blocks_list_ : filter.actors_list_;
                names.clear();
                for (const auto& value : *list) {
                    if (!value.is_string()) return {};
                    const auto& name = value.get_ref<const std::string&>();
                    names.insert(blocks ? MapFilter::blockName(name) : MapFilter::shortName(name));
                }
            }
        }
        return filter;
    }

    json encodeRules(const MapFilter& filter) {
        std::set<std::string> blocks;
        for (const auto& name : filter.blocks_list_) blocks.insert(MapFilter::shortName(name));
        return {{"blockBlackMode", filter.block_black_mode_},
                {"blockList", blocks},
                {"actorBlackMode", filter.actor_black_mode_},
                {"actorList", std::set<std::string>(filter.actors_list_.begin(), filter.actors_list_.end())},
                {"biomeBlackMode", filter.biome_black_mode_},
                {"biomeList", std::set<int>(filter.biomes_list_.begin(), filter.biomes_list_.end())},
                {"layerEnabled", filter.enable_layer_},
                {"layer", filter.layer}};
    }
}  // namespace

FilterPresets::FilterPresets() {
    const auto file = presetFile();
    const auto status = io::fileSystem().stat(file);
    if (!status.ok()) {
        load_error_ = status.error;
        return;
    }
    if (!status.info.exists) return;
    const auto read = io::fileSystem().readAll(file);
    if (!read.ok()) {
        load_error_ = read.error;
        return;
    }
    const auto root = json::parse(read.data.constBegin(), read.data.constEnd(), nullptr, false);
    load_error_ = tr("Invalid or unsupported filter preset file.");
    if (!root.contains("version") || root.at("version") != 1 || !root.contains("presets") || !root.at("presets").is_object()) return;
    Entries loaded;
    for (const auto& [key, entry] : root.at("presets").items()) {
        const auto name = QString::fromStdString(key);
        if (name == defaultName) continue;
        const auto rules = decodeRules(entry);
        if (name.trimmed().isEmpty() || !rules) return;
        loaded.insert(name, *rules);
    }
    presets_.swap(loaded);
    load_error_.clear();
}

QVariantMap FilterPresets::rules(const QString& name) const { return filter_options::toMap(presets_.value(name)); }

QString FilterPresets::matchingName(const QVariantMap& rules) const {
    const auto filter = filter_options::fromMap(rules);
    return filter == MapFilter{} ? defaultName : presets_.key(filter);
}

QString FilterPresets::createPreset(const QString& name, const QVariantMap& rules) {
    const auto key = name.trimmed();
    if (key.isEmpty() || key == defaultName || presets_.contains(key)) return tr("Invalid filter preset.");
    auto next = presets_;
    next.insert(key, filter_options::fromMap(rules));
    return commit(next);
}

QString FilterPresets::save(const QString& name, const QVariantMap& rules) {
    if (!presets_.contains(name)) return tr("Filter preset not found.");
    auto next = presets_;
    next[name] = filter_options::fromMap(rules);
    return commit(next);
}

QString FilterPresets::remove(const QString& name) {
    auto next = presets_;
    if (!next.remove(name)) return tr("Filter preset not found.");
    return commit(next);
}

QString FilterPresets::commit(const Entries& presets) {
    if (!load_error_.isEmpty()) return load_error_;
    json entries = json::object();
    for (auto it = presets.cbegin(); it != presets.cend(); ++it) entries[it.key().toStdString()] = encodeRules(it.value());
    const json doc = {{"version", 1}, {"presets", std::move(entries)}};
    const auto error = io::DocumentIo::writeBytes(presetFile(), QByteArray::fromStdString(doc.dump(4)) + '\n');
    if (!error.isEmpty()) return error;
    presets_ = presets;
    emit changed();
    return {};
}
