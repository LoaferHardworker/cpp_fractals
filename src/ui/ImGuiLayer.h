#pragma once
struct GLFWwindow;
class ImGuiLayer {
public:
    bool init(GLFWwindow* w);
    void shutdown();
    void beginFrame();
    void prepareRender();  // ImGui::Render() - строит списки команд
    void finishRender();   // ImGui_ImplOpenGL3_RenderDrawData() - рисует
    void endFrame();       // для совместимости: prepareRender + finishRender
};