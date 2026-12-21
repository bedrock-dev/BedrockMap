#include "gpu/terrainshader.h"

#include <algorithm>
#include <bit>

#include "model/mapviewstate.h"

TerrainArrayUniformBody terrainUniforms(const TerrainRenderSettingsSnapshot& settings, int layer, double pixelsPerChunk,
                                        double devicePxPerBlock, QRectF world, int nextBlocksPerTexel, int tileWorld, int gridSide,
                                        bool transparentVoid, bool outline, QColor checker, QColor alternate, bool overviewOnly,
                                        QRect overviewChunks) {
    TerrainArrayUniformBody body;
    body.void_options[0] = transparentVoid ? 1.0f : 0.0f;
    {
        constexpr qreal outline_device_pixels = 4.0;
        constexpr qreal outline_min_device_pixels_per_block = 0.125;
        if (outline && !overviewOnly && devicePxPerBlock >= outline_min_device_pixels_per_block) {
            body.void_options[1] = static_cast<float>(outline_device_pixels / devicePxPerBlock);
            body.void_options[2] = static_cast<float>(1.0 / devicePxPerBlock);
        }
    }
    body.checker = {float(checker.redF()), float(checker.greenF()), float(checker.blueF()), float(checker.alphaF())};
    body.checker_alternate = {float(alternate.redF()), float(alternate.greenF()), float(alternate.blueF()), 1.0f};
    body.view = {float(world.x()), float(world.y()), float(world.width()), float(world.height())};
    const int lodIndex = std::countr_zero(static_cast<unsigned>(nextBlocksPerTexel));
    body.params = {static_cast<float>(tileWorld), static_cast<float>(gridSide), static_cast<float>(lodIndex),
                   static_cast<float>(nextBlocksPerTexel)};
    body.tint[3] = overviewOnly ? 1.0f : 0.0f;
    body.overview = {float(overviewChunks.x() * 16), float(overviewChunks.y() * 16), float(overviewChunks.width() * 16),
                     float(overviewChunks.height() * 16)};
    {
        const auto& gpu = settings.gpu;
        int sunX = -1;
        int sunZ = -1;
        gpuSunStep(sunX, sunZ);
        const int shadowReach = shadowReachBlocks(gpu);
        const qreal texelPixels = devicePxPerBlock * nextBlocksPerTexel;
        const float baseEdgeWidth = static_cast<float>(std::clamp<qreal>(1.0 / std::max<qreal>(texelPixels, 0.01), 0.25, 0.5));
        body.shade = {static_cast<float>(sunX), static_cast<float>(sunZ), static_cast<float>(shadowReach), gpu.shadow_step};
        body.shadow = {static_cast<float>(1.0 - std::clamp(settings.cpuShadowLevel, 0, 255) / 255.0 * 0.75), gpu.shadow_strength,
                       std::clamp(baseEdgeWidth * gpu.bevel_width, 0.0625f, 0.75f), gpu.biome_blend_blocks};
        // Keep the light transition independent of the device's texture budget.
        body.ao = {gpu.ao_strength, static_cast<float>(pixelsPerChunk), gpu.ao_radius, static_cast<float>(gpu.ao_steps)};
        body.tint = {gpu.saturation, gpu.brightness, gpu.bevel_strength, overviewOnly ? 1.0f : 0.0f};
        body.water = {gpu.water_base_color[0], gpu.water_base_color[1], gpu.water_base_color[2],
                      gpu.shadow_gaps && layer == MapRenderOptions::Terrain ? 1.0f : 0.0f};
        body.material = {gpu.grass_height_base, gpu.grass_height_range, gpu.grass_height_enabled ? 1.0f : 0.0f,
                         layer == MapRenderOptions::Terrain ? 1.0f : 0.0f};
        body.grass_color = {gpu.grass_height_color[0], gpu.grass_height_color[1], gpu.grass_height_color[2], 0.0f};
    }
    return body;
}

void writeTerrainPage(uchar* entry, QPoint pos, int layer) {
    // Keep the 14-bit coordinate tag in sync with regionHash in terrain_common.glsl.
    uint32_t hash = static_cast<uint16_t>(pos.x()) * 40503u;
    hash ^= static_cast<uint16_t>(pos.y()) * 60307u;
    hash = std::max(1u, (hash ^ (hash >> 8)) & 0x3FFFu);
    entry[0] = static_cast<uchar>(layer & 0xFF);
    entry[1] = static_cast<uchar>((layer >> 8) & 0xFF);
    entry[2] = static_cast<uchar>(0x80u | (layer < 0 ? 0x40u : 0u) | (hash >> 8));
    entry[3] = static_cast<uchar>(hash);
}

QString terrainFragmentShader(TerrainLighting lighting) {
    if (lighting.ao)
        return lighting.shadows ? QStringLiteral(":/bedrockmap/shaders/terrainarray.frag.qsb")
                                : QStringLiteral(":/bedrockmap/shaders/terrainarray_ao.frag.qsb");
    return lighting.shadows ? QStringLiteral(":/bedrockmap/shaders/terrainarray_shadow.frag.qsb")
                            : QStringLiteral(":/bedrockmap/shaders/terrainarray_lite.frag.qsb");
}
