#version 440
layout(location = 0) in vec2 v_texcoord;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    vec4 uView;
    vec4 uParams;
};
layout(binding = 1) uniform sampler2D colors;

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
    fragColor = mix(a, b, t) * uView.z;
}
