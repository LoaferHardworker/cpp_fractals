vec4 ad_const(vec2 v)           { return vec4(v, 0.0, 0.0); }
vec4 ad_var(vec2 z)             { return vec4(z, 1.0, 0.0); }
vec4 ad_neg(vec4 a)             { return -a; }
vec4 ad_add(vec4 a, vec4 b)     { return vec4(a.xy + b.xy, a.zw + b.zw); }
vec4 ad_sub(vec4 a, vec4 b)     { return vec4(a.xy - b.xy, a.zw - b.zw); }
vec4 ad_mul(vec4 a, vec4 b)     { return vec4(cmul(a.xy, b.xy), cmul(a.zw, b.xy) + cmul(a.xy, b.zw)); }
vec4 ad_div(vec4 a, vec4 b)     { vec2 q = cdiv(a.xy, b.xy); return vec4(q, cdiv(a.zw - cmul(q, b.zw), b.xy)); }
vec4 ad_exp(vec4 a)             { vec2 v = cexp(a.xy); return vec4(v, cmul(v, a.zw)); }
vec4 ad_log(vec4 a)             { return vec4(clog(a.xy), cdiv(a.zw, a.xy)); }
vec4 ad_sin(vec4 a)             { return vec4(csin(a.xy), cmul(ccos(a.xy), a.zw)); }
vec4 ad_cos(vec4 a)             { return vec4(ccos(a.xy), -cmul(csin(a.xy), a.zw)); }
vec4 ad_tan(vec4 a)             { vec2 c = ccos(a.xy); return vec4(cdiv(csin(a.xy), c), cdiv(a.zw, cmul(c, c))); }
vec4 ad_sinh(vec4 a)            { return vec4(csinh(a.xy), cmul(ccosh(a.xy), a.zw)); }
vec4 ad_cosh(vec4 a)            { return vec4(ccosh(a.xy), cmul(csinh(a.xy), a.zw)); }
vec4 ad_sqrt(vec4 a)            { vec2 v = csqrt(a.xy); return vec4(v, cdiv(a.zw, 2.0 * v)); }
vec4 ad_powr(vec4 a, float n) {
    vec2 v = cpowr(a.xy, n);
    return vec4(v, cmul(vec2(n, 0.0), cmul(cpowr(a.xy, n - 1.0), a.zw)));
}
vec4 ad_pow(vec4 a, vec4 b) {
    vec2 v = cpow(a.xy, b.xy);
    return vec4(v, cmul(v, cmul(b.zw, clog(a.xy)) + cmul(b.xy, cdiv(a.zw, a.xy))));
}
vec4 ad_conj(vec4 a) { return vec4(vec2(a.x, -a.y), vec2(0.0)); }
vec4 ad_abs(vec4 a)  {
    float m = max(length(a.xy), 1e-30);
    return vec4(vec2(m, 0.0), cmul(vec2(a.x, -a.y) / (2.0 * m), a.zw));
}
vec4 ad_re(vec4 a)   { return vec4(vec2(a.x, 0.0), 0.5 * a.zw); }
vec4 ad_im(vec4 a)   { return vec4(vec2(a.y, 0.0), cmul(vec2(0.0, -0.5), a.zw)); }