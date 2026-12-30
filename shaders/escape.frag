#version 330 core
#include "common/complex.glsl"

out vec4 outColor;

uniform vec2  u_res;
uniform vec2  u_center;
uniform float u_scale;
uniform int   u_maxIter;
uniform float u_p[16];
uniform int   u_colorMode;

{{FUNCTION_BODY}}

void main() {
    vec2 p = u_center + (gl_FragCoord.xy - 0.5 * u_res) * u_scale;
    vec2 c = seedC(p);
    vec2 z = initZ(p);
    float mu = -1.0;
    int work = 0;

    for (int i = 0; i < u_maxIter; ++i) {
        z = stepFn(z, c);
        work = i;
        float m2 = dot(z, z);
        if (m2 > 1024.0) {
            mu = float(i) + 1.0 - log2(0.5 * log2(m2));
            break;
        }
        if (isnan(z.x) || isnan(z.y)) break;
    }

    vec3 col = vec3(0.0);
    if (u_colorMode == 0) {
        if (mu >= 0.0)
            col = 0.5 + 0.5 * cos(6.2831853 * (0.02 * mu + vec3(0.0, 0.33, 0.67)));
    } else if (u_colorMode == 1) {
        if (mu >= 0.0) {
            float h = fract(mu * 0.1);
            col = 0.5 + 0.5 * cos(6.2831853 * (h + vec3(0.0, 0.33, 0.67)));
        }
    } else {
        if (mu >= 0.0)
            col = vec3(0.5 + 0.5 * sin(mu * 0.1), 0.5 + 0.5 * cos(mu * 0.07), 0.5 + 0.5 * sin(mu * 0.13));
    }
    outColor = vec4(col, 1.0);
}