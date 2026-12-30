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

#ifndef FAR_DEGREE
#  define FAR_DEGREE 0     // 0 = промотка выключена (cos, exp, ... — своя динамика)
#endif

#ifndef FAR_RADIUS        // FAR_RADIUS >= 1e4 * (граница Коши корней)
#  define FAR_RADIUS 1e6  // для многочленов a_0 + a1z + ... + a_nz^n: max|a_k/a_d|
#endif

#if (FAR_DEGREE > 0)
int farForward(inout vec2 z) {
    const float R = float(FAR_RADIUS);
    float r = cnorm(z);
    if (r < R) return 0;
    float c = 1.0 - u_p[0] / float(FAR_DEGREE);
    if (c <= 0.0 || c >= 1.0) return 0;
    float k = ceil(log(r / R) / (-log(c)));
    z *= pow(c, k);
    return int(k);
}
#else
int farForward(inout vec2 z) { return 0; }
#endif

void main() {
    vec2 z = u_center + (gl_FragCoord.xy - 0.5 * u_res) * u_scale;
    float relax = u_p[0];
    float it = 0.0;        // настоящие итерации — может быть огромной, это честно
    int   work = 0;        // реальная работа — по ней бюджет
    bool converged = false, singular = false;

    while (work < u_maxIter) {
        int skip = farForward(z);          // возврат из бесконечности за один шаг
        work += 1;
        if (skip > 0) { it += float(skip); continue; }

        vec4 fd = f_df(z);
        if (cnorm(fd.zw) == 0.0) { singular = true; break; }   // f'(z) = 0 ровно
        vec2 dz = cdiv(fd.xy, fd.zw);
        vec2 nz = z - relax * dz;
        it += 1.0;

        if (isnan(nz.x) || isnan(nz.y) || isinf(nz.x) || isinf(nz.y)) {
            singular = true; break;        // вышли за пределы float — честно помечаем
        }
        bool stuck = (nz == z);            // шаг меньше ulp: дальше float не умеет
        z = nz;
        float tol = u_eps * max(1.0, cnorm(z));
        if (stuck || cnorm(dz) <= tol) { converged = true; break; }
    }

    vec3 col = vec3(0.5+0.5*cos(z.x + dot(z, z)), 0.5+0.5*sin(z.y + 0.9*dot(z, z)), 0.5+0.5*tanh(z.x*z.x + z.y*z.y));
    if (!converged) col = vec3(2, 0.3*sin(u_center.x/u_scale), 0.3*cos(u_center.y/u_scale)); // пусть мерцает при зуме
    if (singular) col = vec3(0.0);
    outColor = vec4(col, 1.0);
}