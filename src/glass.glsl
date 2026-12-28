float coverage(float d, float aa) {
    return 1.0 - smoothstep(-aa, aa, d);
}

float bell(float x) { return exp(-x * x); }

// Outward normal and signed distance, in logical pixels.
vec3 capsule(vec2 p, vec2 halfSize) {
    float span = halfSize.x - halfSize.y;
    p.x -= clamp(p.x, -span, span);
    float len = length(p);
    return vec3(p / max(len, 0.001), len - halfSize.y);
}

// The surface normal along the straight runs also turns slightly toward
// the ends. Narrow grazing reflections feather into a wider inner caustic.
float specular(vec3 edge, vec2 pos, vec2 axis, float aa, float spot) {
    vec2 n = normalize(edge.xy + 0.56 * pos + vec2(0.0001));
    float alignment = dot(n, axis);
    float key = pow(max(alignment, 0.0), 8.0);
    float fill = pow(max(-alignment, 0.0), 8.0);
    float glancing = key + 0.88 * fill + 0.56 * spot;
    float depth = max(-edge.z, 0.0);
    float lip = coverage(depth - (0.52 + 0.52 * glancing), aa);
    float focus = bell((depth - 2.2 + 1.45 * glancing) / 1.1);
    float softbox = bell((depth - 1.3) / 3.1);
    return (0.13 + 0.64 * glancing) * lip + (0.016 + 0.22 * glancing) * focus
         + 0.095 * glancing * softbox;
}

// A shallow outward sweep followed by a tight return just inside the lip.
// Scale both distances and displacements for small controls.
vec2 foldRay(vec3 edge, float mask, float endWeight, float scale, out float wrap) {
    float d = edge.z / scale;
    wrap = smoothstep(-mix(13.0, 20.0, endWeight), 0.0, d) * mask;
    float turn = smoothstep(-mix(9.0, 12.5, endWeight), 0.0, d) * mask;
    return edge.xy * (mix(13.0, 15.0, endWeight) * turn - 4.5 * wrap) * scale;
}
