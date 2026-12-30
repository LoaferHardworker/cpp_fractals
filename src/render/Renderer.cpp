// Renderer.cpp
#include "render/Renderer.h"
#include <cstdio>
#include <algorithm> 

void Renderer::draw(const Shader& sh, const FractalUniforms& u, int tileSide) {
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    glBindVertexArray(vao_);
    sh.use();
    sh.set2f("u_res", u.res[0], u.res[1]);       // ПОЛНЫЙ размер цели, не тайла
    sh.set2f("u_center", u.center[0], u.center[1]);
    sh.set1f("u_scale", u.scale);
    sh.set1f("u_unitsPerPixel", u.unitsPerPixel);
    sh.set1i("u_maxIter", u.maxIter);
    sh.set1f("u_eps", u.eps);
    for (int i = 0; i < 8; ++i) {
        char name[16];
        std::snprintf(name, sizeof(name), "u_p[%d]", i);
        sh.set1f(name, u.p[i]);
    }

    const long long total = (long long)tw_ * th_;
    const bool tiled = tileSide > 0 && total > (long long)tileSide * tileSide;

    if (!tiled) {
        glViewport(0, 0, tw_, th_);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    } else {
        for (int y = 0; y < th_; y += tileSide) {
            for (int x = 0; x < tw_; x += tileSide) {
                glViewport(x, y,
                           std::min(tileSide, tw_ - x),
                           std::min(tileSide, th_ - y));
                glDrawArrays(GL_TRIANGLES, 0, 3);
                glFinish();          // каждый тайл завершается заведомо быстрее 2 с
            }
        }
        glViewport(0, 0, tw_, th_);  // вернуть для последующих проходов (ImGui на этапе 3)
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

bool Renderer::init() {
    glGenVertexArrays(1, &vao_);            // в core-профиле VAO обязателен, даже пустой
    glGenFramebuffers(1, &fbo_);
    glGenTextures(1, &tex_);
    glBindTexture(GL_TEXTURE_2D, tex_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
    return true;
}

void Renderer::shutdown() {
    if (tex_) glDeleteTextures(1, &tex_);
    if (fbo_) glDeleteFramebuffers(1, &fbo_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    tex_ = fbo_ = vao_ = 0;
}

void Renderer::ensureTarget(int w, int h) {
    if (w == tw_ && h == th_) return;
    tw_ = w; th_ = h;
    glBindTexture(GL_TEXTURE_2D, tex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex_, 0);
    GLenum st = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (st != GL_FRAMEBUFFER_COMPLETE)
        std::fprintf(stderr, "FBO incomplete: 0x%X\n", st);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::draw(const Shader& sh, const FractalUniforms& u) {
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    glViewport(0, 0, tw_, th_);
    glBindVertexArray(vao_);
    sh.use();
    sh.set2f("u_res", u.res[0], u.res[1]);
    sh.set2f("u_center", u.center[0], u.center[1]);
    sh.set1f("u_scale", u.scale);
    sh.set1i("u_maxIter", u.maxIter);
    sh.set1f("u_eps", u.eps);
    for (int i = 0; i < 8; ++i) {
        char name[16];
        std::snprintf(name, sizeof(name), "u_p[%d]", i);
        sh.set1f(name, u.p[i]);             // поэлементно: массив может быть урезан драйвером
    }
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::present(int fbW, int fbH) {
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo_);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    GLenum filter = (tw_ == fbW && th_ == fbH) ? GL_NEAREST : GL_LINEAR;
    glBlitFramebuffer(0, 0, tw_, th_, 0, 0, fbW, fbH, GL_COLOR_BUFFER_BIT, filter);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

bool Renderer::readPixels(std::vector<uint8_t>& out) {
    out.resize(size_t(tw_) * th_ * 4);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo_);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, tw_, th_, GL_RGBA, GL_UNSIGNED_BYTE, out.data());
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    return true;
}