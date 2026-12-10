#include "loader/datakeyindex.h"

#include <leveldb/db.h>
#include <leveldb/iterator.h>

#include <algorithm>
#include <iomanip>
#include <limits>
#include <sstream>
#include <tuple>

#include "actor.h"
#include "base/byteformat.h"
#include "bedrock_key.h"
#include "bedrock_level.h"
#include "global.h"

namespace {
    [[nodiscard]] std::string hexKey(std::string_view key) { return "0x" + byte_format::hex(key, false, '\0'); }

    [[nodiscard]] std::string printableKey(std::string_view key) {
        for (const unsigned char byte : key) {
            if (byte < 0x20 || byte > 0x7e) return hexKey(key);
        }
        return std::string(key);
    }

    [[nodiscard]] bool hasPrefix(std::string_view value, std::string_view prefix) noexcept {
        return value.size() >= prefix.size() && value.substr(0, prefix.size()) == prefix;
    }

    [[nodiscard]] std::string actorUidLabel(std::string_view key) {
        const auto actor = bl::actor_key::parse(key);
        if (!actor.valid()) return hexKey(key);
        std::ostringstream stream;
        stream << "0x" << std::hex << static_cast<std::uint64_t>(actor.actor_uid);
        return stream.str();
    }

    [[nodiscard]] std::string identifierHashLabel(std::uint64_t hash) {
        std::ostringstream stream;
        stream << "[0x" << std::hex << std::setw(16) << std::setfill('0') << hash << "]";
        return stream.str();
    }

    [[nodiscard]] std::size_t categoryIndex(DataKeyCategory category) noexcept { return static_cast<std::size_t>(category); }

    // The single tree order. Non-chunk entries keep group_x/group_z at zero,
    // so they fall back to key order inside their dimension.
    [[nodiscard]] auto sortKey(const DataKeyEntry& entry) noexcept {
        return std::tuple{entry.category, entry.has_dimension, entry.dimension, entry.group_x, entry.group_z};
    }

    /// Entries whose projected sort key equals `value`. `entries` must be in sortKey() order.
    template <typename Projection, typename Value>
    [[nodiscard]] DataKeyRange equalRange(const std::vector<DataKeyEntry>& entries, Projection projection, const Value& value) noexcept {
        const auto begin = std::partition_point(entries.begin(), entries.end(),
                                                [&](const DataKeyEntry& entry) { return projection(sortKey(entry)) < value; });
        const auto end =
            std::partition_point(begin, entries.end(), [&](const DataKeyEntry& entry) { return !(value < projection(sortKey(entry))); });
        return {static_cast<std::size_t>(begin - entries.begin()), static_cast<std::size_t>(end - entries.begin())};
    }
}  // namespace

void DataKeyIndex::clear() {
    std::vector<DataKeyEntry>().swap(entries_);
    std::string().swap(key_storage_);
    category_counts_.fill(0);
    category_value_sizes_.fill(0);
    for (auto& sizes : dimension_sizes_) sizes.clear();
}

bool DataKeyIndex::load(bl::bedrock_level& level, const std::atomic_bool& stop, ProgressCallback progress) {
    clear();
    auto* db = level.db();
    if (!db) return false;

    std::uint64_t scanned_keys = 0;
    std::unique_ptr<leveldb::Iterator> iterator(db->NewIterator(level.bulk_read_options()));
    for (iterator->SeekToFirst(); iterator->Valid(); iterator->Next()) {
        if (stop.load(std::memory_order_acquire)) {
            clear();
            return false;
        }
        ++scanned_keys;
        const auto key = iterator->key().ToString();
        const std::string_view key_view(key);

        DataKeyEntry entry = classifyKey(key_view);
        entry.key_offset = key_storage_.size();
        entry.key_size = static_cast<std::uint32_t>(key.size());
        entry.value_size =
            static_cast<std::uint32_t>(std::min<std::size_t>(iterator->value().size(), std::numeric_limits<std::uint32_t>::max()));
        key_storage_.append(key);

        entries_.push_back(entry);
        if (progress && scanned_keys % 4096 == 0) progress(scanned_keys, entries_.size());
    }

    const auto status = iterator->status();
    iterator.reset();
    if (!status.ok()) {
        clear();
        return false;
    }

    std::sort(entries_.begin(), entries_.end(), [this](const DataKeyEntry& lhs, const DataKeyEntry& rhs) {
        const auto lhs_key = sortKey(lhs);
        const auto rhs_key = sortKey(rhs);
        if (lhs_key != rhs_key) return lhs_key < rhs_key;
        return std::string_view(key_storage_.data() + lhs.key_offset, lhs.key_size) <
               std::string_view(key_storage_.data() + rhs.key_offset, rhs.key_size);
    });

    for (const auto& entry : entries_) {
        const auto category = categoryIndex(entry.category);
        ++category_counts_[category];
        category_value_sizes_[category] += entry.value_size;
        if (entry.has_dimension) dimension_sizes_[category][entry.dimension] += entry.value_size;
    }
    if (progress) progress(scanned_keys, entries_.size());
    return true;
}

DataKeyEntry DataKeyIndex::classifyKey(std::string_view key_view) {
    DataKeyEntry entry;
    const std::string key(key_view);
    if (hasPrefix(key_view, "map")) {
        entry.category = DataKeyCategory::MapItems;
    } else if (key == "portals" || hasPrefix(key_view, "GMLIB_UserCache_") || hasPrefix(key_view, "structureplacement_") ||
               hasPrefix(key_view, "chunk_loaded_request_") || hasPrefix(key_view, "PosTrackDB-") || key == "PositionTrackDB-LastId" ||
               key == "LevelSpawnWasFixed") {
        entry.category = DataKeyCategory::Others;
    } else if (const auto chunk_key = bl::chunk_key::parse(key_view); chunk_key.valid()) {
        constexpr auto MIN_CHUNK_DIMENSION = -1024;
        constexpr auto MAX_CHUNK_DIMENSION = 1024;
        if (chunk_key.cp.dim >= MIN_CHUNK_DIMENSION && chunk_key.cp.dim <= MAX_CHUNK_DIMENSION) {
            entry.category = DataKeyCategory::Chunks;
            entry.has_dimension = true;
            entry.dimension = chunk_key.cp.dim;
            entry.group_x = chunk_key.cp.x;
            entry.group_z = chunk_key.cp.z;
            entry.nbt_value = chunk_key.type == bl::chunk_key::BlockEntity || chunk_key.type == bl::chunk_key::Entity ||
                              chunk_key.type == bl::chunk_key::PendingTicks;
        }
    } else if (const auto village_key = bl::village_key::parse(key); village_key.valid()) {
        entry.category = DataKeyCategory::Villages;
        entry.has_dimension = true;
        entry.dimension = village_key.dim;
    } else if (hasPrefix(key_view, "actorprefix")) {
        entry.category = DataKeyCategory::Actors;
    } else if (hasPrefix(key_view, "digp")) {
        entry.nbt_value = false;
        // Malformed digests have no position; keep them visible under Unknown.
        if (const auto digest_key = bl::actor_digest_key::parse(key); digest_key.valid()) {
            entry.category = DataKeyCategory::Chunks;
            entry.has_dimension = true;
            entry.dimension = digest_key.cp.dim;
            entry.group_x = digest_key.cp.x;
            entry.group_z = digest_key.cp.z;
        }
    } else if (hasPrefix(key_view, "structuretemplate_")) {
        entry.category = DataKeyCategory::Structures;
    } else if (hasPrefix(key_view, "RealmsStoriesData_")) {
        entry.category = DataKeyCategory::RealmsStoriesData;
    } else if (hasPrefix(key_view, "tickingarea_")) {
        entry.category = DataKeyCategory::TickingAreas;
    } else if (hasPrefix(key_view, "custom_dim") || key == "DimensionNameIdTable") {
        entry.category = DataKeyCategory::CustomDimensions;
    } else if (key == "~local_player" || key_view.find("player") != std::string_view::npos) {
        entry.category = DataKeyCategory::Players;
    } else if (bl::global_key::is_other_key(key_view)) {
        entry.category = DataKeyCategory::Others;
    }
    return entry;
}

std::string_view DataKeyIndex::keyForEntry(std::size_t index) const noexcept {
    if (index >= entries_.size()) return {};
    const auto& entry = entries_[index];
    return std::string_view(key_storage_.data() + entry.key_offset, entry.key_size);
}

std::string DataKeyIndex::labelForEntry(std::size_t index) const {
    if (index >= entries_.size()) return {};
    const auto& entry = entries_[index];
    return labelForKey(keyForEntry(index), entry.category);
}

std::string DataKeyIndex::labelForKey(std::string_view key, DataKeyCategory category) {
    if (category == DataKeyCategory::Chunks) {
        const auto chunk_key = bl::chunk_key::parse(key);
        if (chunk_key.valid()) {
            std::string label = bl::chunk_key::chunk_key_to_str(chunk_key.type);
            if (chunk_key.type == bl::chunk_key::SubChunkTerrain) {
                label += "[" + std::to_string(chunk_key.y_index) + "]";
            } else if (chunk_key.type == bl::chunk_key::JigsawStructureBlueprint) {
                label += identifierHashLabel(chunk_key.identifier_hash);
            }
            return label;
        }
        if (hasPrefix(key, "digp")) return "actorDigest";
    }
    if (category == DataKeyCategory::Villages) {
        const auto village_key = bl::village_key::parse(key);
        if (village_key.valid()) return bl::village_key::village_key_type_to_str(village_key.type);
    }
    if (category == DataKeyCategory::Actors) return actorUidLabel(key);
    return printableKey(key);
}

bool DataKeyIndex::isNbtEntry(std::size_t index) const noexcept { return index < entries_.size() && entries_[index].nbt_value; }

std::uint64_t DataKeyIndex::categoryCount(DataKeyCategory category) const noexcept { return category_counts_[categoryIndex(category)]; }

std::uint64_t DataKeyIndex::categoryValueSize(DataKeyCategory category) const noexcept {
    return category_value_sizes_[categoryIndex(category)];
}

const DataKeyIndex::DimensionSizes& DataKeyIndex::dimensionSizes(DataKeyCategory category) const noexcept {
    return dimension_sizes_[categoryIndex(category)];
}

DataKeyRange DataKeyIndex::categoryRange(DataKeyCategory category) const noexcept {
    return equalRange(entries_, [](const auto& key) { return std::get<0>(key); }, category);
}

DataKeyRange DataKeyIndex::dimensionRange(DataKeyCategory category, std::int32_t dimension) const noexcept {
    return equalRange(
        entries_, [](const auto& key) { return std::tuple{std::get<0>(key), std::get<1>(key), std::get<2>(key)}; },
        std::tuple{category, true, dimension});
}
