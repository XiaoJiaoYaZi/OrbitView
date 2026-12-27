#version 440
#extension GL_GOOGLE_include_directive : require
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 extent;
    vec2 origin;
    float padding; // shadow margin
    vec2 sceneSize;
    float travel;
    float pressure;
    float glint;
    vec2 light;
    float lag;
};
layout(binding = 1) uniform sampler2D sceneTexture;
layout(binding = 2) uniform sampler2D blurTexture;
layout(binding = 3) uniform sampler2D labelTexture;

// Outward normal and signed distance, in logical pixels.
vec3 capsule(vec2 p, vec2 halfSize) {
    float span = halfSize.x - halfSize.y;
    p.x -= clamp(p.x, -span, span);
    float len = length(p);
    return vec3(p / max(len, 0.001), len - halfSize.y);
}

#include "glass.glsl"

vec2 captureUV(vec2 p) {
    return (origin + p) / sceneSize;
}

// Rounded bevel viewed head-on. Apply Snell's law at the first interface
// (air to glass, n = 1.5), then intersect the ray with the backdrop plane.
float rayShift(float d, float width) {
    float s = clamp(1.0 + d / width, 0.0, 1.0);
    s *= s;
    float c = sqrt(1.0 - s * s);
    float t = sqrt(2.25 - s * s);
    return s * (t - c) / (c * t + s * s);
}

void main() {
    vec2 p = qt_TexCoord0 * (extent + 2.0 * padding) - padding;
    vec2 center = extent * 0.5;
    vec2 q = p - center;
    vec3 shell = capsule(q, center);
    float aa = max(0.01, 0.65 * fwidth(p.x));
    float base = coverage(shell.z, aa);
    float stride = center.x - 4.0;
    float stretch = max(0.0, 4.0 * travel * (1.0 - travel));
    // Keep the leading edge under the pointer. Lay the extra width behind it
    // and slightly flatten the dome in proportion to the extension.
    vec2 local = q - vec2((travel - 0.5) * stride - 0.5 * lag, 0.0);
    vec2 size = vec2(0.5 * stride, center.y - 4.0) + pressure * vec2(6.0, 7.3)
              + stretch * (1.0 - pressure) * vec2(9.0, -1.15)
              + abs(lag) * vec2(0.5, -0.18);
    // Taper the trailing end and round the leading end during a reversal.
    local.y *= 1.0 - 0.005 * lag * clamp(local.x / size.x, -1.0, 1.0);
    vec3 lens = capsule(local, size);
    float inside = coverage(lens.z, aa);
    float mask = max(base, inside);
    float shadowDistance = capsule(q - vec2(0.0, 2.2), center).z;
    float shadow = 0.32 * exp(-max(shadowDistance, 0.0) * 0.44);
    float contact = capsule(local - vec2(0.0, 1.6 + pressure), size).z;
    float dropShadow = (0.32 - 0.09 * pressure) * exp(-max(0.0, contact) * 0.52);
    if (mask == 0.0) {
        fragColor = vec4(0.0, 0.0, 0.0, max(shadow, dropShadow) * qt_Opacity);
        return;
    }
    // Trace through the moving lens first. Only the short gap to the track
    // affects where we see its rim; the rest of the bend acts on the scene.
    float inner = rayShift(lens.z, 9.0) * inside;
    // In the lifted state the face goes concave: the rays fan out, pulling
    // the track inward in the middle and easing back at the shoulders.
    float bevel = pressure * inside;
    vec2 pos = local / size;
    float shoulder = smoothstep(0.28, 0.65, abs(pos.x));
    float slope = smoothstep(-15.0, 0.0, lens.z);
    vec2 bowl = pos * (1.25 + 7.0 * slope);
    vec2 trackPoint = p + bevel * bowl * vec2(0.25, 0.52 - 0.75 * shoulder);
    vec3 track = capsule(trackPoint - center, center);
    float trackMask = coverage(track.z, aa);
    float trackDepth = max(0.0, -track.z);
    // The lower bevel wraps nearby detail back into the lip. It refracts
    // underneath the selection as well as along the exposed ends.
    float outer = rayShift(track.z, 12.0) * trackMask;
    // At each end a broad, shallow wall feeds a tight return at the lip.
    // The return cuts through the image before it can form a second outline.
    float roundEnd = smoothstep(center.x - 1.4 * center.y, center.x - 0.8 * center.y,
                                abs(trackPoint.x - center.x));
    float wrap;
    vec2 fold = foldRay(track, trackMask, roundEnd, 1.0, wrap);
    vec2 dome = lens.xy * (12.0 * inner);
    vec2 offset = fold + mix(dome, -inside * bowl, pressure);
    vec2 ray = p - offset - 0.042 * (1.0 - pressure) * inside * local;
    vec2 uv = captureUV(ray);
    vec2 split = (0.042 * offset + 0.028 * fold) / sceneSize;
    // Integrate the compressed detail across the turn; a single tap per
    // channel makes small lights flash red or blue as the scene moves.
    vec3 left = texture(sceneTexture, uv - split).rgb;
    vec3 mid = texture(sceneTexture, uv).rgb;
    vec3 right = texture(sceneTexture, uv + split).rgb;
    vec3 clear = mix(vec3(left.r, mid.g, right.b), 0.25 * (left + 2.0 * mid + right), 0.84 * wrap);
    vec3 fog = texture(blurTexture, (origin + ray) / sceneSize).rgb;
    float curve = min(1.0, wrap + inner);
    // Adapt to broad bright backgrounds, not individual highlights. Dimming
    // each bright texel independently can turn white strokes darker than gray.
    float field = dot(fog, vec3(0.213, 0.715, 0.072));
    float glare = smoothstep(0.55, 0.95, field);
    vec3 bg = mix(clear, fog, (0.035 + 0.035 * inside) * (1.0 - curve));
    bg *= 1.0 - 0.38 * glare;

    // Gather nearby scene colors into the reversing strip at the silhouette.
    vec2 normal = mix(track.xy, lens.xy, inside);
    // The reflected image is compressed into a thin band. Filter along its
    // normal so that point lights don't blink as they sweep across the lip.
    vec2 mirror = p + normal * (8.5 - 16.0 * min(1.0, mix(outer, inner, inside)));
    vec3 reflected = 0.50 * texture(sceneTexture, captureUV(mirror)).rgb
                   + 0.25 * texture(sceneTexture, captureUV(mirror + normal * 1.3)).rgb
                   + 0.25 * texture(sceneTexture, captureUV(mirror - normal * 1.3)).rgb;
    vec3 ambient = texture(blurTexture, (origin + p + normal * 18.0) / sceneSize).rgb;
    vec2 delta = p - light;
    float spot = glint * exp(-dot(delta, delta) / 740.0);
    vec2 tilt = clamp(light / extent - 0.5, -0.5, 0.5) * glint;
    vec2 key = normalize(vec2(-0.68, -0.73) + tilt * 0.92);
    float outerLight = specular(track, (trackPoint - center) / center, key, aa, spot) * trackMask;
    vec2 movingKey = normalize(key + vec2(0.27 + 0.18 * (travel - 0.5), 0.0));
    float innerLight = specular(lens, local / size, movingKey, aa, spot);
    float depth = max(0.0, -mix(shell.z, lens.z, inside));
    float shade = (1.0 - inside) * dropShadow + 0.26 * bell((depth - 1.45) / 1.05);
    float y = clamp(p.y / extent.y, 0.0, 1.0);
    // Keep the glint local on the face while the two rims follow the light angle.
    float wash = 0.005 + 0.042 * pow(1.0 - y, 4.0) + (0.135 - 0.11 * pressure) * spot;
    float face = (0.065 + 0.054 * pow(y, 3.0)) * (1.0 - 0.84 * pressure);
    vec3 glass = mix(bg, vec3(0.91, 0.96, 1.0), wash + inside * face) * (1.0 - shade);
    // Narrow detail reflected inside the lip, then a wider patch of bounced light.
    glass += reflected * 0.52 * bell((depth - 1.55) / 1.03);
    glass += (ambient * 0.48 + 0.033) * bell((depth - 2.9) / 2.2);
    // The covered lip still reflects its own surroundings, not the lens's.
    vec2 rimRay = trackPoint + track.xy * (8.0 - 15.0 * outer);
    vec3 rim = texture(sceneTexture, captureUV(rimRay)).rgb;
    glass += (rim * 0.36 + 0.024) * inside * trackMask * bell((trackDepth - 1.65) / 1.4);
    // Through the hollow the track ends short of the outer silhouette.
    // Let the surroundings show through the gap, darker at grazing angles.
    float cap = bevel * smoothstep(-0.95, 1.2, track.z);
    glass = mix(glass, mix(clear, reflected, 0.22) * 0.36, cap);
    glass *= 1.0 - bevel * 0.34 * bell((depth - 1.8) / 1.65);
    float grazing = 0.5 + 0.5 * dot(lens.xy, movingKey);
    glass += bevel * (0.028 + 0.085 * grazing) * bell((depth - 0.55) / 0.5)
           * (vec3(0.64, 0.83, 1.0) + reflected);
    // Transmit the track highlight through the raised glass, with a softer
    // contrast than the free surface. Both highlights follow the pointer.
    float shine = outerLight * (1.0 - 0.56 * inside)
                + inside * innerLight * (0.6 - 0.43 * pressure);
    glass = mix(glass, vec3(1.0), min(shine, 1.0));

    // Composite after lighting so the uncovered labels remain sharp.
    // Only the area covered by the moving lens is warped and color-separated.
    vec2 shadowOffset = vec2(0.0, 1.0);
    float ink = texture(labelTexture, p / extent).a;
    float under = texture(labelTexture, (p - shadowOffset) / extent).a;
    vec3 plain = mix(glass * (1.0 - 0.48 * under), vec3(0.855, 0.886, 0.933), ink);
    if (inside > 0.0) {
        float lift = min(1.0, pressure + (1.0 - pressure) * stretch);
        vec3 alpha = vec3(ink);
        if (lift > 0.0) {
            // Register both icons with their own anchors. Gather strokes from
            // outside the sides of the lifted lens, leaving the center legible.
            vec2 anchor = center + vec2(sign(q.x) * 0.5 * stride, -5.0);
            float roll = bell(depth / 6.8) * (0.16 + 0.84 * abs(lens.x));
            vec2 rest = -(p - anchor) * 0.115 - lens.xy * (4.1 * roll);
            // The same curved side wall catches both symbols and type. The
            // sample direction reverses near the lip, folding strokes back
            // along the local normal rather than stretching the whole label.
            float wall = slope * shoulder;
            float curl = shoulder * smoothstep(-10.0, 0.0, lens.z);
            vec2 pull = vec2(7.0, -3.5) * pos * wall - vec2(12.0, 6.5) * lens.xy * curl;
            vec2 glyph = p + lift * mix(rest, pull, pressure);
            // Overlap the color bands so thin strokes soften as they fold.
            vec2 fringe = lens.xy * lift * mix(0.78 * roll, 1.65 * wall, pressure);
            float inkR = texture(labelTexture, (glyph + fringe) / extent).a;
            float inkG = texture(labelTexture, glyph / extent).a;
            float inkB = texture(labelTexture, (glyph - fringe) / extent).a;
            float rg = texture(labelTexture, (glyph + 0.5 * fringe) / extent).a;
            float gb = texture(labelTexture, (glyph - 0.5 * fringe) / extent).a;
            alpha = mix(vec3(inkR, inkG, inkB), vec3(rg, 0.5 * (rg + gb), gb), 0.58 * pressure);
            under = texture(labelTexture, (glyph - shadowOffset) / extent).a;
        }
        // Suppress color fringes where the bevel rises above the artwork.
        alpha *= 1.0 - lift * (1.0 - smoothstep(0.0, 1.6 + 3.0 * pressure, depth));
        vec3 tint = mix(vec3(0.46, 0.85, 1.0), vec3(0.055, 0.68, 1.0), lift);
        vec3 selected = mix(glass * (1.0 - 0.48 * under), tint, alpha);
        plain = mix(plain, selected, inside);
    }
    fragColor = vec4(plain * mask, mix(max(shadow, dropShadow), 1.0, mask)) * qt_Opacity;
}
