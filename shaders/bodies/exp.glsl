// f(z) = exp(z) - 1,  f'(z) = exp(z)
vec4 f_df(vec2 z) {
    float scale = 4.7;
    float ex = exp(z.x * scale);
    float cy = cos(z.y * scale), sy = sin(z.y * scale);
    return vec4(ex*cy - 1.0, ex*sy, ex*cy * scale, ex*sy * scale);
}