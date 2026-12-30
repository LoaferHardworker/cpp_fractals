vec2 initZ(vec2 p){ return vec2(0.0); }
vec2 seedC(vec2 p){ return p; }
vec2 stepFn(vec2 z, vec2 c){ return csqr(z) + c; }