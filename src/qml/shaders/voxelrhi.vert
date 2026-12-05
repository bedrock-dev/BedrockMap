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

void main() {
    const float POSITION_SCALE = 2.0;
    const float POSITION_OFFSET = 0.5;
    vec3 position = packedPosition.xyz / POSITION_SCALE - vec3(POSITION_OFFSET);
    vColor = color;
    vNormal = faceNormal(face);
    gl_Position = uMvp * vec4(position, 1.0);
}
