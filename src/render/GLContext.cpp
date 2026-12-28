// GLContext.cpp
#include "render/GLContext.h"
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <cstdio>

#ifdef _WIN32
#  define GLCB __stdcall
#else
#  define GLCB
#endif
#ifndef GL_DEBUG_OUTPUT
#  define GL_DEBUG_OUTPUT 0x92E9
#  define GL_DEBUG_OUTPUT_SYNCHRONOUS 0x8242
#endif

static void glfwErrorCb(int code, const char* desc) {
    std::fprintf(stderr, "[glfw %d] %s\n", code, desc);
}

void GLContext::framebufferSizeCb(GLFWwindow* w, int width, int height) {
    if (auto* self = static_cast<GLContext*>(glfwGetWindowUserPointer(w))) {
        self->fbW_ = width; self->fbH_ = height;
    }
}

static void GLCB debugCb(GLenum, GLenum type, GLuint, GLenum severity,
                         GLsizei, const GLchar* msg, const void*) {
    if (severity == 0x826B) return;                 // NOTIFICATION — шум
    std::fprintf(stderr, "[gl type=0x%X] %s\n", type, msg);
}

bool GLContext::init(int w, int h, const char* title) {
    glfwSetErrorCallback(glfwErrorCb);
    if (!glfwInit()) return false;

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
    glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);

    win_ = glfwCreateWindow(w, h, title, nullptr, nullptr);
    if (!win_) { glfwTerminate(); return false; }

    glfwSetWindowUserPointer(win_, this);
    glfwMakeContextCurrent(win_);
    if (!gladLoadGL((GLADloadfunc)glfwGetProcAddress)) {
        std::fprintf(stderr, "glad: не удалось загрузить GL\n");
        return false;
    }
    glfwSwapInterval(1);
    glfwGetFramebufferSize(win_, &fbW_, &fbH_);
    glfwSetFramebufferSizeCallback(win_, framebufferSizeCb);

    std::printf("GL %s | %s | %s\n",
        (const char*)glGetString(GL_VERSION),
        (const char*)glGetString(GL_VENDOR),
        (const char*)glGetString(GL_RENDERER));
#if 0
    // KHR_debug, если драйвер умеет — сильно упрощает жизнь на Intel/Mesa
    if (glfwExtensionSupported("GL_KHR_debug")) {
        using Fn = void(GLCB*)(GLenum, GLenum, GLuint, GLenum, GLsizei, const GLchar*, const void*);
        auto fn = reinterpret_cast<Fn>(glfwGetProcAddress("glDebugMessageCallback"));
        if (fn) {
            glEnable(GL_DEBUG_OUTPUT);
            glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
            fn(debugCb, nullptr);
        }
    }
#endif
    return true;
}

void GLContext::shutdown() {
    if (win_) { glfwDestroyWindow(win_); win_ = nullptr; }
    glfwTerminate();
}
void GLContext::poll()    { glfwPollEvents(); }
void GLContext::present() { glfwSwapBuffers(win_); }
bool GLContext::shouldClose() const { return glfwWindowShouldClose(win_); }