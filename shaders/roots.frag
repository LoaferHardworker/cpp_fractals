#version 330 core
#include "common/complex.glsl"
#include "common/dual.glsl"

out vec4 outRoot;                       // xy = корень, z = converged, w = work

uniform vec2  u_res;
uniform vec2  u_center;
uniform float u_scale;
uniform float u_unitsPerPixel;          // probe всегда 0 => допуск только по eps
uniform int   u_maxIter;
uniform float u_eps;
uniform float u_p[16];
uniform int   u_mode;                   // 0 = сетка поиска, 1 = уточнение сидов
uniform vec2  u_seed[16];
uniform int   u_seedCount;

{{FUNCTION_BODY}}
#include "common/newton_iter.glsl"

void main() {
    ivec2 px = ivec2(gl_FragCoord.xy);
    int idx = px.x + px.y * int(u_res.x);

    vec2 z0;
    if (u_mode == 1) {
        if (idx >= u_seedCount) { outRoot = vec4(0.0); return; }
        z0 = u_seed[idx];
    } else {
        z0 = u_center + (gl_FragCoord.xy - 0.5 * u_res) * u_scale;
    }

    NewtonResult r = newtonIterate(z0);
    bool ok = r.converged && !r.singular;
    outRoot = vec4(r.z, ok ? 1.0 : 0.0, float(r.work));
}