// f(z) = cos(z),  f'(z) = -sin(z)
vec4 f_df(vec2 z) {
    float cx = cos(z.x),  sx = sin(z.x);
    float ch = cosh(z.y), sh = sinh(z.y);
    return vec4(cx*ch, -sx*sh, -sx*ch, -cx*sh);
}