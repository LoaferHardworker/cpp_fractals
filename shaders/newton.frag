#version 330 core
#include "common/complex.glsl"
#include "common/dual.glsl"
#include "common/rootcolor.glsl"

out vec4 outColor;

uniform vec2  u_res;
uniform vec2  u_center;
uniform float u_scale;
uniform float u_unitsPerPixel;
uniform int   u_maxIter;
uniform float u_eps;
uniform float u_p[16];
uniform int   u_colorMode;

{{FUNCTION_BODY}}
#include "common/newton_iter.glsl"

void main() {
    vec2 z0 = u_center + (gl_FragCoord.xy - 0.5 * u_res) * u_scale;
    NewtonResult r = newtonIterate(z0);

    vec3 col;
    if (r.singular) {
        col = vec3(0.0);
    } else if (!r.converged) {
        col = vec3(0.10, 0.02, 0.02);
    } else if (u_colorMode == 0) {
        int id = nearestRoot(r.z);
        col = (id >= 0)
            ? rootPalette(id) * (0.18 + 0.82 * pow(0.93, float(r.work)))
            : vec3(0.10, 0.02, 0.02);          // корень ещё не найден пробой
    } else if (u_colorMode == 1) {
        float phase = atan(r.z.y, r.z.x) / 6.2831853;
        col = 0.5 + 0.5 * cos(6.2831853 * (phase + vec3(0.0, 0.33, 0.67) + 0.02 * float(r.work)));
    } else {
        float m = sqrt(dot(r.z, r.z));
        col = vec3(0.5 + 0.5 * cos(r.z.x + m),
                   0.5 + 0.5 * sin(r.z.y + 0.9 * m),
                   0.5 + 0.5 * tanh(m));
    }
    outColor = vec4(col, 1.0);
}