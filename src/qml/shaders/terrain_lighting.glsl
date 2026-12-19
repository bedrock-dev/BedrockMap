// Bevel, ambient occlusion and shadow terms. Requires terrain_common.glsl.

const float EDGE_BRIGHT = 1.18;
const float EDGE_DARK = 0.86;

float lightingHeight(vec2 heights, int flags) {
    // Only transparent water exposes the bed; opaque water is lit at its surface.
    return (flags & WATER_OVERLAY) != 0 ? heights.r : heights.g;
}

float detailHeight(vec2 cell, vec3 address, vec2 delta) {
    vec2 heights;
    float biome;
    int flags;
    if (!detailSample(cell, address, delta, heights, biome, flags)) return VOID_HEIGHT;
    return lightingHeight(heights, flags);
}

// Nested kernels: cardinal neighbours, diagonals, then the outer ring.
// Omit the four distant corners, whose projected area is negligible.
#ifdef TERRAIN_NO_AO
const vec2 NEIGHBOURS[4] = vec2[4](vec2(1, 0), vec2(0, 1), vec2(-1, 0), vec2(0, -1));
#else
#ifdef TERRAIN_MOBILE_LIGHTING
const int MAX_AO_TAPS = 12;
const float OUTER_GAIN = 0.52;
#else
const int MAX_AO_TAPS = 20;
const float OUTER_GAIN = 0.45;
#endif
const vec2 NEIGHBOURS[MAX_AO_TAPS] = vec2[MAX_AO_TAPS](
    vec2(1, 0), vec2(0, 1), vec2(-1, 0), vec2(0, -1),
    vec2(1, 1), vec2(-1, 1), vec2(-1, -1), vec2(1, -1),
#ifdef TERRAIN_MOBILE_LIGHTING
    // Keep all four directions at radius two without the eight off-axis taps.
    vec2(2, 0), vec2(0, 2), vec2(-2, 0), vec2(0, -2)
#else
    vec2(2, -1), vec2(2, 0), vec2(2, 1), vec2(-2, -1), vec2(-2, 0), vec2(-2, 1),
    vec2(-1, 2), vec2(0, 2), vec2(1, 2), vec2(-1, -2), vec2(0, -2), vec2(1, -2)
#endif
);

float contactOcclusion(vec2 world, vec3 address, float surfaceHeight, out vec3 edges) {
    edges = vec3(VOID_HEIGHT);
    int taps = uAo.w <= 2.0 ? 4 : (uAo.w <= 4.0 ? 8 : MAX_AO_TAPS);
    float radius = taps > 8 ? clamp(uAo.z, 1.0, 2.0) : 1.0;
    vec2 center = floor(world) + 0.5;
    float sum = 0.0;
    for (int i = 0; i < MAX_AO_TAPS; ++i) {
        if (i >= taps) break;
        vec2 delta = NEIGHBOURS[i];
        float height = detailHeight(center, address, delta);
        // The bevel needs the left, top and upper-left samples of this kernel.
        if (i == 2) edges.x = height;
        if (i == 3) edges.y = height;
        if (i == 6) edges.z = height;
        if (height <= surfaceHeight) continue;
        float rise = height - surfaceHeight;
        vec2 gap = max(abs((center - world) + delta) - 0.5, vec2(0.0));
        float d2 = dot(gap, gap);
        float falloff = max(1.0 - sqrt(d2) / radius, 0.0);
        sum += falloff * falloff * rise * inversesqrt(rise * rise + d2 + 0.25);
    }
    // Keep the contact brightness of a straight wall similar across presets.
    float gain = taps == 4 ? 1.1 : (taps == 8 ? 0.74 : OUTER_GAIN);
    return min(1.0, uAo.x * min(1.6, gain * sum));
}
#endif

#ifndef TERRAIN_NO_SHADOW
#ifdef TERRAIN_MOBILE_LIGHTING
const int MID_SHADOW_TAPS = 12;
#else
const int MID_SHADOW_TAPS = 24;
#endif

float shadowOcclusion(vec2 world, vec3 address, float top) {
    if (uShade.z <= 0.0 || uShadow.x >= 1.0) return 0.0;
    // The four diagonal sun directions move one cell per axis per block of
    // travel. Track the nearest sample to each boundary, not every ray step.
    float pitch = max(uShade.w, 0.03125);
    vec2 local = fract(world);
    vec2 boundary = floor(mix(local, 1.0 - local, step(vec2(0.0), uShade.xy)) / pitch + 0.5) * pitch;
    vec2 delta = vec2(0.0);
    vec2 origin = floor(world);
    float reach = uShade.z;
#ifdef TERRAIN_MOBILE_LIGHTING
    // Keep near-field crossings exact, including thin walls and column gaps.
    reach = min(reach, 16.0);
#endif
    int maxCrossings = 2 * int(ceil(reach));
    for (int i = 0; i < maxCrossings; ++i) {
        // At a grid tie, evaluate floor in world space just like the original
        // ray. A sample on the old side crosses one precision step later.
        vec2 probe = floor(world + uShade.xy * boundary);
        vec2 crossing = boundary + pitch * vec2(equal(probe, origin + delta));
        float travelled = min(crossing.x, crossing.y);
        if (travelled > reach) break;
        // Equal crossings advance both axes, skipping the zero-width corner.
        vec2 advance = step(crossing, vec2(travelled));
        delta += uShade.xy * advance;
        boundary += advance;
        vec3 tap;
        if (!offsetAddress(origin + 0.5, address, 0, 1.0, delta, tap)) continue;
        uint data = surfaceCode(tap);
        uint upper = (data >> 10u) & 1023u;
        if (upper == 0u || (data >> 31u) != 0u) continue;
        float columnTop = float(upper) - 512.0;
        float ray = top + travelled;
        if (ray >= columnTop) continue;
        float strength = 1.0;
#ifdef TERRAIN_MOBILE_LIGHTING
        if (reach < uShade.z) strength -= smoothstep(0.75 * reach, reach, travelled);
#endif
        uint gap = data & 1023u;
        if (uWater.w < 0.5 || gap == 0u || (int(data >> 28u) & WATER_OVERLAY) != 0) return strength;
        float underside = columnTop - float(gap & 15u);
        float floorHeight = underside - float(gap >> 4u);
        if (ray < floorHeight || ray >= underside) return strength;
        // The ray entered air but could still reach the underside before
        // leaving this column. Integer heights make this a whole-block step.
        float ceilingDistance = underside - top;
        if (ceilingDistance <= reach && all(equal(floor(world + uShade.xy * ceilingDistance), origin + delta))) return strength;
    }
    return 0.0;
}
#endif

// Keep geometry, sky occlusion and sun visibility separate through the LOD blend.
struct LightTerms {
    float relief;
    float skyLoss;
    float shadow;
};

float bevelFactor(float weight, float cur, float neighbour) {
    if (cur > neighbour) return 1.0 + (EDGE_BRIGHT - 1.0) * weight;
    if (cur < neighbour) return 1.0 + (EDGE_DARK - 1.0) * weight;
    return 1.0;
}

float bevelRelief(vec2 world, vec3 address, float height, vec3 edges) {
    vec2 cell = floor(world);
    vec2 t = smoothstep(vec2(0.0), vec2(1.0), 1.0 - (world - cell) / max(uShadow.z, 0.0625));
    if (t.x <= 0.0 && t.y <= 0.0) return 0.0;
#ifdef TERRAIN_NO_AO
    // A flat single edge needs just one tap. At a height change validate
    // the whole corner to avoid outlines against missing or void neighbours.
    bool leftFirst = t.x > 0.0;
    vec2 first = leftFirst ? vec2(-1, 0) : vec2(0, -1);
    float a = detailHeight(cell, address, first);
    if (a == VOID_HEIGHT || (a == height && min(t.x, t.y) == 0.0)) return 0.0;
    float b = detailHeight(cell, address, first.yx);
    edges.xy = leftFirst ? vec2(a, b) : vec2(b, a);
    edges.z = detailHeight(cell, address, vec2(-1));
#else
    // The four-tap kernel has no diagonal.
    if (uAo.w <= 2.0) edges.z = detailHeight(cell, address, vec2(-1));
#endif
    if (any(lessThanEqual(edges, vec3(VOID_HEIGHT)))) return 0.0;
    float left = bevelFactor(t.x, height, edges.x);
    float up = bevelFactor(t.y, height, edges.y);
    float bevel = abs(left - 1.0) >= abs(up - 1.0) ? left : up;
    if (edges.x == height && edges.y == height) bevel = bevelFactor(t.x * t.y, height, edges.z);
    return (bevel - 1.0) * uTint.z;
}

LightTerms detailLighting(vec2 world, vec3 address, vec2 heights, int flags) {
    float height = lightingHeight(heights, flags);
    LightTerms light = LightTerms(0.0, 0.0, 0.0);
    vec3 edges = vec3(VOID_HEIGHT);
#ifndef TERRAIN_NO_AO
    light.skyLoss = contactOcclusion(world, address, height, edges);
#endif
    if (uTint.z > 0.0) light.relief = bevelRelief(world, address, height, edges);
#ifndef TERRAIN_NO_SHADOW
    if ((flags & WATER_OVERLAY) == 0) light.shadow = shadowOcclusion(world, address, heights.g);
#endif
    return light;
}

// Sample the same world-aligned texel grid on both sides of a tile boundary.
// Missing neighbours contribute no occlusion and no artificial cliff.
LightTerms midLighting(vec2 world, vec3 address, int lod, float top, bool castShadows, float luma) {
    float stepSize = exp2(float(lod));
    vec2 center = (floor(world / stepSize) + 0.5) * stepSize;
    LightTerms light = LightTerms(0.0, 0.0, 0.0);
    vec2 h;
    float coverage;
    vec3 tap;
    float accent = midrangeWeight();
    if (uAo.x > 0.0 || uTint.z > 0.0) {
        float occlusion = 0.0;
        float slope = 0.0;
        float curvature = 0.0;
        float contrast = 0.0;
        for (int i = 0; i < 4; ++i) {
            vec2 direction = NEIGHBOURS[i];
            if (!offsetSample(center, address, lod, stepSize, direction, h, coverage, tap)) continue;
            // Only coarse tiles have pre-tinted colour. Limit each tap so
            // high-contrast borders do not acquire a bright fringe.
            if (lod > 0 && accent > 0.0) {
                vec4 adjacent = textureLod(uColor, tap, 0.0);
                contrast += adjacent.a * clamp(luma - dot(adjacent.rgb, LUMA), -0.16, 0.16);
            }
            float rise = (h.g - top) / stepSize;
            float gradient = rise * inversesqrt(1.0 + rise * rise);
#ifndef TERRAIN_NO_AO
            occlusion += max(gradient, 0.0);
#endif
            slope -= dot(direction, uShade.xy) * gradient;
            curvature -= gradient;
        }
        // Opposing slopes cancel along a ridge. Curvature keeps its crest
        // distinct from a flat roof, even when both face the same direction.
        float relief = 0.055 * slope;
        float shape = 0.021 * slope + 0.032 * clamp(curvature, -2.0, 2.0);
        relief += accent * clamp(shape, -0.085, 0.085);
        float edge = 0.12 * accent * contrast;
        light.relief = uTint.z * relief + edge;
#ifndef TERRAIN_NO_AO
        light.skyLoss = min(1.0, uAo.x * min(1.6, 0.45 * occlusion));
#endif
    }
#ifndef TERRAIN_NO_SHADOW
    if (castShadows && uShade.z > 0.0 && uShadow.x < 1.0) {
        // Contiguous taps keep thin walls from casting dotted shadows.
        // Fade the tail if the tap budget cuts the configured reach short.
        float blocked = 0.0;
        float reach = min(uShade.z, float(MID_SHADOW_TAPS) * stepSize);
        float width = mix(0.6, 0.44, accent) * stepSize;
        for (int i = 1; i <= MID_SHADOW_TAPS; ++i) {
            float d = float(i) * stepSize;
            if (d > reach) break;
            if (!offsetSample(center, address, lod, stepSize, uShade.xy * float(i), h, coverage, tap)) continue;
            float ray = top + d;
            float hit = smoothstep(-width, width, h.g - ray);
            if (lod > 0 && h.r > h.g) {
                // Separate the peak from the remaining area so a single
                // tower does not shadow the whole footprint at the mean.
                float base = h.g - (h.r - h.g) * coverage / max(1.0 - coverage, 0.01);
                hit = mix(smoothstep(-width, width, base - ray),
                          smoothstep(-width, width, h.r - ray), coverage);
            }
            if (reach < uShade.z) hit *= 1.0 - smoothstep(0.75 * reach, reach, d);
            blocked = max(blocked, hit);
            if (blocked >= 1.0) break;
        }
        light.shadow = blocked;
    }
#endif
    return light;
}

// Measure the wider slope along the sun axis without filtering material colour.
// Require a continuous slope so a lone high column cannot leave a displaced
// bright or dark copy on an otherwise flat surface.
float broadSlope(vec2 world, vec3 address, int lod, float top) {
    float stepSize = exp2(float(lod));
    float stride = max(2.0, 4.0 / stepSize);
    vec2 center = (floor(world / stepSize) + 0.5) * stepSize;
    vec2 front, back;
    vec3 tap;
    float coverage;
    vec2 offset = uShade.xy * stride;
    if (!offsetSample(center, address, lod, stepSize, offset, front, coverage, tap) ||
        !offsetSample(center, address, lod, stepSize, -offset, back, coverage, tap)) return 0.0;
    float a = top - front.g;
    float b = back.g - top;
    if (a * b <= 0.0) return 0.0;
    float rise = sign(a) * min(abs(a), abs(b)) / (stepSize * stride);
    return 0.14 * rise * inversesqrt(1.0 + rise * rise);
}

vec3 daylight(LightTerms light) {
    // Work in the atlas display space. Split a nearly neutral lit surface
    // into cool sky fill and warm direct light. Keep the configured shadow
    // range even when it exceeds the usual share of direct light.
#ifdef TERRAIN_NO_SHADOW
    const float shadowDepth = 0.0;
#else
    float shadowDepth = (1.0 - uShadow.x) * uShadow.y;
#endif
    float sunShare = max(0.45, shadowDepth);
    vec3 sky = (1.0 - sunShare) * vec3(0.89, 0.99, 1.18);
    vec3 sun = vec3(1.0) - sky;
    float visibility = 1.0 - light.shadow * shadowDepth / sunShare;
    float ambient = 1.0 - min(0.90, 1.55 * light.skyLoss);
    // Retain a little edge relief on the shaded side of a building.
    return sky * ambient * (1.0 + 0.30 * light.relief) +
           sun * visibility * (1.0 + 0.84 * light.relief / sunShare);
}

vec3 terrainLighting(vec2 world, vec3 address, int lod, vec2 heights, int flags, float luma) {
    float pixels = uAo.y;
    if (pixels <= 1.0 || (uAo.x <= 0.0 && uTint.z <= 0.0 && uShade.z <= 0.0)) return vec3(1.0);
    bool water = lod == 0 && (flags & WATER_OVERLAY) != 0;
    float weight = lod > 0 ? float(flags & 7) / 7.0 :
                   (water ? clamp(1.0 - 0.2 * (heights.g - heights.r), 0.0, 1.0) : 1.0);
    if (weight <= 0.0) return vec3(1.0);
    float detail = lod == 0 ? smoothstep(16.0, 32.0, pixels) : 0.0;
    LightTerms mid = LightTerms(0.0, 0.0, 0.0);
    LightTerms closeUp = mid;
    if (detail < 1.0) mid = midLighting(world, address, lod, heights.g, !water, luma);
    if (detail > 0.0) closeUp = detailLighting(world, address, heights, flags);
    float fade = smoothstep(1.0, 4.0, pixels);
    if (uMaterial.w < 0.5) {
        // Preserve the original neutral shading for biome and cave maps.
        float m = (1.0 + mid.relief - mid.skyLoss) * mix(1.0, uShadow.x, mid.shadow * uShadow.y);
        float d = (1.0 + closeUp.relief) * (1.0 - closeUp.skyLoss) * mix(1.0, uShadow.x, closeUp.shadow * uShadow.y);
        return vec3(mix(1.0, mix(m, d, detail), fade));
    }
    LightTerms light = LightTerms(mix(mid.relief, closeUp.relief, detail),
                                  mix(mid.skyLoss, closeUp.skyLoss, detail),
                                  mix(mid.shadow, closeUp.shadow, detail));
    if (uTint.z > 0.0) light.relief += uTint.z * broadSlope(world, address, lod, heights.g);
    return mix(vec3(1.0), daylight(light), fade * weight);
}
