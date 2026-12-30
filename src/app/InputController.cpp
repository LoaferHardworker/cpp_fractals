#include "app/InputController.h"
#include <GLFW/glfw3.h>
#include <cmath>
#include <algorithm>

InputController* InputController::s_self = nullptr;

void InputController::attach(GLFWwindow* w) {
    win_ = w; s_self = this;
    glfwGetCursorPos(w, &rawX_, &rawY_);
    lastRawX_ = rawX_; lastRawY_ = rawY_;
    glfwSetCursorPosCallback(w, &InputController::cursorCb);
    glfwSetMouseButtonCallback(w, &InputController::buttonCb);
    glfwSetScrollCallback(w, &InputController::scrollCb);
}

void InputController::cursorCb(GLFWwindow*, double x, double y) {
    if (s_self) { s_self->rawX_ = x; s_self->rawY_ = y; }
}

void InputController::buttonCb(GLFWwindow* w, int button, int action, int) {
    if (!s_self || button != GLFW_MOUSE_BUTTON_LEFT) return;
    if (action == GLFW_PRESS) {
        glfwGetCursorPos(w, &s_self->rawX_, &s_self->rawY_);
        s_self->lastRawX_ = s_self->rawX_;
        s_self->lastRawY_ = s_self->rawY_;
        s_self->dragging_ = true;
    } else if (action == GLFW_RELEASE) {
        s_self->dragging_ = false;
    }
}

void InputController::scrollCb(GLFWwindow*, double, double dy) {
    if (!s_self) return;
    s_self->pendingScroll_ += dy;
    s_self->hasOverride_ = false;      // мышь перебивает клавиатурный якорь
}

bool InputController::update(Document& doc, int fbW, int fbH, double dt) {
    int winW = 1, winH = 1;
    glfwGetWindowSize(win_, &winW, &winH);
    double kx = winW > 0 ? double(fbW) / winW : 1.0;
    double ky = winH > 0 ? double(fbH) / winH : 1.0;

    double sx = rawX_ * kx,     sy = fbH - rawY_ * ky;
    double lx = lastRawX_ * kx, ly = fbH - lastRawY_ * ky;

    bool changed = false;

    // --- панорама ---
    if (dragging_) {
        double dx = sx - lx, dy = sy - ly;
        if (dx != 0.0 || dy != 0.0) {
            panByPixels(doc.camera, dx, dy);
            changed = true;
            hasAnchor_ = false; targetUpp_ = 0.0;   // курсор уехал — якорь недействителен
        }
    }

    // --- скролл -> цель ---
    if (pendingScroll_ != 0.0) {
        ScreenPt a = hasOverride_ ? anchorOverride_ : ScreenPt{ sx, sy };
        anchorScreen_ = a;
        anchorWorld_  = screenToWorld(doc.camera, fbW, fbH, a.x, a.y);
        hasAnchor_ = true;
        double base = (targetUpp_ > 0.0) ? targetUpp_ : doc.camera.unitsPerPixel;
        targetUpp_ = std::clamp(base * std::pow(kMinFactor, pendingScroll_),
                                minUnitsPerPixel(doc.camera), 4.0);
        pendingScroll_ = 0.0;
        hasOverride_ = false;
    }

    if (hasAnchor_ && targetUpp_ > 0.0) {
        targetUpp_ = std::clamp(targetUpp_, minUnitsPerPixel(doc.camera), 4.0);  // цель могла устареть
        double alpha = 1.0 - std::exp(-kZoomSpeed * dt);
        double cur   = doc.camera.unitsPerPixel;
        double newUpp = cur + (targetUpp_ - cur) * alpha;
        if (std::abs(newUpp / targetUpp_ - 1.0) < kSnapEps) newUpp = targetUpp_;
        newUpp = std::clamp(newUpp, minUnitsPerPixel(doc.camera), 4.0);          // <-- ДО сравнения
        if (newUpp != cur) {
            doc.camera.unitsPerPixel = newUpp;
            doc.camera.cx = anchorWorld_.x - (anchorScreen_.x - 0.5 * fbW) * newUpp;
            doc.camera.cy = anchorWorld_.y - (anchorScreen_.y - 0.5 * fbH) * newUpp;
            changed = true;
        }
        if (newUpp == targetUpp_) { targetUpp_ = 0.0; hasAnchor_ = false; }
    }

    lastRawX_ = rawX_; lastRawY_ = rawY_;
    clampCamera(doc.camera);                       // единственная точка clamp
    mouseWorld_ = screenToWorld(doc.camera, fbW, fbH, sx, sy);
    return changed;
}