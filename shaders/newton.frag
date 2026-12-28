#version 330 core
#include "common/complex.glsl"

out vec4 outColor;

uniform vec2  u_res;       // размер ЦЕЛИ рендера, не окна
uniform vec2  u_center;    // центр вида (float-часть double-камеры)
uniform float u_scale;     // комплексных единиц на ПИКСЕЛЬ ЦЕЛИ
uniform int   u_maxIter;
uniform float u_eps;
uniform float u_p[8];      // именованные параметры из Document

// {{FUNCTION_BODY}}

const vec2 ROOTS[3] = vec2[3](
    vec2( 1.0,  0.0),
    vec2(-0.5,  0.8660254038),
    vec2(-0.5, -0.8660254038));

const vec3 COLORS[3] = vec3[3](
    vec3(0.95, 0.55, 0.20),
    vec3(0.20, 0.75, 0.85),
    vec3(0.70, 0.35, 0.90));

void main() {
    vec2 z = u_center + (gl_FragCoord.xy - 0.5 * u_res) * u_scale;
    float relax = u_p[0];          // релаксация: 1.0 = классический Ньютон
    float it = 0.0;
    bool converged = false, bad = false;

    for (int i = 0; i < u_maxIter; ++i) {
        vec4 fd = f_df(z);         // (Re f, Im f, Re f', Im f')
        vec2 dz = cdiv(fd.xy, fd.zw);
        z -= relax * dz;
        it = float(i);
        if (isnan(z.x) || isnan(z.y) || dot(z, z) > 1e24) { bad = true; break; }
        if (dot(dz, dz) < u_eps * u_eps) { converged = true; break; }
    }

    vec3 col = vec3(cos(z.x + z.x*z.x + z.y * z.y + 1.5), sin(z.x + z.x*z.x + z.y * z.y), 2*tanh(z.x*z.x + z.y * z.y))
        * (0.05 + 5*pow(it / u_maxIter*0.87, 1.2));
    // if (converged && !bad) {
    //     int root = -1;
    //     float best = 1e-3;
    //     for (int i = 0; i < 3; ++i) {
    //         float d = distance(z, ROOTS[i]);
    //         if (d < best) { best = d; root = i; }
    //     }
    //     if (root >= 0) {
    //         float shade = pow(0.93, it);
    //         col = COLORS[root] * (0.18 + 0.82 * shade);
    //     }
    // }
    outColor = vec4(col, 1.0);
}