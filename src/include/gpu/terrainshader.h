#pragma once
#include <QColor>
#include <QRect>
#include <array>

#include "render/gpurenderoptions.h"
#include "render/renderstyle.h"
#include "render/terraintiles.h"

inline int shadowReachBlocks(const GpuRenderOptions& gpu) {
    return gpu.shadow_enabled && gpu.shadow_strength > 0.0f ? gpu.shadow_steps : 0;
}

struct TerrainRenderSettingsSnapshot {
    GpuRenderOptions gpu;
    int cpuShadowLevel{RenderStyle::Shadow{}.level};
    bool highDetailMap{false};

    TerrainRenderSettingsSnapshot() = default;
    explicit TerrainRenderSettingsSnapshot(const RenderStyle& style, bool highDetail = false)
        : gpu(gpuRenderOptionsFromStyle(style)), cpuShadowLevel(style.shadow.level), highDetailMap(highDetail) {}

    /// Requested tile-array slices; the render thread clamps to the device limit.
    [[nodiscard]] int tileLayers() const {
        return highDetailMap ? terrain_render_config::high_detail_tile_array_layers : terrain_render_config::tile_array_layers;
    }
};

struct TerrainArrayUniformBody {
    std::array<float, 4> view{0.0f, 0.0f, 1.0f, 1.0f};
    std::array<float, 4> params{128.0f, 256.0f, 0.0f, 1.0f};
    std::array<float, 4> shade{-1.0f, -1.0f, 0.0f, 8.0f};
    std::array<float, 4> shadow{0.45f, 0.7f, 0.25f, 0.0f};
    std::array<float, 4> ao{0.15f, 1.0f, 16.0f, 8.0f};  // Strength, logical pixels per chunk, radius, steps.
    std::array<float, 4> tint{1.0f, 1.0f, 1.0f, 0.0f};
    std::array<float, 4> water{0.64f, 0.64f, 0.64f, 0.0f};
    std::array<float, 4> material{80.0f, 320.0f, 0.0f, 0.0f};
    std::array<float, 4> grass_color{1.0f, 0.0f, 0.0f, 0.0f};
    std::array<float, 4> overview{0.0f, 0.0f, 0.0f, 0.0f};
    std::array<float, 4> checker{20.0f / 255.0f, 20.0f / 255.0f, 20.0f / 255.0f, 1.0f};
    std::array<float, 4> checker_alternate{40.0f / 255.0f, 40.0f / 255.0f, 40.0f / 255.0f, 1.0f};
    std::array<float, 4> void_options{0.0f, 0.0f, 0.0f, 0.0f};
};

struct TerrainLighting {
    bool ao;
    bool shadows;
};

inline TerrainLighting terrainLighting(const TerrainRenderSettingsSnapshot& settings) {
    return {.ao = settings.gpu.ao_strength > 0.f, .shadows = settings.cpuShadowLevel > 0 && shadowReachBlocks(settings.gpu) > 0};
}
inline QString terrainVertexShader() { return QStringLiteral(":/bedrockmap/shaders/terrainarray.vert.qsb"); }
inline QString obliqueGridVertexShader() { return QStringLiteral(":/bedrockmap/shaders/oblique_grid.vert.qsb"); }
inline QString obliqueGridFragmentShader() { return QStringLiteral(":/bedrockmap/shaders/oblique_grid.frag.qsb"); }
inline QString obliqueFragmentShader() { return QStringLiteral(":/bedrockmap/shaders/oblique.frag.qsb"); }
QString terrainFragmentShader(TerrainLighting lighting);
TerrainArrayUniformBody terrainUniforms(const TerrainRenderSettingsSnapshot& settings, int layer, double pixelsPerChunk,
                                        double devicePxPerBlock, QRectF world, int nextBlocksPerTexel, int tileWorld, int gridSide,
                                        bool transparentVoid, bool outline, QColor checker, QColor alternate, bool overviewOnly,
                                        QRect overviewChunks);
void writeTerrainPage(uchar* entry, QPoint pos, int layer);
