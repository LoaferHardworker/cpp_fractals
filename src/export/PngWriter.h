#pragma once
#include <cstdint>

bool savePngRGBA(const char* path, int w, int h, const uint8_t* rgbaBottomUp);
bool savePngSupersampled(const char* path, int w, int h, int ss, const uint8_t* rgbaBottomUpSS);