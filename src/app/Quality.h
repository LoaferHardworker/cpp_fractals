#pragma once
#include <algorithm>

struct Quality {
    float baseScale        = 1.0f;   // выбор пользователя: 1/2/3
    float interactiveScale = 0.6f;   // во время движения
    double settleDelay     = 0.12;   // секунд тишины до доводки
    double lastChange      = -1e9;

    void touch(double now) { lastChange = now; }
    float effectiveScale(double now) const {
        float idle = baseScale;
        float fast = std::min(baseScale, interactiveScale);
        return (now - lastChange < settleDelay) ? fast : idle;
    }
};