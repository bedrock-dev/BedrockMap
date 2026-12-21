#version 440
#extension GL_GOOGLE_include_directive : enable
layout(location = 0) in vec2 v_texcoord;
layout(location = 0) out vec4 fragColor;

#include "terrain_common.glsl"
#include "terrain_material.glsl"
#include "terrain_lighting.glsl"
#include "terrain_outline.glsl"

void main() {
    vec2 world = uView.xy + v_texcoord * uView.zw;
    if (uTint.w > 0.5) {
        fragColor = overviewOrEmpty(world);
        return;
    }

    int lod;
    vec3 address;
    vec4 color;
    vec2 heights;
    float metadata;
    int flags;
    int state = terrainSample(world, lod, address, color, heights, metadata, flags);
    if (state != TILE_RESIDENT || (flags & MISSING_CHUNK) != 0) {
        fragColor = vec4(withTerrainOutline(emptyColor(world), world), 1.0) * uChecker.a;
        return;
    }
    vec3 background = uVoidOptions.x > 0.5 ? emptyColor(world) : voidColor();
    if (heights.g <= VOID_HEIGHT) {
        fragColor = vec4(withTerrainOutline(background, world), 1.0);
        return;
    }
    vec3 surface = color.rgb;
    address.xy = (floor(address.xy * uParams.x) + 0.5) / uParams.x;
    if (lod == 0) surface = surfaceMaterial(world, address, surface, heights, metadata, flags);
    vec3 light = terrainLighting(world, address, lod, heights, flags, dot(surface, LUMA));
    fragColor = vec4(mix(background, gradeColor(surface, light), color.a), 1.0);
}
