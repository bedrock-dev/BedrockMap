#version 440
layout(location = 0) in vec2 v_texcoord;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    vec4 uView;
    vec4 uParams;
#ifdef OBLIQUE_GRID
    vec4 uSelection;
    vec4 uSelectionBounds;
#endif
};
layout(binding = 1) uniform sampler2D colors;

#ifdef OBLIQUE_GRID
layout(binding = 2) uniform sampler2D surfaces;

// Each triangle owns one visible face. Reconstruct its continuous XZ coordinates
// from the same cap intersection as oblique::pick, including vertical cliff faces.
vec4 overlayColor(vec4 color, float code, vec2 grid, vec2 center, vec2 footprint) {
    if (code < 512.0) return color;
    float face = floor(code / 512.0);
    float y = mod(code, 512.0) - 64.0;
    float base = uView.w + y;
    float diff = grid.x - uView.x * 0.25;
    vec2 xz = vec2(grid.y + diff, grid.y - diff) * 0.5 + base;
    float centerDiff = center.x - uView.x * 0.25;
    vec2 sampleXZ = vec2(center.y + centerDiff, center.y - centerDiff) * 0.5 + base;
    // A wall has just one varying horizontal coordinate. Draw vertical
    // crossings, never tint the whole face when its fixed axis is on a seam.
    vec2 span = vec2(0.5 * (footprint.x + footprint.y));
    float stepSize = uParams.a < 0.0 ? 64.0 : 16.0;
    if (face > 1.5) {
        float signX = face < 2.5 ? 1.0 : -1.0;
        float fixedAxis = floor(face < 2.5 ? sampleXZ.y : sampleXZ.x);
        // Keep the wall on the owning side of a chunk boundary.
        sampleXZ = face < 2.5 ? vec2(fixedAxis + centerDiff, fixedAxis - 1.0)
                             : vec2(fixedAxis - 1.0, fixedAxis - centerDiff);
        xz = vec2(fixedAxis + signX * diff);
        span = vec2(footprint.x);
    }
    vec2 dist = abs(mod(xz + 0.5 * stepSize, stepSize) - 0.5 * stepSize) / max(span, vec2(0.00001));
    float strength = 1.0 - smoothstep(0.1, 0.95, min(dist.x, dist.y));
    color.rgb = mix(color.rgb, uParams.rgb, strength * abs(uParams.a));
    if (uSelection.a < 0.0) return color;
    if (any(lessThan(sampleXZ, uSelectionBounds.xy)) || any(greaterThanEqual(sampleXZ, uSelectionBounds.zw)))
        return color;

    vec2 distancePx = min(xz - uSelectionBounds.xy, uSelectionBounds.zw - xz) / max(span, vec2(0.00001));
    // Only the varying axis crosses a selection edge on a wall.
    float border = face > 2.5 ? distancePx.y : face > 1.5 ? distancePx.x : min(distancePx.x, distancePx.y);
    float alpha = max(uSelection.a, 1.0 - smoothstep(0.8, 1.8, border));
    color.rgb = mix(color.rgb, uSelection.rgb, alpha);
    return color;
}
#endif

void main() {
    // Each 2x1 pair holds the triangles to the left and right of a diagonal.
    // All projected cube corners lie on the same checkerboard parity.
    vec2 grid = v_texcoord * uView.xy * vec2(0.5, 1.0);
    vec2 cell = floor(grid);
    vec2 local = fract(grid);
    float slope = mod(cell.x + cell.y, 2.0);
    float edge = mix(local.y, 1.0 - local.y, slope);
    float d = local.x - edge;
    vec2 footprint = fwidth(grid);
    // Limit colour bleed where several diagonals meet at a small scale.
    float aa = clamp(0.5 * length(footprint), 0.0001, 0.25);
    vec2 uv = (cell * vec2(2.0, 1.0) + 0.5) / uView.xy;
    vec4 a = texture(colors, uv);
    vec4 b = texture(colors, uv + vec2(1.0 / uView.x, 0.0));
    // Adjacent regions own complementary triangles. Keep their coverage
    // binary so blending the two tiles cannot expose the background.
    float t = min(a.a, b.a) > 0.0 ? smoothstep(-aa, aa, d) : step(0.0, d);
#ifdef OBLIQUE_GRID
    if (uParams.a != 0.0 || uSelection.a >= 0.0) {
        vec3 data = floor(texture(surfaces, (cell + 0.5) / (uView.xy * vec2(0.5, 1.0))).rgb * 255.0 + 0.5);
        a = overlayColor(a, data.r * 16.0 + floor(data.g / 16.0), grid, cell + vec2(0.25, 0.5), footprint);
        b = overlayColor(b, mod(data.g, 16.0) * 256.0 + data.b, grid, cell + vec2(0.75, 0.5), footprint);
    }
#endif
    fragColor = mix(a, b, t) * uView.z;
}
