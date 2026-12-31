#include "export/PngWriter.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

static const std::array<float, 256>& srgbToLinearLut() {
    static const std::array<float, 256> lut = [] {
        std::array<float, 256> t{};
        for (int i = 0; i < 256; ++i) {
            float x = i / 255.f;
            t[i] = (x <= 0.04045f) ? x / 12.92f
                                   : std::pow((x + 0.055f) / 1.055f, 2.4f);
        }
        return t;
    }();
    return lut;
}

static uint8_t linearToSrgb(float v) {
    v = std::clamp(v, 0.f, 1.f);
    float x = (v <= 0.0031308f) ? v * 12.92f : 1.055f * std::pow(v, 1.f / 2.4f) - 0.055f;
    return uint8_t(std::clamp(int(std::lround(x * 255.f)), 0, 255));
}

bool savePngRGBA(const char* path, int w, int h, const uint8_t* px) {
    std::vector<uint8_t> flipped(size_t(w) * h * 4);
    for (int y = 0; y < h; ++y)
        std::memcpy(flipped.data() + size_t(y) * w * 4,
                    px + size_t(h - 1 - y) * w * 4, size_t(w) * 4);
    int ok = stbi_write_png(path, w, h, 4, flipped.data(), w * 4);
    std::printf(ok ? "сохранено: %s (%dx%d)\n" : "ошибка записи %s\n", path, w, h);
    return ok != 0;
}

bool savePngSupersampled(const char* path, int w, int h, int ss, const uint8_t* src) {
    if (ss <= 1) return savePngRGBA(path, w, h, src);

    const auto& lut = srgbToLinearLut();
    const size_t sw = size_t(w) * ss;
    const float inv = 1.f / float(ss * ss);
    std::vector<uint8_t> out(size_t(w) * h * 4);

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float acc[3] = {0.f, 0.f, 0.f};
            unsigned alpha = 0;
            for (int j = 0; j < ss; ++j) {
                const size_t sy = size_t(h - 1 - y) * ss + j;
                for (int i = 0; i < ss; ++i) {
                    const uint8_t* p = src + (sy * sw + size_t(x) * ss + i) * 4;
                    acc[0] += lut[p[0]];
                    acc[1] += lut[p[1]];
                    acc[2] += lut[p[2]];
                    alpha  += p[3];               // альфа линейна, гамма не нужна
                }
            }
            uint8_t* d = out.data() + (size_t(y) * w + x) * 4;
            d[0] = linearToSrgb(acc[0] * inv);
            d[1] = linearToSrgb(acc[1] * inv);
            d[2] = linearToSrgb(acc[2] * inv);
            d[3] = uint8_t(alpha / unsigned(ss * ss));
        }
    }
    int ok = stbi_write_png(path, w, h, 4, out.data(), w * 4);
    std::printf(ok ? "сохранено: %s (%dx%d ss=%d)\n" : "ошибка записи %s\n", path, w, h, ss);
    return ok != 0;
}