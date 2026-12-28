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