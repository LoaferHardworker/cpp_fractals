// vec2 = (re, im)
vec2 cmul(vec2 a, vec2 b) {
    return vec2(a.x*b.x - a.y*b.y, a.x*b.y + a.y*b.x);
}
vec2 csqr(vec2 a) {
    return vec2(a.x*a.x - a.y*a.y, 2.0*a.x*a.y);
}
float cnorm(vec2 a) { return max(abs(a.x), abs(a.y)); }

vec2 cdiv(vec2 a, vec2 b) {
    float m = cnorm(b);
    if (m == 0.0) return vec2(0.0);
    vec2 bn = b / m;                 // |bn| в [1, sqrt2]
    float d = dot(bn, bn);           // в [1,2]: ни under-, ни overflow
    return vec2(dot(a, bn), a.y*bn.x - a.x*bn.y) / d / m;
}