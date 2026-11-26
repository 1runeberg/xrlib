// Copyright 2024-26 Rune Berg (http://runeberg.io | https://github.com/1runeberg)
// Licensed under Apache 2.0 (https://www.apache.org/licenses/LICENSE-2.0)
// SPDX-License-Identifier: Apache-2.0
#ifndef XRVK_SKINNING
#define XRVK_SKINNING

layout(set=2, binding=0, std430) readonly buffer Skinning {
    mat4 modelFromAsset;
    uvec4 poses; // x = transforms per pose, y = number of poses
    mat4 transforms[];
} skinning;

struct MorphDelta {
    vec4 position;
    vec4 normal;
    vec4 tangent;
};
layout(set=2, binding=1, std430) readonly buffer MorphVertices {
    uvec4 header; // x = morph vertex count, y = weights per pose
    uvec4 vertices[];
} morphVertices;
layout(set=2, binding=2, std430) readonly buffer MorphDeltas {
    MorphDelta deltas[];
} morphDeltas;
layout(set=2, binding=3, std430) readonly buffer MorphWeights {
    float weights[];
} morphWeights;

// Each instance draws the pose of the same index, instances past the last pose share it
uint skinningPose() {
    return min(uint(gl_InstanceIndex), skinning.poses.y - 1u);
}

void morphVertex(uint vertex, inout vec3 position, inout vec3 normal, inout vec3 tangent) {
    if (vertex >= morphVertices.header.x) return;
    uvec4 entry = morphVertices.vertices[vertex];
    uint firstWeight = skinningPose() * morphVertices.header.y + entry.z;
    for (uint target = 0; target < entry.y; ++target) {
        float weight = morphWeights.weights[firstWeight + target];
        if (weight == 0.0) continue;
        MorphDelta delta = morphDeltas.deltas[entry.x + target * entry.w];
        position += delta.position.xyz * weight;
        normal += delta.normal.xyz * weight;
        tangent += delta.tangent.xyz * weight;
    }
}

// Joint indices and weights are validated on upload. Rigid vertices only need one transform
mat4 skinningTransform(ivec4 joints, vec4 weights) {
    uint first = skinningPose() * skinning.poses.x;
    mat4 pose = skinning.transforms[first + uint(joints.x)] * weights.x;
    if (weights.y > 0.0) pose += skinning.transforms[first + uint(joints.y)] * weights.y;
    if (weights.z > 0.0) pose += skinning.transforms[first + uint(joints.z)] * weights.z;
    if (weights.w > 0.0) pose += skinning.transforms[first + uint(joints.w)] * weights.w;
    return skinning.modelFromAsset * pose;
}
#endif
