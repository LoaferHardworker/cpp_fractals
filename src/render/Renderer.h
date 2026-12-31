#pragma once
#include "render/Shader.h"
#include <cstdint>
#include <type_traits>
#include <vector>
#include <glad/gl.h>

struct FractalUniforms {
    float res[2];
    float center[2];
    float scale;
    float unitsPerPixel;
    int   maxIter;
    float eps;
    float p[16];
    int   colorMode;
    float roots[32];      // 16 пар; мёртвые слоты = 1e30
    float rootTol;
};

// main.cpp сравнивает uniforms через memcmp. Это законно, только пока нет паддинга.
// Добавишь поле — static_assert упадёт и заставит пересмотреть сравнение.
static_assert(sizeof(FractalUniforms) == 4 * (2 + 2 + 1 + 1 + 1 + 1 + 16 + 1 + 32 + 1),
              "FractalUniforms: изменилась раскладка, memcmp больше не годится");
static_assert(std::is_trivially_copyable<FractalUniforms>::value, "нужен trivially copyable");

class Renderer {
public:
    bool init();
    void shutdown();
    void ensureTarget(int w, int h);
    void draw(const Shader& sh, const FractalUniforms& u, int tileSide = 0, bool syncTiles = false);
    bool readPixels(std::vector<uint8_t>& rgbaBottomUp);
    GLuint texture() const { return tex_; }
    int targetW() const { return tw_; }
    int targetH() const { return th_; }
    int maxTextureSize() const;
private:
    GLuint vao_ = 0, fbo_ = 0, tex_ = 0;
    int tw_ = 0, th_ = 0;
};