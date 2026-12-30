#pragma once
#include <algorithm>

struct Quality {
    float baseScale        = 1.0f;
    float interactiveScale = 0.8f;
    double settleDelay     = 0.12;
    double lastChange      = -1e9;

    // авто-качество
    float autoMin = 0.15f;
    float autoMax = 0.60f;
    int adjustCooldown = 0;               // кадров до следующего изменения

    void touch(double now) { lastChange = now; }

    bool isInteracting(double now) const {
        return (now - lastChange) < settleDelay;
    }

    float effectiveScale(double now) const {
        if (!isInteracting(now)) return baseScale;
        return std::min(baseScale, interactiveScale);
    }

    // Вызывать каждый кадр, когда isInteracting == true.
    // gpuMs < 0 = данные не готовы, игнорируем.
    void adaptToGpuTime(float gpuMs) {
        if (gpuMs < 0.0f) return;
        if (adjustCooldown > 0) { --adjustCooldown; return; }

        float old = interactiveScale;
        if (gpuMs > 22.0f)
            interactiveScale *= 0.85f;
        else if (gpuMs < 8.0f)
            interactiveScale *= 1.10f;
        // else: в коридоре, не трогаем

        interactiveScale = std::clamp(interactiveScale, autoMin, autoMax);

        if (interactiveScale != old)
            adjustCooldown = 3;           // стабилизация
    }

    // Сброс при смене формулы / ручном выборе качества
    void resetAuto() {
        interactiveScale = 0.4f;
        adjustCooldown = 0;
    }
};