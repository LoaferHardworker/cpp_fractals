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

int farForward(inout vec2 z) {
    const float R = 1e6;                       // R^5 = 1e30
    float r = cnorm(z);
    if (r < R) return 0;
    float c = 1.0 - u_p[0] / 5.0;              // асимптотическое сжатие с учётом релаксации
    if (c <= 0.0 || c >= 1.0) return 0;
    float k = ceil(log(r / R) / (-log(c)));
    if (k < 1.0) return 0;                     // обязательно: иначе вечный холостой цикл
    z *= pow(c, k);
    return int(min(k, 1e9));                   // min — чтобы не переполнить int
}

void main() {
    // vec2 z = u_center + (gl_FragCoord.xy - 0.5 * u_res) * u_scale;
    // float relax = u_p[0];          // релаксация: 1.0 = классический Ньютон
    // float it = 0.0;
    // bool converged = false, bad = false;

    // for (int i = 0; i < u_maxIter; ++i) {
    //     vec4 fd = f_df(z);         // (Re f, Im f, Re f', Im f')
    //     vec2 dz = cdiv(fd.xy, fd.zw);
    //     z -= relax * dz;
    //     it = float(i);
    //     if (isnan(z.x) || isnan(z.y) || cnorm(z) > 1e12) { bad = true; break; }
    //     if (cnorm(dz) < u_eps) { converged = true; break; }
    // }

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
        if (stuck || cnorm(dz) <= u_eps) { converged = true; break; }
    }

    vec3 col = vec3(0.5+0.5*cos(z.x + dot(z, z)), 0.5+0.5*sin(z.y + 0.9*dot(z, z)), 0.5+0.5*tanh(z.x*z.x + z.y*z.y));
    outColor = vec4(col, 1.0);
}