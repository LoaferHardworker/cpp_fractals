#define FAR_DEGREE 3
#define FAR_RADIUS 1e3

vec4 f_df(vec2 z) {
    vec2 z2 = csqr(z);
    vec2 z3 = cmul(z2, z);
    vec2 z4 = cmul(z3, z);
    vec2 z5 = cmul(z4, z);
    return vec4(z5 - z4 + 2*z3 + z2 - z + 1.0, 5.0*z4 - 4.0*z3 + 6.0*z2 + 2.0*z - 1.0);
}