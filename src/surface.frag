#version 440
#extension GL_GOOGLE_include_directive : require
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 extent;
    vec2 origin;
    vec2 sceneSize;
    vec2 light;
    float radius;
    float frost;
    float pressure;
    float glint;
    vec4 tint;
    float railOpacity;
    vec4 railRect;
};
layout(binding = 1) uniform sampler2D sceneTexture;
layout(binding = 2) uniform sampler2D blurTexture;
layout(binding = 3) uniform sampler2D railTexture;

#include "glass.glsl"

// Signed distance and outward normal for horizontal/vertical capsules and panels.
vec3 roundedBox(vec2 p, vec2 halfSize, float r) {
    vec2 d = abs(p) - halfSize + r;
    vec2 corner = max(d, vec2(0.0));
    float len = length(corner);
    vec2 axis = d.x > d.y ? vec2(1.0, 0.0) : vec2(0.0, 1.0);
    vec2 n = len > 0.001 ? corner / len : axis;
    return vec3(sign(p) * n, len + min(max(d.x, d.y), 0.0) - r);
}

void main() {
    vec2 p = qt_TexCoord0 * extent;
    vec2 halfSize = extent * 0.5;
    vec2 q = p - halfSize;
    vec3 edge = roundedBox(q, halfSize, radius);
    float aa = max(0.01, 0.65 * fwidth(p.x));
    float mask = coverage(edge.z, aa);
    if (mask <= 0.0) {
        fragColor = vec4(0.0);
        return;
    }
    float depth = max(-edge.z, 0.0);
    float scale = clamp(radius / 26.0, 0.26, 1.0);
    vec2 ends = smoothstep(halfSize - radius * 1.4, halfSize - radius * 0.8, abs(q));
    float wrap;
    vec2 fold = foldRay(edge, mask, ends.x * ends.y, scale, wrap);
    // Pressing lifts the face into a concave lens. Keep the rim folded.
    vec2 pos = q / halfSize;
    vec2 ray = p - fold + pressure * pos * (1.3 + 6.6 * wrap) * scale;
    vec2 uv = (origin + ray) / sceneSize;
    vec3 fog = texture(blurTexture, uv).rgb;
    vec3 clear = texture(sceneTexture, uv).rgb;
    if (wrap > 0.0) {
        vec2 split = 0.07 * fold / sceneSize;
        vec3 a = texture(sceneTexture, uv - split).rgb;
        vec3 b = texture(sceneTexture, uv + split).rgb;
        clear = mix(vec3(a.r, clear.g, b.b), (a + clear * 2.0 + b) * 0.25, 0.84 * wrap);
    }
    float field = dot(fog, vec3(0.213, 0.715, 0.072));
    float veil = frost * (1.0 - smoothstep(0.0, 0.78, wrap));
    vec3 glass = mix(clear, fog, veil) * (1.0 - 0.46 * smoothstep(0.38, 0.90, field));
    glass = mix(glass, vec3(0.035, 0.072, 0.14), veil * 0.6);
    // Refract the timeline ticks or the switch track, never the thumb itself.
    if (railRect.z > 0.0) {
        vec2 railUV = (ray - railRect.xy) / railRect.zw;
        if (all(greaterThanEqual(railUV, vec2(0.0))) && all(lessThanEqual(railUV, vec2(1.0)))) {
            vec4 rail = texture(railTexture, railUV) * railOpacity;
            glass = glass * (1.0 - rail.a) + rail.rgb;
        }
    }
    glass = glass * (1.0 - tint.a) + tint.rgb;
    vec2 delta = p - light;
    float spot = glint * exp(-dot(delta, delta) / (740.0 * scale));
    vec2 key = normalize(vec2(-0.68, -0.73) + glint * clamp(light / extent - 0.5, -0.5, 0.5) * 0.92);
    float wash = 0.005 + 0.042 * pow(1.0 - qt_TexCoord0.y, 4.0) + 0.135 * spot * (1.0 - 0.58 * frost);
    glass = mix(glass, vec3(0.91, 0.96, 1.0), wash);
    if (depth < 10.0) {
        vec2 mirror = p + edge.xy * (8.5 - 16.0 * wrap) * scale;
        vec3 reflected = texture(sceneTexture, (origin + mirror) / sceneSize).rgb;
        glass *= 1.0 - 0.26 * bell((depth - 1.45) / 1.05);
        glass += reflected * 0.52 * bell((depth - 1.55) / 1.03);
        glass += (fog * 0.48 + 0.033) * bell((depth - 2.9) / 2.2);
        glass = mix(glass, vec3(1.0), min(1.0, specular(edge, pos, key, aa, spot)));
    }
    fragColor = vec4(glass, 1.0) * (mask * qt_Opacity);
}
