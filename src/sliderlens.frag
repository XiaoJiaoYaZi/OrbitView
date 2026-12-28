#version 440
#extension GL_GOOGLE_include_directive : require
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 extent;
    vec2 thumbSize;
    float lag;
    float lift;
    float glint;
    vec2 light;
    vec4 rail; // first stop, travel, current stop, thickness
    float direction;
    vec4 accent;
    vec4 inactive;
};
#include "glass.glsl"

void main() {
    vec2 p = qt_TexCoord0 * extent - vec2(rail.z, extent.y * 0.5);
    vec2 q = p + vec2(lag * 0.5, 0.0);
    vec3 lens = capsule(q, thumbSize * 0.5);
    float aa = max(0.01, 0.65 * fwidth(p.x));
    float inside = coverage(lens.z, aa);
    float depth = max(0.0, -lens.z);
    // Bend the strip only where it crosses the curved wall. The round
    // progress cap is anchored to the logical handle, not the stretched lens.
    float r = rail.w * 0.5;
    float bend = bell((depth - 1.4) / 1.55) * inside;
    float y = p.y * (1.0 - 0.23 * bend);
    float x = p.x + rail.z - rail.x;
    float track = coverage(length(vec2(x - clamp(x, 0.0, rail.y), y)) - r, aa);
    float progress = direction > 0.0 ? rail.z - rail.x : rail.x + rail.y - rail.z;
    float tip = length(vec2(max(0.0, direction * p.x + r), y)) - r;
    float fill = coverage(tip, aa) * smoothstep(0.0, r, progress);
    fill = mix(1.0, fill, smoothstep(0.0, r, rail.y - progress));
    vec4 strip = mix(inactive, accent, fill) * track;

    // A diffuse cast shadow behind the lens, not a dark backing plate.
    vec2 shift = vec2(0.0, 1.5 + 1.8 * lift);
    float d = capsule(q - shift, thumbSize * 0.5).z;
    float shadow = 0.115 * bell(max(0.0, d + 1.0) / (4.0 + 3.0 * lift)) * (1.0 - inside);
    vec4 result = strip + vec4(0.0, 0.0, 0.0, shadow) * (1.0 - strip.a);
    if (inside > 0.0) {
        vec2 pos = 2.0 * q / thumbSize;
        vec2 delta = p - light;
        float spot = glint * exp(-dot(delta, delta) / 360.0);
        vec2 key = normalize(vec2(-0.62, -0.78) + 0.44 * glint * clamp(light / thumbSize, -1.0, 1.0));
        float lip = bell((depth - 0.8) / 0.7);
        // Soft, asymmetric reflection just above the strip. Keep the lower face clear.
        float sky = bell((pos.y + 0.42 - 0.08 * pos.x) / 0.28);
        float shade = 0.21 * lip + 0.045 * bell((depth - 2.0) / 1.8)
                    + (0.058 + 0.028 * pos.x) * sky * (1.0 - track);
        result = mix(result, vec4(0.0, 0.01, 0.025, 1.0), inside * shade);
        float shine = specular(lens, pos, key, aa, spot);
        float wash = 0.009 + 0.030 * spot + 0.038 * (1.0 - lift)
                   + 0.095 * bell((pos.y + 0.67) / 0.31) + 0.095 * bell((pos.y - 0.84) / 0.20);
        float reflection = (0.10 + shine) * lip + 0.35 * shine + wash;
        result = mix(result, vec4(1.0), inside * min(1.0, reflection) * (1.0 - 0.83 * track));
    }
    fragColor = result * qt_Opacity;
}
