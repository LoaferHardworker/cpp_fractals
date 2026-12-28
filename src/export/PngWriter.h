// PngWriter.h
#pragma once
#include <cstdint>
bool savePngRGBA(const char* path, int w, int h, const uint8_t* rgbaBottomUp);