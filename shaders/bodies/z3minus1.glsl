// f(z) = z^3 - 1,  f'(z) = 3 z^2

#define FAR_DEGREE 3
#define FAR_RADIUS 1e6

vec4 f_df(vec2 z) {
    vec2 z2 = csqr(z);
    vec2 z3 = cmul(z2, z);
    return vec4(z3 - vec2(1.0, 0.0), 3.0 * z2);
}