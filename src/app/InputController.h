#pragma once
#include "core/View.h"
struct GLFWwindow;
struct Document;

class InputController {
public:
    void attach(GLFWwindow* w);
    bool update(Document& doc, int fbW, int fbH, double dt);
    ScreenPt mouseWorld() const { return mouseWorld_; }
    bool dragging() const { return dragging_; }
    void addScroll(double d) { pendingScroll_ += d; }

private:
    static InputController* s_self;
    static void cursorCb(GLFWwindow*, double, double);
    static void buttonCb(GLFWwindow*, int, int, int);
    static void scrollCb(GLFWwindow*, double, double);

    GLFWwindow* win_ = nullptr;

    // мышь
    double rawX_ = 0, rawY_ = 0;
    double lastRawX_ = 0, lastRawY_ = 0;
    bool dragging_ = false;
    ScreenPt mouseWorld_{0, 0};

    // плавный зум
    double targetUpp_    = 0.0;      // 0 = нет активной анимации
    ScreenPt anchorWorld_{0, 0};     // мировая точка под курсором в момент старта
    ScreenPt anchorScreen_{0, 0};    // её экранные координаты (фиксированы)
    bool hasAnchor_ = false;

    // буфер скролла (накапливается между кадрами)
    double pendingScroll_ = 0.0;

    static constexpr double kZoomSpeed   = 18.0;   // 1/τ, сек⁻¹
    static constexpr double kSnapEps     = 1e-3;   // относительный порог «доехали»
    static constexpr double kMinFactor   = 1.0 / 1.2;
};