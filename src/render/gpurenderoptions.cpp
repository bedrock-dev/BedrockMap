#include "render/gpurenderoptions.h"

#include <QColor>
#include <algorithm>

#include "base/config.h"
#include "color.h"
#include "render/renderstyle.h"

GpuRenderOptions gpuRenderOptionsFromStyle(const RenderStyle& style) {
    GpuRenderOptions options;
    options.ao_strength = std::clamp(style.ao.strength, 0.0f, 1.0f);
    options.ao_steps = RenderStyle::normalizeAoSteps(style.ao.steps);
    options.bevel_strength = std::clamp(style.bevel.strength, 0.0f, 1.0f);
    options.bevel_width = std::clamp(style.bevel.width, 0.25f, 2.0f);
    options.saturation = std::clamp(style.color.saturation, 0.0f, 2.0f);
    options.contrast = std::clamp(style.color.contrast, 0.5f, 1.5f);
    options.brightness = std::clamp(style.color.brightness, 0.0f, 2.0f);
    options.shadow_strength = std::clamp(style.shadow.strength, 0.0f, 1.0f);
    options.shadow_gaps = style.shadow.gaps;
    options.shadow_step = 2.0f / static_cast<float>(std::clamp(style.shadow.step, 4, 32));
    options.biome_blend_blocks = std::clamp(style.color.biomeBlendBlocks, 0.0f, 16.0f);

    const auto water_base = bl::get_block_color("minecraft:water");
    options.water_base_color = {water_base.r / 255.0f, water_base.g / 255.0f, water_base.b / 255.0f};
    const QColor configured_grass_color(style.grass.color);
    const QColor grass_color = configured_grass_color.isValid() ? configured_grass_color : QColor(Qt::red);
    options.grass_height_color = {grass_color.redF(), grass_color.greenF(), grass_color.blueF()};
    options.grass_height_enabled = style.grass.enabled;
    options.grass_height_base = style.grass.base;
    options.grass_height_range = std::max(1.0f, style.grass.range);
    return options;
}

void gpuSunStep(int& stepX, int& stepZ) {
    // Matches the configured sun direction used by the terrain shader.
    switch (constant::SUN_DIRECTION) {
        case constant::SunDir::NW:
            stepX = -1;
            stepZ = -1;
            break;
        case constant::SunDir::NE:
            stepX = 1;
            stepZ = -1;
            break;
        case constant::SunDir::SW:
            stepX = -1;
            stepZ = 1;
            break;
        case constant::SunDir::SE:
            stepX = 1;
            stepZ = 1;
            break;
    }
}
