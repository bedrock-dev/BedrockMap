#version 440
layout(location = 0) in uvec4 packedPosition;
layout(location = 1) in vec4 color;
layout(location = 2) in uint face;

layout(location = 0) out vec4 vColor;
layout(location = 1) out vec3 vNormal;

layout(std140, binding = 0) uniform buf {
    mat4 uMvp;
    vec4 uTone;
};

vec3 faceNormal(uint value) {
    // Must match VoxelFace / VOXEL_FACE_NORMALS in voxelmesh.h.
    if (value == 0u) return vec3(0.0, 0.0, 1.0);
    if (value == 1u) return vec3(0.0, 0.0, -1.0);
    if (value == 2u) return vec3(-1.0, 0.0, 0.0);
    if (value == 3u) return vec3(1.0, 0.0, 0.0);
    if (value == 4u) return vec3(0.0, 1.0, 0.0);
    return vec3(0.0, -1.0, 0.0);
}

vec3 daylight(vec3 normal) {
    // Keep the sun fixed in voxel space as the camera orbits the model.
    const vec3 sunDirection = normalize(vec3(0.37, 0.69, 0.62));
    const vec3 sunlight = vec3(1.10, 0.86, 0.54);
    const vec3 skylight = vec3(0.38, 0.48, 0.66);
    const vec3 groundBounce = vec3(0.30, 0.26, 0.23);
    vec3 ambient = mix(groundBounce, skylight, 0.5 + 0.5 * normal.y);
    return ambient + sunlight * max(dot(normal, sunDirection), 0.0);
}

void main() {
    const float POSITION_SCALE = 2.0;
    const float POSITION_OFFSET = 0.5;
    vec3 position = packedPosition.xyz / POSITION_SCALE - vec3(POSITION_OFFSET);
    vNormal = faceNormal(face);
    // With a power-law gamma, encoding the light factor alone preserves
    // interpolation of the existing display-space vertex colors and baked AO.
    vec3 light = pow(daylight(vNormal), vec3(1.0 / 2.2));
    vColor = vec4(color.rgb * light, color.a);
    gl_Position = uMvp * vec4(position, 1.0);
}
