#include "render/renderstyle.h"

#include <algorithm>

void RenderStyle::normalize() {
    // Legacy sliders show two decimals. Avoid enabling work for a displayed zero.
    const auto strength = [](float value) { return value >= 0.005 ? std::min(value, 1.0f) : 0.0f; };
    ao.strength = strength(ao.strength);
    ao.steps = normalizeAoSteps(ao.steps);
    shadow.strength = strength(shadow.strength);
    shadow.step = shadow.step <= 4 ? 4 : shadow.step <= 8 ? 8 : shadow.step <= 16 ? 16 : 32;
    bevel.strength = strength(bevel.strength);
    bevel.width = std::clamp(bevel.width, 0.25f, 2.0f);
    color.saturation = std::clamp(color.saturation, 0.0f, 2.0f);
    color.contrast = std::clamp(color.contrast, 0.5f, 1.5f);
    color.brightness = std::clamp(color.brightness, 0.0f, 2.0f);
    color.biomeBlendBlocks = color.biomeBlendBlocks >= 0.05 ? std::min(color.biomeBlendBlocks, 16.0f) : 0.0f;
    grass.range = std::clamp(grass.range, 1.0f, 4096.0f);
    if (tileColorScheme != QStringLiteral("light")) tileColorScheme = QStringLiteral("dark");
}
