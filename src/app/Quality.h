#pragma once
#include <algorithm>
#include <cmath>

// Interacting — пользователь трогает вид/слайдеры (мельчаем сильно).
// Animating   — играет анимация (мельчаем умеренно, целимся в ~35 fps).
// Idle        — полный кадр; тайлы делают его безопасным по TDR.
enum class Activity { Idle, Interacting, Animating };

struct Quality {
    static constexpr float kDefaultInteractive   = 0.45f;
    static constexpr float kDefaultAnim          = 0.70f;
    static constexpr int   kMaxInteractivePixels = 1'500'000;

    float  baseScale        = 1.0f;
    float  interactiveScale = kDefaultInteractive;
    float  animScale        = kDefaultAnim;
    double settleDelay      = 0.12;
    double lastChange       = -1e9;

    float autoMin = 0.15f, autoMax = 0.60f;
    int   adjustCooldown = 0;

    float animMin = 0.25f, animMax = 1.0f;
    int   animCooldown = 0;
    float animTargetMs = 28.0f;

    void touch(double now) { lastChange = now; }
    bool isInteracting(double now) const { return (now - lastChange) < settleDelay; }

    float interactiveCap(int fbW, int fbH) const {
        double px = std::max(1.0, double(fbW) * fbH);
        return float(std::sqrt(double(kMaxInteractivePixels) / px));
    }

    float effectiveScale(double now, int fbW, int fbH, Activity act) const {
        float cap = interactiveCap(fbW, fbH);
        if (act == Activity::Interacting) return std::min({ baseScale, interactiveScale, cap });
        if (act == Activity::Animating)   return std::min({ baseScale, animScale,        cap });
        return baseScale;
    }

    void adaptToGpuTime(float gpuMs) {
        if (gpuMs < 0.0f) return;
        if (adjustCooldown > 0) { --adjustCooldown; return; }
        float old = interactiveScale;
        if (gpuMs > 22.0f)     interactiveScale *= 0.85f;
        else if (gpuMs < 8.0f) interactiveScale *= 1.10f;
        interactiveScale = std::clamp(interactiveScale, autoMin, autoMax);
        if (interactiveScale != old) adjustCooldown = 3;
    }

    void adaptAnim(float gpuMs) {
        if (gpuMs < 0.0f) return;
        if (animCooldown > 0) { --animCooldown; return; }
        float old = animScale;
        if (gpuMs > animTargetMs)             animScale *= 0.90f;
        else if (gpuMs < animTargetMs * 0.5f) animScale *= 1.06f;
        animScale = std::clamp(animScale, animMin, animMax);
        if (animScale != old) animCooldown = 4;
    }

    void resetAuto() {
        interactiveScale = kDefaultInteractive;
        animScale = kDefaultAnim;
        adjustCooldown = animCooldown = 0;
    }
};