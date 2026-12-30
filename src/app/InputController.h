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
    void resetZoom() { targetUpp_ = 0.0; hasAnchor_ = false; pendingScroll_ = 0.0; hasOverride_ = false; }

    void addScroll(double d) { pendingScroll_ += d; hasOverride_ = false; }
    // якорь задаётся явно — для клавиатурного зума в центр окна
    void addScrollAt(double d, ScreenPt anchor) {
        pendingScroll_ += d; anchorOverride_ = anchor; hasOverride_ = true;
    }

private:
    static InputController* s_self;
    static void cursorCb(GLFWwindow*, double, double);
    static void buttonCb(GLFWwindow*, int, int, int);
    static void scrollCb(GLFWwindow*, double, double);

    GLFWwindow* win_ = nullptr;
    double rawX_ = 0, rawY_ = 0;
    double lastRawX_ = 0, lastRawY_ = 0;
    bool   dragging_ = false;
    ScreenPt mouseWorld_{0, 0};

    double   targetUpp_ = 0.0;
    ScreenPt anchorWorld_{0, 0};
    ScreenPt anchorScreen_{0, 0};
    bool     hasAnchor_ = false;

    double   pendingScroll_ = 0.0;
    ScreenPt anchorOverride_{0, 0};
    bool     hasOverride_ = false;

    static constexpr double kZoomSpeed = 18.0;
    static constexpr double kSnapEps   = 1e-3;
    static constexpr double kMinFactor = 1.0 / 1.2;
};