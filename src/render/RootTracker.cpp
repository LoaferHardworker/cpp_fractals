#include "render/RootTracker.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

bool RootTracker::makeTarget(GLuint& fbo, GLuint& tex, int w, int h) {
    glGenFramebuffers(1, &fbo);
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    GLenum st = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    if (st != GL_FRAMEBUFFER_COMPLETE) {
        std::fprintf(stderr, "RootTracker: float FBO incomplete 0x%X\n", st);
        return false;
    }
    return true;
}

bool RootTracker::init() {
    reset();
    glGenVertexArrays(1, &vao_);
    ok_ = makeTarget(seedFbo_, seedTex_, kMaxRoots, 1)
       && makeTarget(gridFbo_, gridTex_, kGridSide, kGridSide);
    return ok_;
}

void RootTracker::shutdown() {
    if (gridTex_) glDeleteTextures(1, &gridTex_);
    if (seedTex_) glDeleteTextures(1, &seedTex_);
    if (gridFbo_) glDeleteFramebuffers(1, &gridFbo_);
    if (seedFbo_) glDeleteFramebuffers(1, &seedFbo_);
    if (vao_)     glDeleteVertexArrays(1, &vao_);
    gridTex_ = seedTex_ = gridFbo_ = seedFbo_ = vao_ = 0;
    ok_ = false;
}

void RootTracker::reset() {
    for (int i = 0; i < kMaxRoots; ++i) {
        alive_[i] = false;
        roots_[i][0] = roots_[i][1] = kDead;
    }
}

void RootTracker::runPass(const Shader& probe, const RootProbeInput& in, int mode,
                          GLuint fbo, int w, int h, float* out) {
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, w, h);
    glBindVertexArray(vao_);
    probe.use();
    probe.set2f("u_res", float(w), float(h));
    probe.set2f("u_center", in.center[0], in.center[1]);
    probe.set1f("u_scale", in.span / float(w));
    probe.set1f("u_unitsPerPixel", 0.0f);      // точная сходимость вне зависимости от зума
    probe.set1i("u_maxIter", in.maxIter);
    probe.set1f("u_eps", in.eps);
    probe.set1i("u_mode", mode);
    for (int i = 0; i < 16; ++i) {
        char nm[16];
        std::snprintf(nm, sizeof nm, "u_p[%d]", i);
        probe.set1f(nm, in.p[i]);
    }
    float seeds[2 * kMaxRoots];
    for (int i = 0; i < kMaxRoots; ++i) {
        seeds[2*i]     = alive_[i] ? roots_[i][0] : 0.0f;   // мёртвые не гоняем в inf
        seeds[2*i + 1] = alive_[i] ? roots_[i][1] : 0.0f;
    }
    probe.set2fv("u_seed", kMaxRoots, seeds);
    probe.set1i("u_seedCount", kMaxRoots);

    glDrawArrays(GL_TRIANGLES, 0, 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_FLOAT, out);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

int RootTracker::allocSlot(float cx, float cy) {
    for (int i = 0; i < kMaxRoots; ++i) if (!alive_[i]) return i;
    // все заняты — вытесняем самый дальний от центра вида (его цвет меньше всего виден)
    int worst = 0; float bd = -1.f;
    for (int i = 0; i < kMaxRoots; ++i) {
        float dx = roots_[i][0] - cx, dy = roots_[i][1] - cy;
        float d = dx*dx + dy*dy;
        if (d > bd) { bd = d; worst = i; }
    }
    return worst;
}

bool RootTracker::update(const Shader& probe, const RootProbeInput& in, bool discover) {
    if (!ok_ || !probe.valid()) return false;
    bool changed = false;

    // --- refine: 16 пикселей, 2-3 итерации хватает при плавном движении ---
    if (aliveCount() > 0) {
        float buf[kMaxRoots * 4];
        runPass(probe, in, 1, seedFbo_, kMaxRoots, 1, buf);
        for (int i = 0; i < kMaxRoots; ++i) {
            if (!alive_[i]) continue;
            float x = buf[i*4], y = buf[i*4+1], good = buf[i*4+2];
            if (good > 0.5f && std::isfinite(x) && std::isfinite(y)) {
                if (roots_[i][0] != x || roots_[i][1] != y) changed = true;
                roots_[i][0] = x; roots_[i][1] = y;
            } else {
                alive_[i] = false;
                roots_[i][0] = roots_[i][1] = kDead;   // слот освобождён, индекс не сдвигается
                changed = true;
            }
        }
    }

    // --- discover: сетка по текущему виду ---
    if (discover) {
        std::vector<float> buf(size_t(kGridSide) * kGridSide * 4);
        runPass(probe, in, 0, gridFbo_, kGridSide, kGridSide, buf.data());
        for (int k = 0; k < kGridSide * kGridSide; ++k) {
            float x = buf[k*4], y = buf[k*4+1], good = buf[k*4+2];
            if (good <= 0.5f || !std::isfinite(x) || !std::isfinite(y)) continue;
            if (std::max(std::fabs(x), std::fabs(y)) > 1e6f) continue;

            const float merge = 1e-4f * std::max(1.0f, std::max(std::fabs(x), std::fabs(y)));
            bool known = false;
            for (int i = 0; i < kMaxRoots && !known; ++i) {
                if (!alive_[i]) continue;
                if (std::max(std::fabs(roots_[i][0] - x), std::fabs(roots_[i][1] - y)) < merge)
                    known = true;
            }
            if (known) continue;

            int slot = allocSlot(in.center[0], in.center[1]);
            roots_[slot][0] = x; roots_[slot][1] = y;
            alive_[slot] = true;
            changed = true;
        }
    }
    return changed;
}