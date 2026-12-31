uniform vec2  u_roots[16];    // мёртвые слоты = 1e30, никогда не матчатся
uniform float u_rootTol;

int nearestRoot(vec2 z) {
    int best = -1;
    float bd = u_rootTol;
    for (int i = 0; i < 16; ++i) {
        float d = cnorm(z - u_roots[i]);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

vec3 hsv2rgb(vec3 c) {
    vec4 K = vec4(1.0, 2.0/3.0, 1.0/3.0, 3.0);
    vec3 p = abs(fract(c.xxx + K.xyz) * 6.0 - K.www);
    return c.z * mix(K.xxx, clamp(p - K.xxx, 0.0, 1.0), c.y);
}

// золотой угол + чередование яркости: первые 8 слотов разнесены сильнее всего
vec3 rootPalette(int i) {
    float h = fract(float(i) * 0.6180339887498949);
    float v = (i % 2 == 0) ? 0.72 : 0.98;
    return hsv2rgb(vec3(h, 0.65, v));
}