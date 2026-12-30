#pragma once
#include <algorithm>
#include <cmath>

struct Quality {
    // ЕДИНСТВЕННЫЙ дефолт интерактивного масштаба (было три разных: 0.8 / 0.6 / 0.4)
    static constexpr float kDefaultInteractive = 0.45f;
    static constexpr int   kMaxInteractivePixels = 1'500'000;

    float  baseScale        = 1.0f;
    float  interactiveScale = kDefaultInteractive;
    double settleDelay      = 0.12;
    double lastChange       = -1e9;

    float autoMin = 0.15f;
    float autoMax = 0.60f;
    int   adjustCooldown = 0;

    void touch(double now) { lastChange = now; }
    bool isInteracting(double now) const { return (now - lastChange) < settleDelay; }

    float interactiveCap(int fbW, int fbH) const {
        double px = std::max(1.0, double(fbW) * fbH);
        return float(std::sqrt(double(kMaxInteractivePixels) / px));
    }

    // Полный кадр в покое НЕ режем: тайлы делают его безопасным, а медленным — осознанно.
    float effectiveScale(double now, int fbW, int fbH) const {
        if (!isInteracting(now)) return baseScale;
        return std::min({ baseScale, interactiveScale, interactiveCap(fbW, fbH) });
    }

    void adaptToGpuTime(float gpuMs) {
        if (gpuMs < 0.0f) return;
        if (adjustCooldown > 0) { --adjustCooldown; return; }
        float old = interactiveScale;
        if (gpuMs > 22.0f)      interactiveScale *= 0.85f;
        else if (gpuMs < 8.0f)  interactiveScale *= 1.10f;
        interactiveScale = std::clamp(interactiveScale, autoMin, autoMax);
        if (interactiveScale != old) adjustCooldown = 3;
    }

    void resetAuto() {
        interactiveScale = kDefaultInteractive;
        adjustCooldown = 0;
    }
};