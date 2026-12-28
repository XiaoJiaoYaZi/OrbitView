#version 440
#extension GL_GOOGLE_include_directive : require
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 extent;
    vec2 railSize;
    vec2 thumbSize;
    float shift;
    vec4 railColor;
    float pressure;
    float glint;
    vec2 light;
};
#include "glass.glsl"

// The track is part of this pass, not a rectangle behind the lens: its
// unrefracted ends must disappear even where the raised glass is clear.
vec3 capsule(vec2 p, vec2 size) {
    float span = (size.x - size.y) * 0.5;
    p.x -= clamp(p.x, -span, span);
    float len = length(p);
    return vec3(p / max(len, 0.001), len - size.y * 0.5);
}

void main() {
    vec2 p = (qt_TexCoord0 - 0.5) * extent;
    vec2 q = p - vec2(shift, 0.0);
    vec3 lens = capsule(q, thumbSize);
    float aa = max(0.01, 0.65 * fwidth(p.x));
    float inside = coverage(lens.z, aa);
    float depth = max(-lens.z, 0.0);
    float glass = smoothstep(0.10, 0.97, pressure);
    float haze = 4.0 * glass * (1.0 - glass);
    float track = coverage(capsule(p, railSize).z, aa);
    float distanceToShadow = capsule(q - vec2(0.0, 0.75 + 1.6 * pressure), thumbSize).z;
    float shadow = 0.33 * exp(-max(0.0, distanceToShadow) / (0.85 + pressure * 2.1));
    vec2 delta = p - light;
    float spot = glint * exp(-dot(delta, delta) / 320.0);
    vec3 color = railColor.rgb;
    vec4 base = vec4(mix(color, vec3(1.0), 0.10 * spot), 1.0) * track;
    base = mix(base, vec4(0.0, 0.0, 0.0, 1.0), shadow);
    if (inside == 0.0) {
        fragColor = base * qt_Opacity;
        return;
    }

    // A concave face compresses the track vertically and moves its covered
    // tip toward the center. At the opposite shoulder the rail widens again.
    vec2 pos = 2.0 * q / thumbSize;
    float shoulder = smoothstep(0.45, 1.0, abs(pos.x));
    vec2 ray = p + glass * (0.28 * q + vec2(0.035 * shift, 0.03 * q.y));
    // The free side curls back into the uncompressed strip at the lip.
    float overhang = sign(pos.x) * shift + 0.5 * (thumbSize.x - railSize.x);
    float join = 1.0 - smoothstep(-0.4, 3.4, overhang);
    float curl = glass * shoulder * join;
    ray.x -= 0.31 * curl * q.x;
    ray.y *= 1.0 - 0.24 * curl * smoothstep(0.1, 0.8, abs(pos.y));
    float band = coverage(capsule(ray, railSize).z, aa + 4.6 * haze);
    // The open parts of the lens transmit the actual panel underneath.
    vec4 face = vec4(color, 1.0) * band;
    float rim = bell((depth - 0.65) / 0.62);
    float reflection = coverage(capsule(p - lens.xy * 6.0, railSize).z, 2.5);
    face = mix(face, vec4(color, 1.0), 0.52 * reflection * rim);
    face = mix(face, vec4(0.0, 0.02, 0.04, 1.0), (0.26 + 0.24 * band) * rim + 0.09 * bell(depth / 3.4));
    vec2 key = normalize(vec2(-0.65, -0.76) + 0.48 * glint * clamp(light / railSize, -1.0, 1.0));
    float shine = specular(lens, pos, key, aa, spot);
    float wash = 0.018 + 0.055 * spot + 0.055 * bell((depth - 2.2) / 1.6);
    face = mix(face, vec4(1.0), min(1.0, wash + (0.7 - 0.56 * band) * shine));
    vec4 porcelain = vec4(vec3(0.985, 0.992, 1.0) - 0.04 * rim, 1.0);
    fragColor = mix(base, mix(porcelain, face, glass), inside) * qt_Opacity;
}
