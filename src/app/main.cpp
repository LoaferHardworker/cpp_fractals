#include "core/Document.h"
#include "render/GLContext.h"
#include "render/Shader.h"
#include "render/Renderer.h"
#include "render/FractalRegistry.h"
#include "export/PngWriter.h"

#include <GLFW/glfw3.h>
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

// детектор фронта нажатия без колбэков — проще, чем жонглировать user pointer
struct Keys {
    std::unordered_map<int, bool> prev;
    bool pressed(GLFWwindow* w, int key) {
        bool now = glfwGetKey(w, key) == GLFW_PRESS;
        bool was = prev[key];
        prev[key] = now;
        return now && !was;
    }
};

static FractalUniforms makeUniforms(const Document& doc, int tw, int th) {
    FractalUniforms u{};
    u.res[0] = float(tw);
    u.res[1] = float(th);
    u.center[0] = float(doc.camera.cx);      // единственное место потери точности double->float
    u.center[1] = float(doc.camera.cy);
    // scale задан на ПИКСЕЛЬ ОКНА => делим на renderScale, чтобы видимая область не менялась
    u.scale = float(doc.camera.unitsPerPixel / doc.renderScale);
    u.maxIter = doc.maxIter;
    u.eps = doc.eps;
    for (size_t i = 0; i < doc.params.size() && i < 8; ++i) u.p[i] = doc.params[i].value;
    return u;
}

int main(int argc, char** argv) {
    std::string shaderRoot =
        (argc > 1) ? argv[1]
        : (std::filesystem::exists("shaders/newton.frag") ? "shaders" : FRONTALAB_SHADER_DIR);

    GLContext ctx;
    if (!ctx.init(1280, 800, "cpp fractals")) { ctx.shutdown(); return 1; }

    Document doc;
    const FractalDef* def = findFractal(doc.fractalId);
    if (!def) { std::fprintf(stderr, "нет такого фрактала\n"); return 1; }
    for (const auto& pd : def->params) doc.params.push_back({pd.name, pd.def, pd.minv, pd.maxv});

    Renderer renderer;
    renderer.init();
    Shader shader;

    auto rebuild = [&]() {
        std::string vs = loadGlsl("fullscreen.vert", shaderRoot);
        std::string fs = buildFragmentSource(*def, shaderRoot);
        if (vs.empty() || fs.empty()) return false;
        return shader.build(vs, fs);
    };
    if (!rebuild()) { std::fprintf(stderr, "стартовый шейдер не собрался\n"); return 1; }

    std::printf(
        "Esc — выход | R — перезагрузить шейдер | F — PNG\n"
        "1/2/3 — качество 0.5x/1x/2x | [ ] — параметр a | 0 — сброс\n");

    Keys keys;
    bool dirty = true;
    int shot = 0;

    while (!ctx.shouldClose()) {
        ctx.poll();
        GLFWwindow* w = ctx.window();

        if (keys.pressed(w, GLFW_KEY_ESCAPE)) break;
        if (keys.pressed(w, GLFW_KEY_R)) { if (rebuild()) dirty = true; }
        if (keys.pressed(w, GLFW_KEY_1)) { doc.renderScale = 0.5f; dirty = true; }
        if (keys.pressed(w, GLFW_KEY_2)) { doc.renderScale = 1.0f; dirty = true; }
        if (keys.pressed(w, GLFW_KEY_3)) { doc.renderScale = 2.0f; dirty = true; }
        if (keys.pressed(w, GLFW_KEY_LEFT_BRACKET))  { doc.bump("a", -0.05f); dirty = true; }
        if (keys.pressed(w, GLFW_KEY_RIGHT_BRACKET)) { doc.bump("a", +0.05f); dirty = true; }
        if (keys.pressed(w, GLFW_KEY_0)) {
            doc.camera = Camera{};
            for (size_t i = 0; i < doc.params.size(); ++i) doc.params[i].value = def->params[i].def;
            dirty = true;
        }
        if (keys.pressed(w, GLFW_KEY_F)) {
            std::vector<uint8_t> px;
            renderer.readPixels(px);
            char name[64];
            std::snprintf(name, sizeof(name), "fractal_%03d.png", ++shot);
            savePngRGBA(name, renderer.targetW(), renderer.targetH(), px.data());
        }

        int fbW = ctx.width(), fbH = ctx.height();
        if (fbW == 0 || fbH == 0) { ctx.present(); continue; }   // окно свёрнуто

        int tw = std::max(1, int(fbW * doc.renderScale));
        int th = std::max(1, int(fbH * doc.renderScale));
        if (tw != renderer.targetW() || th != renderer.targetH()) dirty = true;

        if (dirty) {                       // статичная картинка не грузит GPU вообще
            renderer.ensureTarget(tw, th);
            renderer.draw(shader, makeUniforms(doc, tw, th));
            dirty = false;
        }
        renderer.present(fbW, fbH);
        ctx.present();
    }

    renderer.shutdown();
    ctx.shutdown();
    return 0;
}