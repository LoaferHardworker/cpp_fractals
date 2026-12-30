// @param c -0.8 0.156 -2 2 complex
vec2 initZ(vec2 p){ return p; }
vec2 seedC(vec2 p){ return vec2(u_p[0], u_p[1]); }
vec2 stepFn(vec2 z, vec2 c){ return csqr(z) + c; }