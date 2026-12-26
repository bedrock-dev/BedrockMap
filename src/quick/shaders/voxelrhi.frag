#version 440
layout(location = 0) in vec4 vColor;
layout(location = 1) in vec3 vNormal;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 uMvp;
    vec4 uTone; // brightness, saturation
};

vec3 toneMapHighlights(vec3 color) {
    // Roll off bright faces without shifting their hue or lifting dark blocks.
    const float knee = 0.85;
    float peak = max(color.r, max(color.g, color.b));
    if (peak <= knee)
        return color;
    float excess = peak - knee;
    float mapped = knee + (1.0 - knee) * excess / (1.0 - knee + excess);
    return color * (mapped / peak);
}

void main() {
    if (vColor.a <= 0.0)
        discard;
    vec3 color = vColor.rgb * uTone.x;
    float luma = dot(color, vec3(0.2126, 0.7152, 0.0722));
    color = mix(vec3(luma), color, uTone.y);
    // Overlay geometry shares this shader and uses zero normals.
    if (dot(vNormal, vNormal) > 0.0)
        color = toneMapHighlights(color);
    fragColor = vec4(clamp(color, 0.0, 1.0), vColor.a);
}
