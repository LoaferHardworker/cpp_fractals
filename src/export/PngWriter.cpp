// PngWriter.cpp
#include "export/PngWriter.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>
#include <cstring>
#include <vector>
#include <cstdio>

bool savePngRGBA(const char* path, int w, int h, const uint8_t* px) {
    std::vector<uint8_t> flipped(size_t(w) * h * 4);
    for (int y = 0; y < h; ++y)
        std::memcpy(flipped.data() + size_t(y) * w * 4,
                    px + size_t(h - 1 - y) * w * 4, size_t(w) * 4);
    int ok = stbi_write_png(path, w, h, 4, flipped.data(), w * 4);
    std::printf(ok ? "сохранено: %s (%dx%d)\n" : "ошибка записи %s\n", path, w, h);
    return ok != 0;
}