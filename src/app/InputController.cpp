// InputController.cpp
#include "app/InputController.h"
#include <GLFW/glfw3.h>
#include <cmath>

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

void InputController::cursorCb(GLFWwindow*, double x, double y) {
    if (s_self) { s_self->rawX_ = x; s_self->rawY_ = y; }
}

void InputController::buttonCb(GLFWwindow* w, int button, int action, int) {
    if (!s_self || button != GLFW_MOUSE_BUTTON_LEFT) return;
    if (action == GLFW_PRESS) {
        glfwGetCursorPos(w, &s_self->rawX_, &s_self->rawY_);
        s_self->lastRawX_ = s_self->rawX_;      // иначе первый кадр даст скачок
        s_self->lastRawY_ = s_self->rawY_;
        s_self->dragging_ = true;
    } else if (action == GLFW_RELEASE) {
        s_self->dragging_ = false;
    }
}

void InputController::scrollCb(GLFWwindow*, double, double dy) {
    if (s_self) s_self->scroll_ += dy;          // дробные deltas тачпада — норм
}

bool InputController::update(Document& doc, int fbW, int fbH) {
    int winW = 1, winH = 1;
    glfwGetWindowSize(win_, &winW, &winH);
    double kx = winW > 0 ? double(fbW) / winW : 1.0;   // DPI: окно != фреймбуфер
    double ky = winH > 0 ? double(fbH) / winH : 1.0;

    double sx = rawX_ * kx,      sy = fbH - rawY_ * ky;   // единственный переворот Y
    double lx = lastRawX_ * kx,  ly = fbH - lastRawY_ * ky;

    bool changed = false;
    if (dragging_) {
        double dx = sx - lx, dy = sy - ly;
        if (dx != 0.0 || dy != 0.0) { panByPixels(doc.camera, dx, dy); changed = true; }
    }
    if (scroll_ != 0.0) {
        zoomAt(doc.camera, fbW, fbH, sx, sy, std::pow(1.0 / 1.2, scroll_));
        scroll_ = 0.0;
        changed = true;
    }
    lastRawX_ = rawX_; lastRawY_ = rawY_;
    mouseWorld_ = screenToWorld(doc.camera, fbW, fbH, sx, sy);
    return changed;
}