#ifndef BEDROCKMAP_TERRAINTILES_H
#define BEDROCKMAP_TERRAINTILES_H

#include <QImage>
#include <QPoint>
#include <QRect>
#include <algorithm>
#include <cstdint>

#include "loader/chunkregion.h"
#include "render/renderstyle.h"

/// Tunables shared by every terrain renderer: atlas layout, region footprint,
/// request budget and tile-generation budget.
namespace terrain_render_config {
    /// Texels one region occupies at one texel per block, i.e. its block edge.
    inline constexpr int region_blocks = 128;
    inline constexpr int max_blocks_per_texel = constant::MAX_TERRAIN_BLOCKS_PER_TEXEL;
    inline constexpr int overview_texture_pixels = 4096;
    // Bound the number of immutable region leases held by queued samplers.
    inline constexpr int max_tile_samples = 32;
    inline constexpr int max_tiles_per_poll = 32;
    /// Resident 128x128 slices in the color/surface texture arrays.
    /// 768 slices cost 96 MiB across the two arrays and cover a 4K viewport at
    /// one screen pixel per texel, including the request margin.
    inline constexpr int tile_array_layers = 768;
    /// Slices for the high-detail map: 256 MiB, and the slice limit of a D3D11
    /// texture array. Devices with a lower limit are clamped at runtime.
    inline constexpr int high_detail_tile_array_layers = 2048;
    /// Item pixels one texel must cover before the next coarser level is used.
    /// The high-detail map keeps full-resolution tiles, and the shading that
    /// needs them, down to half-pixel texels when the slice budget allows.
    /// Below that, unfiltered sampling skips most texels and shimmers.
    inline constexpr double balanced_texel_pixels = 1.0;
    inline constexpr double high_detail_texel_pixels = 0.5;
    /// Number of coarser LODs prefetched ahead of the active atlas.
    inline constexpr int prefetch_lod_levels = 2;
    /// The final detailed LOD before switching to the sampled overview.
    inline constexpr int overview_blocks_per_texel = 32;
    /// Page-table slices, one per level from 1 to max_blocks_per_texel blocks
    /// per texel. terrain_common.glsl's MAX_LOD_INDEX is this minus one.
    inline constexpr int page_table_levels = 6;
    static_assert((1 << (page_table_levels - 1)) == max_blocks_per_texel, "one page-table slice per detailed level");
    static_assert(region_blocks % max_blocks_per_texel == 0, "every level must contain whole region pieces");
}  // namespace terrain_render_config

/// Inclusive rectangular window in region indices plus the requested content.
struct TerrainViewportRequest {
    QRect regions;
    int dimension{0};
    int layer{0};

    int blocksPerTexel{1};
    bool overview{false};
    TerrainProjection projection{TerrainProjection::TopDown};

    [[nodiscard]] bool operator==(const TerrainViewportRequest&) const = default;

    [[nodiscard]] bool canReuseWith(const TerrainViewportRequest& next) const {
        return projection == next.projection && dimension == next.dimension && layer == next.layer &&
               blocksPerTexel == next.blocksPerTexel && overview == next.overview && regions.isValid() && regions.intersects(next.regions);
    }
};

/// Fixed-point height encoding shared with terrain_common.glsl.
///
/// Full resolution packs water bed or shadow gap (0-9), top (10-19), biome (20-27)
/// and material flags (28-31). Coarser levels store peak height, mean top,
/// peak fraction among valid columns, and a 3-bit light weight instead.
/// Colour alpha records the valid area fraction. Bit 31 always means
/// missing chunk. Zero top is void. Heights are biased by 512.
/// A packed value of zero is reserved for "not uploaded yet" (cleared layer).
namespace terrain_height_codec {
    inline constexpr int height_bits{10};
    inline constexpr int thickness_bits{4};
    inline constexpr int max_thickness{(1 << thickness_bits) - 1};
    inline constexpr int max_gap{(1 << (height_bits - thickness_bits)) - 1};
    inline constexpr int max_code{(1 << height_bits) - 1};
    inline constexpr int height_bias{512};
    inline constexpr int void_code{0};
    /// Solid code stored under a void top, so a delivered void texel never
    /// packs to zero. No real column reaches this height.
    inline constexpr int void_marker{max_code};
    /// Height the shader substitutes for `void_code`; below any real column.
    inline constexpr int void_height{-1000};

    [[nodiscard]] inline int encodeHeight(qint16 height) {
        if (height <= -128) return void_code;
        return std::clamp(static_cast<int>(height) + height_bias, 1, max_code);
    }

    static_assert(height_bits * 2 + 8 + 4 == 32);
}  // namespace terrain_height_codec

/// Material flag bits packed into the high nibble of the surface texel.
namespace terrain_material_flags {
    inline constexpr unsigned char tint_mask = 0x3;
    inline constexpr unsigned char water_tint = 1;
    inline constexpr unsigned char grass_tint = 2;
    inline constexpr unsigned char leaves_tint = 3;
    inline constexpr unsigned char water_overlay = 1u << 2;
    /// Missing chunks use the live checker palette rather than cached colour.
    inline constexpr unsigned char missing_chunk = 1u << 3;

    [[nodiscard]] inline unsigned char forTips(const BlockTipsInfo& info) {
        unsigned char flags = 0;
        switch (static_cast<bl::biome_tint_kind>(info.gpu_tint_kind)) {
            case bl::biome_tint_kind::water:
                flags = water_tint;
                break;
            case bl::biome_tint_kind::grass:
                flags = grass_tint;
                break;
            case bl::biome_tint_kind::leaves:
                flags = leaves_tint;
                break;
            default:
                break;
        }
        if (info.gpu_water_overlay) flags |= water_overlay;
        return flags;
    }
}  // namespace terrain_material_flags

/// Full resolution keeps the raw material. Coarser levels aggregate tinted
/// colours in linear light and carry lighting statistics in the same bytes.
class TerrainTiles final {
   public:
    [[nodiscard]] static TerrainTileSnapshot buildSnapshot(const ChunkRegion& region, const region_pos& pos, int blocks_per_texel,
                                                           int layer, const RenderStyle& style,
                                                           TerrainProjection projection = TerrainProjection::TopDown);
    /// Three rows of tint colours indexed by biome id: water, leaves, grass.
    [[nodiscard]] static QImage biomePaletteImage();
    /// Texels one region occupies at a level, i.e. region_blocks / level.
    [[nodiscard]] static int texelsPerRegion(int blocks_per_texel);
};

#endif  // BEDROCKMAP_TERRAINTILES_H
