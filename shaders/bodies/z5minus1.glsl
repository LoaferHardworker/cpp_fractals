// f(z) = z^5 - 1,  f'(z) = 5 z^4

#define FAR_DEGREE 5
#define FAR_RADIUS 1e6

vec4 f_df(vec2 z) {
    vec2 z2 = csqr(z);
    vec2 z4 = csqr(z2);
    vec2 z5 = cmul(z4, z);
    return vec4(z5 - vec2(1.0, 0.0), 5.0 * z4);
}