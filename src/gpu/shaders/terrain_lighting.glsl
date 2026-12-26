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
    // A tighter contact core separates the base of a wall from the broader sky loss.
    float contact = gain * sum;
    return min(1.0, uAo.x * min(1.85, contact * (1.0 + 0.22 * smoothstep(0.12, 1.0, contact))));
}

// Sample the skyline once per fragment, including during the near/mid blend.
// Keep the strongest obstruction per direction so a solid roof does not count
// as several walls. Require support at two radii to avoid displaced copies
// of narrow pillars; their immediate surroundings already get contact AO.
float skylineLoss(vec2 world, vec3 address, float top, int lod) {
    if (uAo.w <= 2.0 || uAo.x <= 0.0 || lod > 1) return 0.0;
    float texel = exp2(float(lod));
    vec2 center = (floor(world / texel) + 0.5) * texel;
    vec2 local = world - center;
    float loss = 0.0;
#ifdef TERRAIN_MOBILE_LIGHTING
    const int rings = 2;
#else
    const int rings = 4;
#endif
    for (int i = 0; i < 4; ++i) {
        vec2 direction = NEIGHBOURS[i];
        float horizon = 0.0;
        float previous = 0.0;
        for (int j = 0; j < rings; ++j) {
            if (j >= 2 && uAo.w <= 4.0) break;
            float steps = j == 0 ? 2.0 : (j == 1 ? 3.0 : (j == 2 ? 6.0 : 12.0));
            if (lod == 1 && j >= 2) steps = j == 2 ? 4.0 : 6.0;
            vec2 h;
            vec3 tap;
            float coverage;
            if (!offsetSample(center, address, lod, texel, direction * steps, h, coverage, tap)) {
                previous = 0.0;
                continue;
            }
            float rise = max(h.g - top, 0.0);
            float distanceToEdge = (steps - 0.5) * texel - dot(local, direction);
            float angle = rise * rise / (rise * rise + distanceToEdge * distanceToEdge);
            float current = angle * (1.0 - smoothstep(1.0, 16.0, distanceToEdge));
            horizon = max(horizon, min(previous, current));
            previous = current;
        }
        loss += horizon;
    }
    return uAo.x * 0.52 * loss;
}
#endif

#ifndef TERRAIN_NO_SHADOW
#ifdef TERRAIN_MOBILE_LIGHTING
const int MID_SHADOW_TAPS = 12;
#else
const int MID_SHADOW_TAPS = 24;
#endif

// The ray enters and exits a column at the two projected grid boundaries.
// Filter only the pixel footprint, including at the end of a long shadow.
float shadowColumn(vec2 center, vec3 address, float top, vec2 along, vec2 offset, float reach, float width) {
    vec3 tap;
    if (!offsetAddress(center, address, 0, 1.0, offset * uShade.xy, tap)) return 0.0;
    uint data = surfaceCode(tap);
    uint upper = (data >> 10u) & 1023u;
    if (upper == 0u || (data >> 31u) != 0u) return 0.0;
    float rise = float(upper) - 512.0 - top;
    if (rise <= 0.0) return 0.0;
    vec2 entry = offset - along;
    float nearD = max(entry.x, entry.y);
    float clearance = rise - nearD;
    if (clearance <= -width) return 0.0;
    uint gap = data & 1023u;
    if (uWater.w >= 0.5 && gap != 0u && (int(data >> 28u) & WATER_OVERLAY) == 0) {
        float farD = min(reach, min(entry.x, entry.y) + 1.0);
        float underside = rise - float(gap & 15u);
        float floorRise = underside - float(gap >> 4u);
        float upperHit = min(clearance, farD - underside);
        clearance = floorRise > 0.0 ? max(upperHit, floorRise - nearD) : upperHit;
    }
    float hit = smoothstep(-width, width, clearance);
#ifdef TERRAIN_MOBILE_LIGHTING
    if (reach < uShade.z) hit *= 1.0 - smoothstep(0.75 * reach, reach, nearD);
#endif
    return hit;
}

float shadowOcclusion(vec2 world, vec3 address, float top) {
    if (uShade.z <= 0.0 || uShadow.x >= 1.0) return 0.0;
    float reach = uShade.z;
#ifdef TERRAIN_MOBILE_LIGHTING
    reach = min(reach, 16.0);
#endif
    vec2 center = floor(world) + 0.5;
    vec2 along = 0.5 + (world - center) * uShade.xy;
    float pixel = min(uVoidOptions.z, 1.0);
    float width = 0.5 * pixel;
    // For diagonal sunlight the crossing order repeats every block. Pixels
    // straddling a corner see both orders. Quantize coverage, not position.
    float phase = along.x - along.y;
    vec2 first = phase >= 0.0 ? vec2(1, 0) : vec2(0, 1);
    float minor = 0.5 * pow(max(0.0, 1.0 - abs(phase) / pixel), 2.0);
    float quantum = 0.5 * uShade.w;
    minor = floor(minor / quantum + 0.5) * quantum;
    vec2 blocked = vec2(0.0);
    for (int i = 0; i < int(reach); ++i) {
        vec2 base = vec2(float(i));
        blocked.x = max(blocked.x, shadowColumn(center, address, top, along, base + first, reach, width));
        if (minor > 0.0)
            blocked.y = max(blocked.y, shadowColumn(center, address, top, along, base + first.yx, reach, width));
        float diagonal = shadowColumn(center, address, top, along, base + 1.0, reach, width);
        blocked = max(blocked, vec2(diagonal));
        if (blocked.x >= 1.0 && (minor == 0.0 || blocked.y >= 1.0)) break;
    }
    return mix(blocked.x, blocked.y, minor);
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
    // Work in the atlas display space. Split the sunlit surface
    // into cool sky fill and warm direct light. Keep the configured shadow
    // range even when it exceeds the usual share of direct light.
#ifdef TERRAIN_NO_SHADOW
    const float shadowDepth = 0.0;
#else
    float shadowDepth = (1.0 - uShadow.x) * uShadow.y;
#endif
    float sunShare = max(0.50, shadowDepth);
    vec3 sky = (1.0 - sunShare) * vec3(0.83, 0.98, 1.21);
    vec3 sun = vec3(1.03, 1.0, 0.95) - sky;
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
#ifndef TERRAIN_NO_AO
    if (!water) {
        float sky = skylineLoss(world, address, heights.g, lod);
        light.skyLoss += (1.0 - light.skyLoss) * min(0.5, sky);
    }
#endif
    if (uTint.z > 0.0) light.relief += uTint.z * broadSlope(world, address, lod, heights.g);
    return mix(vec3(1.0), daylight(light), fade * weight);
}
