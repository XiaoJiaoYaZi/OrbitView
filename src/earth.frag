#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform State {
    mat4 qt_Matrix;
    float qt_Opacity;
    float radius;
    vec3 eye;
    vec3 east;
    vec3 north;
    vec3 sun;
};
layout(binding = 1) uniform sampler2D dayMap;
layout(binding = 2) uniform sampler2D lightMap;

void main() {
    vec2 p = (qt_TexCoord0 - 0.5) * vec2(2.46, -2.46);
    float d = length(p);
    float rim = (d - 1.0) * radius;
    float t = d / 1.23;
    vec4 glow = mix(vec4(65,168,255,146), vec4(30,112,228,68), clamp((t-.81)/.025,0.,1.));
    glow = mix(glow, vec4(19,69,167,0), clamp((t-.835)/.165,0.,1.)) / 255.;
    glow.rgb *= glow.a;
    if (rim < 0.6) {
        float z = sqrt(max(0., 1. - dot(p,p)));
        vec3 n = normalize(eye*z + east*p.x + north*p.y);
        const float pi = 3.14159265359;
        vec2 uv = vec2(.5 + atan(n.y,n.x)/(2.*pi), .5 - asin(clamp(n.z,-1.,1.))/pi);
        vec3 day = texture(dayMap, uv).rgb;
        vec3 night = texture(lightMap, uv).rgb;
        float light = dot(n, sun);
        float lit = smoothstep(-.11111111, .11111111, light);
        float intensity = .135 + lit * (.36 + .71 * sqrt(max(0.,light)));
        float lights = (1.-lit) * (night.r*1.35 + night.b*.68);
        float edge = (1.-z)*(1.-z)*(.36 + lit*.64);
        float haze = (.17 + .83*lit) * night.g;
        vec3 surface = day*intensity + lights*vec3(1,.78,.46)
            + (vec3(4,10,21) + edge*vec3(64,151,236) + haze*vec3(0,23,55))/255.;
        glow = mix(glow, vec4(min(surface,vec3(1)),1), 1.-smoothstep(-.6,.6,rim));
    }
    float line = (1.-smoothstep(.15,1.05,abs(rim))) * .608;
    fragColor = qt_Opacity * mix(glow, vec4(131./255.,208./255.,1,1), line);
}
