vec2 cmul(vec2 a, vec2 b) { return vec2(a.x*b.x - a.y*b.y, a.x*b.y + a.y*b.x); }
vec2 csqr(vec2 a)         { return vec2(a.x*a.x - a.y*a.y, 2.0*a.x*a.y); }
float cnorm(vec2 a)       { return max(abs(a.x), abs(a.y)); }

vec2 cdiv(vec2 a, vec2 b) {
    float m = cnorm(b);
    if (m == 0.0) return vec2(0.0);
    vec2 bn = b / m;
    float d = dot(bn, bn);
    return vec2(dot(a, bn), a.y*bn.x - a.x*bn.y) / d / m;
}

vec2 cexp(vec2 z)  { float e = exp(z.x); return e * vec2(cos(z.y), sin(z.y)); }
vec2 clog(vec2 z)  { return vec2(log(max(length(z), 1e-30)), atan(z.y, z.x)); }
vec2 csin(vec2 z)  { return vec2(sin(z.x)*cosh(z.y),  cos(z.x)*sinh(z.y)); }
vec2 ccos(vec2 z)  { return vec2(cos(z.x)*cosh(z.y), -sin(z.x)*sinh(z.y)); }
vec2 csinh(vec2 z) { return vec2(sinh(z.x)*cos(z.y),  cosh(z.x)*sin(z.y)); }
vec2 ccosh(vec2 z) { return vec2(cosh(z.x)*cos(z.y),  sinh(z.x)*sin(z.y)); }
vec2 csqrt(vec2 z) {
    float r = length(z);
    if (r == 0.0) return vec2(0.0);
    float t = sqrt(0.5 * (r + abs(z.x)));
    if (z.x >= 0.0) return vec2(t, z.y / (2.0 * t));
    return vec2(abs(z.y) / (2.0 * t), z.y >= 0.0 ? t : -t);
}
vec2 cpowr(vec2 z, float n) {
    float r = pow(max(length(z), 1e-30), n);
    float th = atan(z.y, z.x) * n;
    return r * vec2(cos(th), sin(th));
}
vec2 cpow(vec2 a, vec2 b) { return cexp(cmul(b, clog(a))); }