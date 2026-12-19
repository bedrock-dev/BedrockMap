#include <algorithm>
#include <cmath>
#include <limits>

#include "render/oblique.h"
#include "terrainframe.h"

namespace {
    static_assert(terrain_render_config::region_blocks == constant::RW * 16,
                  "region block size must match the configured chunk-region dimensions");

    bool fitsLayers(const QRect& regions, int level, int layers) {
        const qint64 columns = terrainFloorDiv(regions.right(), level) - terrainFloorDiv(regions.left(), level) + 1;
        const qint64 rows = terrainFloorDiv(regions.bottom(), level) - terrainFloorDiv(regions.top(), level) + 1;
        return columns * rows <= layers;
    }

    /// Smallest on-screen texel size, in item pixels, at which the tiles of a
    /// `width` x `height` view plus the protected guard band fit in `layers`
    /// tile-array slices. Each slice covers region_blocks texels per side.
    double texelPixelsForLayerBudget(double width, double height, int layers) {
        // Floor/ceil rounding plus the two-tile guard band on each side.
        constexpr double margin = 6.0;
        // Keep headroom for fallback levels and packed boundary groups.
        const double budget = 0.9 * layers;
        const double a = width / terrain_render_config::region_blocks;
        const double b = height / terrain_render_config::region_blocks;
        const double c = margin * margin - budget;
        if (a <= 0.0 || b <= 0.0) return 0.0;
        if (c >= 0.0) return std::numeric_limits<double>::max();
        // Solve (a * u + margin) * (b * u + margin) = budget for u = 1 / texel size.
        const double qa = a * b;
        const double qb = margin * (a + b);
        const double u = (-qb + std::sqrt(qb * qb - 4.0 * qa * c)) / (2.0 * qa);
        return 1.0 / u;
    }

    double minimumTerrainTexelPixels(bool highDetail, double width, double height, int layers) {
        if (!highDetail) return terrain_render_config::balanced_texel_pixels;
        return std::clamp(texelPixelsForLayerBudget(width, height, layers), terrain_render_config::high_detail_texel_pixels,
                          terrain_render_config::balanced_texel_pixels);
    }

}  // namespace

QRect TerrainViewport::regionWindow(int requestBlocksPerTexel) const {
    // Cover the viewport plus the shading margin, rather than a fixed tile radius:
    // the window has to follow the view, or a zoomed-out map stays mostly
    // placeholder. The level of detail picked for the frame keeps the visible
    // span inside the atlas; the budget keeps the resident set bounded.
    const qreal px_per_block = std::max<qreal>(0.0001, camera.pixelsPerChunk / 16.0);
    const double margin = std::max<double>(shadowReachBlocks(settings.gpu), std::max(requestBlocksPerTexel, 16));
    const int half_x = static_cast<int>(std::ceil(size.width() / (2.0 * px_per_block) + margin));
    const int half_z = static_cast<int>(std::ceil(size.height() / (2.0 * px_per_block) + margin));
    const int center_block_x = static_cast<int>(std::floor(camera.center.x() * 16.0));
    const int center_block_z = static_cast<int>(std::floor(camera.center.y() * 16.0));
    constexpr int region_blocks = terrain_render_config::region_blocks;
    const int region_x0 = terrainFloorDiv(center_block_x - half_x, region_blocks);
    const int region_x1 = terrainFloorDiv(center_block_x + half_x, region_blocks);
    const int region_z0 = terrainFloorDiv(center_block_z - half_z, region_blocks);
    const int region_z1 = terrainFloorDiv(center_block_z + half_z, region_blocks);

    return QRect(QPoint(region_x0, region_z0), QPoint(region_x1, region_z1));
}

int TerrainViewport::blocksPerTexelFor() const {
    const qreal pxPerBlock = std::max<qreal>(0.0001, camera.pixelsPerChunk / 16.0);

    const double minimumTexelPixels = minimumTerrainTexelPixels(settings.highDetailMap, size.width(), size.height(), layers);
    int level = 1;
    while (level < terrain_render_config::max_blocks_per_texel && level * pxPerBlock < minimumTexelPixels) level *= 2;
    // Use exact packed bounds (including the shading margin) even in balanced mode.
    while (level < terrain_render_config::max_blocks_per_texel && !fitsLayers(regionWindow(level), level, layers)) level *= 2;
    return level;
}

TerrainViewportRequest TerrainViewport::request(int level) const {
    if (camera.oblique)
        return {oblique::regionWindow(camera.center, size.toSize(), camera.pixelsPerChunk),
                camera.dimension,
                camera.layer,
                1,
                false,
                TerrainProjection::Oblique};
    const QRect regions = regionWindow(level);
    const bool overview = overviewAvailable && camera.layer != MapRenderOptions::Cave &&
                          (camera.pixelsPerChunk < constant::MINIMUM_TERRAIN_SCALE ||
                           (level == terrain_render_config::max_blocks_per_texel && !fitsLayers(regions, level, layers)));
    return {regions, camera.dimension, camera.layer, level, overview};
}
