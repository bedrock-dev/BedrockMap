#ifndef BEDROCKMAP_DATAKEYINDEX_H
#define BEDROCKMAP_DATAKEYINDEX_H

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bl {
    class bedrock_level;
}

/// Top-level tree groups. Chunk records and actor digests ("digp") share
/// Chunks because both are keyed by dimension and chunk position.
enum class DataKeyCategory : std::uint8_t {
    Chunks,
    Villages,
    Players,
    MapItems,
    Structures,
    RealmsStoriesData,
    TickingAreas,
    Actors,
    Others,
    CustomDimensions,
    Unknown,
    Count,
};

inline constexpr std::size_t DATA_KEY_CATEGORY_COUNT = static_cast<std::size_t>(DataKeyCategory::Count);

/// Compact metadata for one LevelDB key. Values are never retained.
struct DataKeyEntry {
    std::uint64_t key_offset{0};
    std::uint32_t key_size{0};
    std::uint32_t value_size{0};
    std::int32_t dimension{0};
    std::int32_t group_x{0};
    std::int32_t group_z{0};
    DataKeyCategory category{DataKeyCategory::Unknown};
    bool has_dimension{false};
    bool nbt_value{true};
};

/// Half-open [first, second) range of positions in DataKeyIndex::entries().
using DataKeyRange = std::pair<std::size_t, std::size_t>;

/// Read-only index of every LevelDB key for the data management tree.
/// Entries are ordered by category, dimension, chunk position and key, so every
/// tree node covers one contiguous range.
class DataKeyIndex {
   public:
    using ProgressCallback = std::function<void(std::uint64_t scanned_keys, std::uint64_t indexed_keys)>;
    using DimensionSizes = std::map<std::int32_t, std::uint64_t>;

    bool load(bl::bedrock_level& level, const std::atomic_bool& stop, ProgressCallback progress = {});
    void clear();

    [[nodiscard]] static DataKeyEntry classifyKey(std::string_view key);
    [[nodiscard]] static std::string labelForKey(std::string_view key, DataKeyCategory category);

    [[nodiscard]] const std::vector<DataKeyEntry>& entries() const noexcept { return entries_; }
    [[nodiscard]] std::string_view keyForEntry(std::size_t index) const noexcept;
    [[nodiscard]] std::string labelForEntry(std::size_t index) const;
    [[nodiscard]] bool isNbtEntry(std::size_t index) const noexcept;
    [[nodiscard]] std::size_t size() const noexcept { return entries_.size(); }
    [[nodiscard]] std::uint64_t categoryCount(DataKeyCategory category) const noexcept;
    [[nodiscard]] std::uint64_t categoryValueSize(DataKeyCategory category) const noexcept;
    /// Total value size per dimension, ordered by dimension.
    [[nodiscard]] const DimensionSizes& dimensionSizes(DataKeyCategory category) const noexcept;
    [[nodiscard]] DataKeyRange categoryRange(DataKeyCategory category) const noexcept;
    [[nodiscard]] DataKeyRange dimensionRange(DataKeyCategory category, std::int32_t dimension) const noexcept;

   private:
    std::vector<DataKeyEntry> entries_;
    std::string key_storage_;
    std::array<std::uint64_t, DATA_KEY_CATEGORY_COUNT> category_counts_{};
    std::array<std::uint64_t, DATA_KEY_CATEGORY_COUNT> category_value_sizes_{};
    std::array<DimensionSizes, DATA_KEY_CATEGORY_COUNT> dimension_sizes_{};
};

#endif  // BEDROCKMAP_DATAKEYINDEX_H
