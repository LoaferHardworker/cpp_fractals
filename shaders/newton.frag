#version 330 core
#include "common/complex.glsl"
#include "common/dual.glsl"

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

#ifndef FAR_DEGREE
#  define FAR_DEGREE 0
#endif
#ifndef FAR_RADIUS
#  define FAR_RADIUS 1e6
#endif

#if (FAR_DEGREE > 0)
int farForward(inout vec2 z, float relax) {
    const float R = float(FAR_RADIUS);
    float r = cnorm(z);
    if (r < R) return 0;
    float c = 1.0 - relax / float(FAR_DEGREE);
    if (c <= 0.0 || c >= 1.0) return 0;
    float k = ceil(log(r / R) / (-log(c)));
    z *= pow(c, k);
    return int(k);
}
#else
int farForward(inout vec2 z, float relax) { return 0; }
#endif

void main() {
    vec2 z = u_center + (gl_FragCoord.xy - 0.5 * u_res) * u_scale;

    // Основная защита от relax<=0 теперь в UI (кламп по minv/maxv).
    // Здесь — страховка на случай прямого вызова с нулём; одно значение на весь шейдер,
    // farForward получает его параметром и не читает u_p[0] отдельно.
    float relax = u_p[0];
    if (!(relax > 1e-6)) relax = 1.0;

    int  work = 0;
    bool converged = false, singular = false;

    while (work < u_maxIter) {
        int skip = farForward(z, relax);
        work += 1;
        if (skip > 0) continue;

        vec4 fd = f_df(z);
        if (cnorm(fd.zw) < 1e-30) { singular = true; break; }
        vec2 dz = cdiv(fd.xy, fd.zw);
        vec2 nz = z - relax * dz;

        if (isnan(nz.x) || isnan(nz.y) || isinf(nz.x) || isinf(nz.y)) { singular = true; break; }
        bool stuck = (nz == z);
        z = nz;
        float tol = max(u_eps * max(1.0, cnorm(z)), 0.05 * u_unitsPerPixel);
        if (stuck || cnorm(dz) <= tol) { converged = true; break; }
    }

    vec3 col;
    if (singular) {
        col = vec3(0.0);
    } else if (!converged) {
        col = vec3(0.10, 0.02, 0.02);
    } else if (u_colorMode == 0) {
        float h = fract(sin(dot(floor(z * 64.0 + 0.5), vec2(12.9898, 78.233))) * 43758.5453);
        col = (0.5 + 0.5 * cos(6.2831853 * (h + vec3(0.0, 0.33, 0.67))))
            * (0.18 + 0.82 * pow(0.93, float(work)));
    } else if (u_colorMode == 1) {
        float phase = atan(z.y, z.x) / 6.2831853;
        col = 0.5 + 0.5 * cos(6.2831853 * (phase + vec3(0.0, 0.33, 0.67) + 0.02 * float(work)));
    } else {
        col = vec3(
            0.5 + 0.5 * cos(z.x + sqrt(dot(z, z))),
            0.5 + 0.5 * sin(z.y + 0.9 * sqrt(dot(z, z))),
            0.5 + 0.5 * tanh(sqrt(dot(z, z))));
    }
    outColor = vec4(col, 1.0);
}