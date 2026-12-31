#pragma once
#include <glad/gl.h>
#include "render/Shader.h"

struct RootProbeInput {
    float center[2] = {0.f, 0.f};   // центр области поиска, мировые координаты
    float span      = 8.0f;         // сторона квадратной области поиска
    int   maxIter   = 512;
    float eps       = 1e-7f;
    float p[16]     = {};
};

class RootTracker {
public:
    static constexpr int   kMaxRoots = 16;
    static constexpr int   kGridSide = 48;
    static constexpr float kDead     = 1e30f;

    bool init();
    void shutdown();
    bool ok() const { return ok_; }
    void reset();

    // refine — каждый вызов; discover — по флагу. true = набор/положения изменились
    bool update(const Shader& probe, const RootProbeInput& in, bool discover);

    int aliveCount() const { int n = 0; for (bool a : alive_) n += a ? 1 : 0; return n; }
    const float* xy() const { return &roots_[0][0]; }   // 16 пар, мёртвые = kDead

private:
    bool makeTarget(GLuint& fbo, GLuint& tex, int w, int h);
    void runPass(const Shader& probe, const RootProbeInput& in, int mode,
                 GLuint fbo, int w, int h, float* out);
    int  allocSlot(float cx, float cy);

    GLuint gridFbo_ = 0, gridTex_ = 0, seedFbo_ = 0, seedTex_ = 0, vao_ = 0;
    float  roots_[kMaxRoots][2] = {};
    bool   alive_[kMaxRoots] = {};
    bool   ok_ = false;
};