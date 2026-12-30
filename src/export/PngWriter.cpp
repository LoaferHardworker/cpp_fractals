#include "export/PngWriter.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>
#include <cstdio>
#include <cstring>
#include <vector>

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

    int sw = w * ss;
    std::vector<uint8_t> out(size_t(w) * h * 4);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            for (int c = 0; c < 4; ++c) {
                unsigned acc = 0;
                for (int j = 0; j < ss; ++j)
                    for (int i = 0; i < ss; ++i) {
                        int sy = (h - 1 - y) * ss + j;
                        int sx = x * ss + i;
                        acc += src[(size_t(sy) * sw + sx) * 4 + c];
                    }
                out[(size_t(y) * w + x) * 4 + c] = uint8_t(acc / (ss * ss));
            }
        }
    }
    int ok = stbi_write_png(path, w, h, 4, out.data(), w * 4);
    std::printf(ok ? "сохранено: %s (%dx%d ss=%d)\n" : "ошибка записи %s\n", path, w, h, ss);
    return ok != 0;
}