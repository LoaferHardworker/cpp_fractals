// Требует: complex.glsl, dual.glsl, f_df(), uniforms u_p/u_maxIter/u_eps/u_unitsPerPixel
#ifndef FAR_DEGREE
#  define FAR_DEGREE 0
#endif
#ifndef FAR_RADIUS
#  define FAR_RADIUS 1e6
#endif

#if (FAR_DEGREE > 0)
int farForward(inout vec2 z, float relax) {
    const float R = float(FAR_RADIUS);
    float r = cnorm(z);
    if (r < R) return 0;
    float c = 1.0 - relax / float(FAR_DEGREE);
    if (c <= 0.0 || c >= 1.0) return 0;
    float k = ceil(log(r / R) / (-log(c)));
    z *= pow(c, k);
    return int(k);
}
#else
int farForward(inout vec2 z, float relax) { return 0; }
#endif

struct NewtonResult { vec2 z; int work; bool converged; bool singular; };

NewtonResult newtonIterate(vec2 z0) {
    NewtonResult r;
    r.z = z0; r.work = 0; r.converged = false; r.singular = false;

    float relax = u_p[0];
    if (!(relax > 1e-6)) relax = 1.0;

    while (r.work < u_maxIter) {
        int skip = farForward(r.z, relax);
        r.work += 1;
        if (skip > 0) continue;

        vec4 fd = f_df(r.z);
        if (cnorm(fd.zw) < 1e-30) { r.singular = true; break; }
        vec2 dz = cdiv(fd.xy, fd.zw);
        vec2 nz = r.z - relax * dz;

        if (isnan(nz.x) || isnan(nz.y) || isinf(nz.x) || isinf(nz.y)) { r.singular = true; break; }
        bool stuck = (nz == r.z);
        r.z = nz;
        float tol = max(u_eps * max(1.0, cnorm(r.z)), 0.05 * u_unitsPerPixel);
        if (stuck || cnorm(dz) <= tol) { r.converged = true; break; }
    }
    return r;
}