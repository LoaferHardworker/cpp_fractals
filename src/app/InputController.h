// InputController.h
#pragma once
#include "core/View.h"
struct GLFWwindow;
struct Document;

class InputController {
public:
    void attach(GLFWwindow* w);
    bool update(Document& doc, int fbW, int fbH);   // true = вид изменился
    ScreenPt mouseWorld() const { return mouseWorld_; }
    bool dragging() const { return dragging_; }
private:
    static InputController* s_self;
    static void cursorCb(GLFWwindow*, double, double);
    static void buttonCb(GLFWwindow*, int, int, int);
    static void scrollCb(GLFWwindow*, double, double);

    GLFWwindow* win_ = nullptr;
    double rawX_ = 0, rawY_ = 0;         // координаты GLFW: пиксели окна, Y вниз
    double lastRawX_ = 0, lastRawY_ = 0;
    double scroll_ = 0;
    bool dragging_ = false;
    ScreenPt mouseWorld_{0, 0};
};