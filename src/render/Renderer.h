#pragma once
#include "render/Shader.h"
#include <cstdint>
#include <glad/gl.h>
#include <vector>

struct FractalUniforms {
    float res[2];
    float center[2];
    float scale;
    float unitsPerPixel;
    int   maxIter;
    float eps;
    float p[16];
    int   colorMode;
};

class Renderer {
public:
    bool init();
    void shutdown();
    void ensureTarget(int w, int h);
    void draw(const Shader& sh, const FractalUniforms& u, int tileSide = 0, bool syncTiles = false);
    void present(int fbW, int fbH);
    bool readPixels(std::vector<uint8_t>& rgbaBottomUp);
    GLuint texture() const { return tex_; }
    int targetW() const { return tw_; }
    int targetH() const { return th_; }
    int maxTextureSize() const;

private:
    GLuint vao_ = 0, fbo_ = 0, tex_ = 0;
    int tw_ = 0, th_ = 0;
};