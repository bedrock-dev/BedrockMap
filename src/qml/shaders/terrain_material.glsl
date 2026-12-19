// Biome tints, material colour and grading. Requires terrain_common.glsl.

const float BIOME_TINT_BRIGHTNESS = 1.30;

vec3 paletteTint(float biomeId, int row) {
    float id = clamp(floor(biomeId * 255.0 + 0.5), 0.0, 255.0);
    vec3 tint = textureLod(uBiomePalette, vec2((id + 0.5) / 256.0, (float(row) + 0.5) / 3.0), 0.0).rgb;
    return clamp(tint * BIOME_TINT_BRIGHTNESS, 0.0, 1.0);
}

float biomeAt(vec2 origin, vec3 address, vec2 block, float fallbackBiome) {
    vec3 tap;
    if (!offsetAddress(origin, address, 0, 1.0, floor(block) - origin, tap)) return fallbackBiome;
    // Only the top marker, missing flag and biome ID are needed for tinting.
    uint code = surfaceCode(tap);
    if ((code & (1023u << 10u)) == 0u || (code & (uint(MISSING_CHUNK) << 28u)) != 0u) return fallbackBiome;
    return float((code >> 20u) & 255u) / 255.0;
}

// The water and its bed can use different palette rows but share one grid.
struct BiomeBlend {
    vec4 ids;
    vec2 local;
    float weight;
};

BiomeBlend sampleBiomes(vec2 world, vec3 address, float biome) {
    float blend = smoothstep(16.0, 32.0, uAo.y);
    if (blend <= 0.0 || uShadow.w <= 0.0) return BiomeBlend(vec4(biome), vec2(0.0), 0.0);
    float span = max(uShadow.w, 1.0);
    float phase = 0.5 * min(span, 4.0);
    vec2 cell = floor((world - phase) / span) * span + phase;
    vec2 local = clamp((world - cell) / span, 0.0, 1.0);
    vec2 origin = floor(world);
    vec4 ids = vec4(biomeAt(origin, address, cell, biome),
                    biomeAt(origin, address, cell + vec2(span, 0.0), biome),
                    biomeAt(origin, address, cell + vec2(0.0, span), biome),
                    biomeAt(origin, address, cell + vec2(span), biome));
    return BiomeBlend(ids, local, blend);
}

vec3 biomeTint(BiomeBlend grid, int row, float biome) {
    vec4 ids = grid.ids;
    vec3 tint = paletteTint(ids.x, row);
    if (all(equal(ids, vec4(biome)))) return tint;
    if (any(notEqual(ids.yzw, ids.xxx))) {
        vec3 north = mix(tint, paletteTint(ids.y, row), grid.local.x);
        vec3 south = mix(paletteTint(ids.z, row), paletteTint(ids.w, row), grid.local.x);
        tint = mix(north, south, grid.local.y);
    }
    if (grid.weight >= 1.0 || grid.weight <= 0.0) return tint;
    return mix(paletteTint(biome, row), tint, grid.weight);
}

vec3 surfaceMaterial(vec2 world, vec3 address, vec3 surface, vec2 heights, float biome, int flags) {
    int tint = flags & TINT_MASK;
    bool waterOverlay = (flags & WATER_OVERLAY) != 0;
    if (tint == 0 && !waterOverlay) return surface;
    BiomeBlend grid = sampleBiomes(world, address, biome);
    if (tint != 0) {
        int row = tint == WATER_TINT ? 0 : (tint == LEAVES_TINT ? 1 : 2);
        surface *= biomeTint(grid, row, biome);
    }
    if (tint == GRASS_TINT && uMaterial.z > 0.5) {
        float heightMix = clamp((heights.g - uMaterial.x) / max(uMaterial.y, 1.0), 0.0, 1.0);
        surface = mix(surface, uGrassColor.rgb, heightMix);
    }
    if (waterOverlay) {
        vec3 water = uWater.rgb * biomeTint(grid, 0, biome);
        // Match Footprint::addMaterial before area averaging. The bed shows
        // through near shore, while deeper water absorbs more red and green.
        float depth = max(heights.g - heights.r, 0.0);
        float shallow = clamp((5.0 - depth) * 0.25, 0.0, 1.0);
        float deep = clamp((depth - 3.0) / 18.0, 0.0, 1.0);
        water *= vec3(1.0) + vec3(0.02, 0.16, 0.10) * shallow - vec3(0.38, 0.42, 0.08) * deep;
        float opacity = min(0.94, 0.34 + 0.12 * depth);
        surface = mix(surface, water, opacity);
    }
    return surface;
}

/// Brightness and saturation shared by the target and fallback paths.
vec3 gradeColor(vec3 color, vec3 light) {
    color = clamp(color * uTint.y, 0.0, 1.0);
    color = clamp(color * light, 0.0, 1.0);
    return clamp(mix(vec3(dot(color, LUMA)), color, uTint.x), 0.0, 1.0);
}
