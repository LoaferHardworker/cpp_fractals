// Renderer.cpp
#include "render/Renderer.h"
#include <cstdio>
#include <algorithm>

bool Renderer::init() {
    glGenVertexArrays(1, &vao_);
    glGenFramebuffers(1, &fbo_);
    glGenTextures(1, &tex_);
    glBindTexture(GL_TEXTURE_2D, tex_);
    // LINEAR обязателен: единственный путь на экран — ImGui::Image, который при
    // interactiveScale < 1 растягивает текстуру. С NEAREST превью было пиксельным.
    // При 1:1 и целых центрах текселей результат совпадает с NEAREST.
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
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

void Renderer::draw(const Shader& sh, const FractalUniforms& u, int tileSide, bool syncTiles) {
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    glBindVertexArray(vao_);
    sh.use();
    sh.set2f("u_res", u.res[0], u.res[1]);       // ПОЛНЫЙ размер цели, не тайла
    sh.set2f("u_center", u.center[0], u.center[1]);
    sh.set1f("u_scale", u.scale);
    sh.set1f("u_unitsPerPixel", u.unitsPerPixel);
    sh.set1i("u_maxIter", u.maxIter);
    sh.set1f("u_eps", u.eps);
    sh.set1i("u_colorMode", u.colorMode);
    sh.set2fv("u_roots", 16, u.roots);
    sh.set1f("u_rootTol", u.rootTol);
    for (int i = 0; i < 16; ++i) {
        char name[16];
        std::snprintf(name, sizeof(name), "u_p[%d]", i);
        sh.set1f(name, u.p[i]);
    }

    const long long total = (long long)tw_ * th_;
    const bool tiled = tileSide > 0 && total > (long long)tileSide * tileSide;

    if (!tiled) {
        glViewport(0, 0, tw_, th_);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        if (syncTiles) glFinish();
    } else {
        int n = 0;
        for (int y = 0; y < th_; y += tileSide) {
            for (int x = 0; x < tw_; x += tileSide) {
                glViewport(x, y, std::min(tileSide, tw_ - x), std::min(tileSide, th_ - y));
                glDrawArrays(GL_TRIANGLES, 0, 3);
                // glFlush не гарантирует завершения: вотчдог считает время DMA-пакета.
                // Для «финальных» проходов ждём по-настоящему, но не после каждого тайла.
                if (syncTiles) { if ((++n % 4) == 0) glFinish(); }
                else glFlush();
            }
        }
        if (syncTiles) glFinish();
        glViewport(0, 0, tw_, th_);
    }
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

int Renderer::maxTextureSize() const {
    GLint m = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &m);
    return std::max(m, 1);
}