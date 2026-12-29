#ifndef BEDROCKMAP_MAPFILTER_H
#define BEDROCKMAP_MAPFILTER_H

#include <QList>
#include <QRegularExpression>
#include <algorithm>
#include <initializer_list>
#include <string>
#include <unordered_map>
#include <unordered_set>

#include "loguru/loguru.hpp"
#include "palette.h"

/// Panels and presets use first-occurrence order. Terrain scans use the hash index.
template <typename T>
class MapFilterValues {
   public:
    bool insert(const T& value) {
        if (!index_.insert(value).second) return false;
        values_.append(value);
        return true;
    }
    [[nodiscard]] bool contains(const T& value) const { return index_.contains(value); }
    [[nodiscard]] bool empty() const { return values_.empty(); }
    [[nodiscard]] const QList<T>& values() const { return values_; }
    bool operator==(const MapFilterValues& other) const { return values_ == other.values_; }

   private:
    QList<T> values_;
    std::unordered_set<T> index_;
};

/// Compile globs when rules change. Only the private copy in bakeRegion()
/// populates the name cache, so workers never share mutable matching state.
class MapNameRules {
   public:
    MapNameRules(std::initializer_list<std::string> names = {}) {
        for (const auto& name : names) insert(name);
    }
    void insert(const std::string& name);
    void clear() { *this = MapNameRules{}; }
    [[nodiscard]] const auto& names() const { return names_.values(); }
    bool operator==(const MapNameRules& other) const { return names_ == other.names_; }

    [[nodiscard]] bool matches(const std::string& name) {
        if (globs_.empty()) return names_.contains(name);
        auto [it, inserted] = cache_.try_emplace(name, false);
        if (inserted) it->second = names_.contains(name) || matchesGlob(name);
        return it->second;
    }

   private:
    [[nodiscard]] bool matchesGlob(const std::string& name) const;
    MapFilterValues<std::string> names_;
    QList<QRegularExpression> globs_;
    std::unordered_map<std::string, bool> cache_;
};

/// Filters which biomes/blocks/actors get loaded for a region.
struct MapFilter {
    MapFilterValues<int> biomes_list_{};
    MapNameRules blocks_list_{"minecraft:air", std::string{bl::UNKNOWN_BLOCK_NAME}};
    MapNameRules actors_list_{"item"};
    int layer{64};
    bool enable_layer_{false};
    bool cave_mode_{false};
    bool biome_black_mode_{true};
    bool block_black_mode_{true};
    bool actor_black_mode_{true};

    bool operator==(const MapFilter&) const = default;

    static std::string blockName(const std::string& name) { return name.find(':') == std::string::npos ? "minecraft:" + name : name; }

    static std::string shortName(const std::string& name) { return name.starts_with("minecraft:") ? name.substr(10) : name; }

    [[nodiscard]] bool allowsBlock(const std::string& name) { return blocks_list_.matches(name) != block_black_mode_; }
    [[nodiscard]] bool allowsActor(const std::string& key) { return actors_list_.matches(key) != actor_black_mode_; }

    // Block filter is the default: only excludes air and unknown in blacklist mode.
    [[nodiscard]] bool isBlockFilterDefault() const {
        const auto& names = blocks_list_.names();
        return block_black_mode_ && !enable_layer_ && names.size() == 2 && names.contains(std::string{bl::UNKNOWN_BLOCK_NAME}) &&
               std::any_of(names.begin(), names.end(), [](const std::string& name) { return bl::is_air_block_name(name); });
    }

    void print() {
        LOG_F(INFO, "BlockList (%d)", block_black_mode_);
        for (const auto& block : blocks_list_.names()) {
            LOG_F(INFO, " - %s", block.c_str());
        }
        LOG_F(INFO, "ActorList (%d)", actor_black_mode_);
        for (const auto& actor : actors_list_.names()) {
            LOG_F(INFO, " - %s", actor.c_str());
        }
    }
};

#endif  // BEDROCKMAP_MAPFILTER_H
