#pragma once
struct GLFWwindow;

class ImGuiLayer {
public:
    bool init(GLFWwindow* w);
    void shutdown();
    void beginFrame();
    void endFrame();
};