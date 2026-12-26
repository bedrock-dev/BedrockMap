#ifndef BEDROCKMAP_CHUNKREGION_H
#define BEDROCKMAP_CHUNKREGION_H
#include <QImage>
#include <QMetaType>
#include <QObject>
#include <QRegion>
#include <QRunnable>
#include <QVector>
#include <algorithm>
#include <atomic>
#include <bitset>
#include <deque>
#include <map>
#include <memory>
#include <utility>

#include "base/config.h"
#include "bedrock_key.h"
#include "chunk.h"
#include "data_3d.h"
#include "render/mapcontent.h"
#include "render/renderstyle.h"
class AsyncLevelLoader;

namespace bl {

    inline uint qHash(const bl::chunk_pos& key, uint seed) {
        uint hash = 3241;
        hash = 3457689L * hash + key.x;
        hash = 8734625L * hash + key.z;
        hash = 2873465L * hash + key.dim;
        return hash;
    }
}  // namespace bl

struct BlockTipsInfo {
    // top
    int16_t height{-128};
    int16_t block_id{-1};
    // top solid
    int16_t solid_height{-128};
    uint16_t shadow_gap{0};  // Packed thickness and clearance. Zero means solid.
    // Terrain keeps the unblended base colour and applies the biome palette
    // after sampling. Tint kind uses bl::biome_tint_kind's underlying values.
    uint32_t gpu_base_color{0};
    bl::biome biome{bl::none};
    uint8_t gpu_tint_kind{0};
    bool gpu_water_overlay{false};
    // The tile sampler uses this bit to apply the biome filter.
    bool gpu_biome_visible{false};
};

struct RegionActor {
    bl::vec3 position;
    qint64 uid;
};

struct RegionHsa {
    bl::hardcoded_spawn_area area;
    QPoint chunk;
};

struct ChunkRegion {
    ~ChunkRegion();
    std::array<std::array<BlockTipsInfo, constant::RW << 4>, constant::RW << 4> tips_info_{};
    std::bitset<constant::RW * constant::RW> chunk_bit_map_;
    bool valid{false};
    bool shadow_gaps_ready{false};
    QImage obliqueImage;
    QImage obliqueSurface;
    int obliqueLayer{-1};
    [[nodiscard]] qsizetype estimatedBytes() const;
    /// Scheduler ticket reserved before reading any chunks. Only the current
    /// ticket may publish a region and its initial snapshot.
    quint64 revision{0};
    std::map<bl::chunk_pos, std::map<QString, std::vector<RegionActor>>> actors_;
    QVector<RegionHsa> HSAs_;

    // Resolve a block name to an id. Known blocks get a global id >= 0 (from the bedrock-level
    // table, stored without "minecraft:"); unknown/mod blocks get a negative local id backed by
    // local_block_names_ which keeps the full name (with namespace) for later display.
    int internBlockName(const std::string& name);
    // Reverse of internBlockName; returns the full display name ("minecraft:" + name or the
    // original mod name), empty string if the id is invalid.
    std::string blockName(int id) const;

    // Region-local table for block names that are absent from the global color table.
    std::vector<std::string> local_block_names_;
    std::unordered_map<std::string, int> local_block_ids_;
};

struct RegionTimer {
    std::deque<int64_t> values;

    [[nodiscard]] int64_t mean() const;

    void push(int64_t value);
};

struct TerrainTileRequest {
    int blocks_per_texel{0};
    int layer{0};
    bool enabled{false};
    TerrainProjection projection{TerrainProjection::TopDown};

    [[nodiscard]] bool needsShadowGaps(const MapFilter& filter, const RenderStyle& style) const;
};

struct TerrainTileSnapshot {
    region_pos region;
    int blocks_per_texel{1};
    int layer{0};
    QImage color;
    QImage surface;
    /// Whether this region contains at least one existing chunk. Present
    /// chunks may still contain only void terrain.
    bool has_chunks{false};
    QVector<RegionHsa> areas;
    TerrainProjection projection{TerrainProjection::TopDown};
};

struct RegionRenderResult {
    region_pos pos;
    std::shared_ptr<ChunkRegion> region;
    qint64 load_time{0};
    qint64 raw_read_time{0};
    qint64 subchunk_decode_time{0};
    qint64 biome_decode_time{0};
    qint64 actor_decode_time{0};
    qint64 other_decode_time{0};
    qint64 render_time{0};
    TerrainTileSnapshot tile;
};

Q_DECLARE_METATYPE(RegionRenderResult)

enum class RegionBakeMode { Interactive, TerrainOnly };

struct MapExportTimings;
// Terrain-only workers skip actors and spawn areas. Both modes can stop between chunk reads.
[[nodiscard]] RegionRenderResult bakeRegion(AsyncLevelLoader& loader, region_pos pos, MapFilter filter, TerrainTileRequest request,
                                            const RenderStyle& style, RegionBakeMode mode, const std::atomic_bool* cancel = nullptr,
                                            const QRegion& selection = {}, QRect blockClip = {}, MapExportTimings* metrics = nullptr);

class LoadRegionTask : public QObject, public QRunnable {
    Q_OBJECT

   public:
    LoadRegionTask(AsyncLevelLoader* loader, const bl::chunk_pos& pos, MapFilter filter, TerrainTileRequest tile_request)
        : QRunnable(), loader_(loader), pos_(pos), filter_(std::move(filter)), tile_request_(tile_request) {}
    void run() override;

   public:
   signals:

    void finish(RegionRenderResult result);

   private:
    AsyncLevelLoader* loader_;
    region_pos pos_;
    MapFilter filter_;
    TerrainTileRequest tile_request_;
};

#endif  // BEDROCKMAP_CHUNKREGION_H
