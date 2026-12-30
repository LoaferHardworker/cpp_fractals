#include "app/InputController.h"
#include <GLFW/glfw3.h>
#include <cmath>
#include <algorithm>

InputController* InputController::s_self = nullptr;

void InputController::attach(GLFWwindow* w) {
    win_ = w;
    s_self = this;
    glfwGetCursorPos(w, &rawX_, &rawY_);
    lastRawX_ = rawX_; lastRawY_ = rawY_;
    glfwSetCursorPosCallback(w, &InputController::cursorCb);
    glfwSetMouseButtonCallback(w, &InputController::buttonCb);
    glfwSetScrollCallback(w, &InputController::scrollCb);
}

// ---------- колбэки ----------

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
    if (s_self) s_self->pendingScroll_ += dy;
}

// ---------- обновление ----------

bool InputController::update(Document& doc, int fbW, int fbH, double dt) {
    // DPI: окно ≠ фреймбуфер
    int winW = 1, winH = 1;
    glfwGetWindowSize(win_, &winW, &winH);
    double kx = winW > 0 ? double(fbW) / winW : 1.0;
    double ky = winH > 0 ? double(fbH) / winH : 1.0;

    // экранные координаты курсора в пикселях ФРЕЙМБУФЕРА, Y вверх
    double sx = rawX_ * kx;
    double sy = fbH - rawY_ * ky;
    double lx = lastRawX_ * kx;
    double ly = fbH - lastRawY_ * ky;

    bool changed = false;

    // --- панорама ---
    if (dragging_) {
        double dx = sx - lx, dy = sy - ly;
        if (dx != 0.0 || dy != 0.0) {
            panByPixels(doc.camera, dx, dy);
            changed = true;
            // во время панорамы якорь зума теряет смысл:
            // курсор уехал, старая экранная точка больше не под курсором
            hasAnchor_ = false;
            targetUpp_ = 0.0;
        }
    }

    // --- накопленный скролл → новый target ---
    if (pendingScroll_ != 0.0) {
        // якорь ставим/обновляем по ТЕКУЩЕМУ положению курсора
        anchorWorld_  = screenToWorld(doc.camera, fbW, fbH, sx, sy);
        anchorScreen_ = { sx, sy };
        hasAnchor_ = true;

        double base = (targetUpp_ > 0.0) ? targetUpp_ : doc.camera.unitsPerPixel;
        double factor = std::pow(kMinFactor, pendingScroll_);
        double newTarget = std::clamp(
            base * factor,
            minUnitsPerPixel(doc.camera),
            4.0);
        targetUpp_ = newTarget;
        pendingScroll_ = 0.0;
    }

    // --- экспоненциальная подтяжка ---
    if (hasAnchor_ && targetUpp_ > 0.0) {
        double alpha = 1.0 - std::exp(-kZoomSpeed * dt);
        double newUpp = doc.camera.unitsPerPixel
                      + (targetUpp_ - doc.camera.unitsPerPixel) * alpha;

        // «доехали» — фиксируем точно и выключаем анимацию
        if (std::abs(newUpp / targetUpp_ - 1.0) < kSnapEps) {
            newUpp = targetUpp_;
            targetUpp_ = 0.0;
            hasAnchor_ = false;
        }

        doc.camera.unitsPerPixel = newUpp;
        // пересчёт центра через якорь — единственное место, где
        // гарантируется, что точка под курсором не уезжает
        doc.camera.cx = anchorWorld_.x - (anchorScreen_.x - 0.5 * fbW) * newUpp;
        doc.camera.cy = anchorWorld_.y - (anchorScreen_.y - 0.5 * fbH) * newUpp;
        changed = true;
    }

    lastRawX_ = rawX_;
    lastRawY_ = rawY_;
    mouseWorld_ = screenToWorld(doc.camera, fbW, fbH, sx, sy);
    return changed;
}