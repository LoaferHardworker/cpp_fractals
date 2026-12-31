// f(z) = exp(s*z) - 1,  f'(z) = s*exp(s*z)
// @param scale 4.7 0.5 10.0
// u_p[0] = relaxation (общее соглашение для всех NewtonFile), u_p[1] = scale
vec4 f_df(vec2 z) {
    float s = u_p[1];
    if (!(s > 1e-6)) s = 1.0;
    float ex = exp(z.x * s);
    float cy = cos(z.y * s), sy = sin(z.y * s);
    return vec4(ex*cy - 1.0, ex*sy, ex*cy*s, ex*sy*s);
}