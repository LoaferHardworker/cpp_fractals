#version 330 core
// >>> common/complex.glsl
// vec2 = (re, im)
vec2 cmul(vec2 a, vec2 b) {
    return vec2(a.x*b.x - a.y*b.y, a.x*b.y + a.y*b.x);
}
vec2 csqr(vec2 a) {
    return vec2(a.x*a.x - a.y*a.y, 2.0*a.x*a.y);
}
vec2 cdiv(vec2 a, vec2 b) {
    float d = max(dot(b, b), 1e-30);          // защита от f'(z) = 0
    return vec2(dot(a, b), a.y*b.x - a.x*b.y) / d;
}
// <<< common/complex.glsl

out vec4 outColor;

uniform vec2  u_res;       // размер ЦЕЛИ рендера, не окна
uniform vec2  u_center;    // центр вида (float-часть double-камеры)
uniform float u_scale;     // комплексных единиц на ПИКСЕЛЬ ЦЕЛИ
uniform int   u_maxIter;
uniform float u_eps;
uniform float u_p[8];      // именованные параметры из Document

// 
// f(z) = z^3 - 1,  f'(z) = 3 z^2

vec2 complexCos(vec2 z) {
    float x = z.x;
    float y = z.y;

    return vec2(
        cos(x) * cosh(y),
        -sin(x) * sinh(y)
    );
}


vec4 f_df(vec2 z) {
    vec2 f = complexCos(z);
    vec2 df = complexCos(z + vec2(3.14159265359 / 2.0, 0));
    return vec4(f, df);
}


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

    vec3 col = vec3(cos(z.x + z.x*z.x + z.y * z.y), sin(z.x + z.x*z.x + z.y * z.y), 2*tanh(z.x*z.x + z.y * z.y))
        * (it / (float)u_maxIter);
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
