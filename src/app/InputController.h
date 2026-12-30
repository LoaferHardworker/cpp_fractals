#pragma once
#include "core/View.h"

struct Document;

class InputController {
public:
    bool update(Document& doc, const CanvasRect& cv, const InputFrame& in, double dt);
    ScreenPt mouseWorld() const { return mouseWorld_; }
    bool dragging() const { return dragging_; }
    void resetZoom() {
        targetUpp_ = 0; hasAnchor_ = false; pendingScroll_ = 0; hasOverride_ = false;
    }
    void addScrollAt(double d, ScreenPt anchor) {
        pendingScroll_ += d; anchorOverride_ = anchor; hasOverride_ = true;
    }

private:
    double lastX_ = 0, lastY_ = 0;
    bool   dragging_ = false, wasDown_ = false;
    double lastW_ = 0, lastH_ = 0;
    ScreenPt mouseWorld_{0, 0};

    double   targetUpp_ = 0, pendingScroll_ = 0;
    ScreenPt anchorWorld_{0, 0}, anchorScreen_{0, 0}, anchorOverride_{0, 0};
    bool     hasAnchor_ = false, hasOverride_ = false;

    static constexpr double kZoomSpeed = 18.0;
    static constexpr double kSnapEps   = 1e-3;
    static constexpr double kMinFactor = 1.0 / 1.2;
};