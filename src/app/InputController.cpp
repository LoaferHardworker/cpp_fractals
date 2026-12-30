#include "app/InputController.h"
#include "core/Document.h"
#include <algorithm>
#include <cmath>

bool InputController::update(Document& doc, const CanvasRect& cv, const InputFrame& in, double dt) {
    const int W = int(cv.w), H = int(cv.h);
    double sx = in.mouseX - cv.x, sy = in.mouseY - cv.y;
    bool changed = false;

    if (cv.w != lastW_ || cv.h != lastH_) {
        hasAnchor_ = false; targetUpp_ = 0;
        lastW_ = cv.w; lastH_ = cv.h;
    }

    bool down = in.mouseDown && (in.hovered || dragging_);
    if (down && !wasDown_) { lastX_ = sx; lastY_ = sy; }
    dragging_ = down;
    wasDown_ = in.mouseDown;

    if (dragging_) {
        double dx = sx - lastX_, dy = sy - lastY_;
        if (dx != 0.0 || dy != 0.0) {
            panByPixels(doc.camera, dx, dy);
            changed = true;
            hasAnchor_ = false; targetUpp_ = 0;
        }
    }

    if (in.hovered && in.wheel != 0.0) {
        pendingScroll_ += in.wheel;
        hasOverride_ = false;
    }

    if (pendingScroll_ != 0.0) {
        ScreenPt a = hasOverride_ ? anchorOverride_ : ScreenPt{sx, sy};
        anchorScreen_ = a;
        anchorWorld_  = screenToWorld(doc.camera, W, H, a.x, a.y);
        hasAnchor_ = true;
        double base = targetUpp_ > 0 ? targetUpp_ : doc.camera.unitsPerPixel;
        targetUpp_ = std::clamp(base * std::pow(kMinFactor, pendingScroll_),
                                minUnitsPerPixel(doc.camera), 4.0);
        pendingScroll_ = 0;
        hasOverride_ = false;
    }

    if (hasAnchor_ && targetUpp_ > 0.0) {
        targetUpp_ = std::clamp(targetUpp_, minUnitsPerPixel(doc.camera), 4.0);
        double cur = doc.camera.unitsPerPixel;
        double alpha = 1.0 - std::exp(-kZoomSpeed * dt);
        double newUpp = cur + (targetUpp_ - cur) * alpha;
        if (std::abs(newUpp / targetUpp_ - 1.0) < kSnapEps) newUpp = targetUpp_;
        newUpp = std::clamp(newUpp, minUnitsPerPixel(doc.camera), 4.0);
        if (newUpp != cur) {
            doc.camera.unitsPerPixel = newUpp;
            doc.camera.cx = anchorWorld_.x - (anchorScreen_.x - 0.5 * W) * newUpp;
            doc.camera.cy = anchorWorld_.y - (anchorScreen_.y - 0.5 * H) * newUpp;
            changed = true;
        }
        if (newUpp == targetUpp_) { targetUpp_ = 0; hasAnchor_ = false; }
    }

    lastX_ = sx; lastY_ = sy;
    mouseWorld_ = screenToWorld(doc.camera, W, H, sx, sy);
    return changed;
}