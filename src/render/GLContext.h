// GLContext.h
#pragma once
struct GLFWwindow;

class GLContext {
public:
    bool init(int w, int h, const char* title);
    void shutdown();
    void poll();
    void present();
    bool shouldClose() const;
    int  width()  const { return fbW_; }
    int  height() const { return fbH_; }
    GLFWwindow* window() const { return win_; }
private:
    static void framebufferSizeCb(GLFWwindow*, int, int);
    GLFWwindow* win_ = nullptr;
    int fbW_ = 0, fbH_ = 0;
};