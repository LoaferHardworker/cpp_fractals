#include "core/Document.h"
#include "core/View.h"
#include "render/GLContext.h"
#include "render/Shader.h"
#include "render/Renderer.h"
#include "render/FractalRegistry.h"
#include "render/GpuTimer.h"
#include "export/PngWriter.h"
#include "app/InputController.h"
#include "app/Quality.h"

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

static FractalUniforms makeUniforms(const Document& doc, int tw, int th, float effScale) {
    FractalUniforms u{};
    u.res[0] = float(tw);
    u.res[1] = float(th);
    u.center[0] = float(doc.camera.cx);      // единственное место потери точности double->float
    u.center[1] = float(doc.camera.cy);
    // scale задан на ПИКСЕЛЬ ОКНА => делим на effScale, чтобы видимая область не менялась
    u.scale = float(doc.camera.unitsPerPixel / effScale);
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

    // Сканируем папку с формулами
    scanFractals(shaderRoot);
    auto& defs = fractalRegistry();
    if (defs.empty()) {
        std::fprintf(stderr, "нет файлов shaders/bodies/*.glsl\n");
        ctx.shutdown();
        return 1;
    }

    // Текущая формула: первая в списке (по алфавиту)
    size_t cur = 0;
    Document doc;
    const FractalDef* def = &defs[cur];

    Renderer renderer;
    renderer.init();
    Shader shader;

    // Вспомогательная лямбда: копирует параметры из def в doc
    auto applyFractal = [&]() {
        doc.fractalId = def->id;
        doc.params.clear();
        for (const auto& pd : def->params) {
            doc.params.push_back({pd.name, pd.def, pd.minv, pd.maxv});
        }
    };

    // Вспомогательная лямбда: пересобирает шейдер из текущей формулы
    auto rebuild = [&]() {
        std::string vs = loadGlsl("fullscreen.vert", shaderRoot);
        std::string fs = buildFragmentSource(*def, shaderRoot);
        if (vs.empty() || fs.empty()) return false;
        return shader.build(vs, fs);
    };

    // Инициализация: применяем первую формулу и собираем шейдер
    applyFractal();
    if (!rebuild()) { 
        std::fprintf(stderr, "стартовый шейдер не собрался\n");
        ctx.shutdown(); 
        return 1; 
    }

    GpuTimer gpuTimer;
    // gpuTimer.init();
    if (!gpuTimer.init()) {
        std::printf("GPU timer недоступен, авто-качество отключено\n");
        // adaptToGpuTime будет всегда получать -1 и ничего не делать
    }

    std::printf("формула: %s\n", def->id.c_str());

    std::printf(
        "Esc — выход | R — перезагрузить шейдер | F — PNG\n"
        "1/2/3 — качество 0.5x/1x/2x | [ ] — параметр a | 0 — сброс\n");

    InputController input;
    input.attach(ctx.window());
    Quality quality;
    Keys keys;

    bool dirty = true;
    int shot = 0;
    float lastEff = -1.0f;
    double prevT = glfwGetTime();
    double titleT = 0.0;
    double fps = 60.0;
    const double baseUpp = Camera{}.unitsPerPixel;

    while (!ctx.shouldClose()) {
        ctx.poll();
        GLFWwindow* w = ctx.window();

        double now = glfwGetTime();
        double dt = std::min(0.1, now - prevT);
        prevT = now;

        int fbW = ctx.width(), fbH = ctx.height();

        if (fbW == 0 || fbH == 0) { //окно свернуто
            ctx.present();
            continue;
        }

        bool changed = input.update(doc, fbW, fbH, dt);

        const double panSpeed = 700.0;
        double dx = 0.0, dy = 0.0;

        if (glfwGetKey(w, GLFW_KEY_LEFT) == GLFW_PRESS) dx += panSpeed * dt;
        if (glfwGetKey(w, GLFW_KEY_RIGHT) == GLFW_PRESS) dx -= panSpeed * dt;
        if (glfwGetKey(w, GLFW_KEY_DOWN) == GLFW_PRESS) dy += panSpeed * dt;
        if (glfwGetKey(w, GLFW_KEY_UP) == GLFW_PRESS) dy -= panSpeed * dt;

        if (dx != 0. or dy != 0.) {
            panByPixels(doc.camera, dx, dy);
            changed = true;
        }

        const double cx = fbW * 0.5, cy = fbH * 0.5;

        if (glfwGetKey(w, GLFW_KEY_EQUAL) == GLFW_PRESS
            or glfwGetKey(w, GLFW_KEY_KP_ADD) == GLFW_PRESS) {
            // zoomAt(doc.camera, fbW, fbH, cx, cy, std::pow(0.5, dt));
            input.addScroll(dt * 8.0);
            changed = true;
        }
        if (glfwGetKey(w, GLFW_KEY_MINUS) == GLFW_PRESS
            or glfwGetKey(w, GLFW_KEY_KP_SUBTRACT) == GLFW_PRESS) {
            // zoomAt(doc.camera, fbW, fbH, cx, cy, std::pow(2.0, dt));
            input.addScroll(-dt * 8.0);
            changed = true;
        }

        if (keys.pressed(w, GLFW_KEY_ESCAPE)) break;
        if (keys.pressed(w, GLFW_KEY_R)) { if (rebuild()) {dirty = true; } }
        if (keys.pressed(w, GLFW_KEY_1)) { quality.baseScale = 0.5f; quality.resetAuto(); dirty = true; }
        if (keys.pressed(w, GLFW_KEY_2)) { quality.baseScale = 1.0f; quality.resetAuto(); dirty = true; }
        if (keys.pressed(w, GLFW_KEY_3)) { quality.baseScale = 2.0f; quality.resetAuto(); dirty = true; }
        if (keys.pressed(w, GLFW_KEY_4)) { quality.baseScale = 4.0f; quality.resetAuto(); dirty = true; }
        if (keys.pressed(w, GLFW_KEY_LEFT_BRACKET))  { doc.bump("a", -0.05f); dirty = true; }
        if (keys.pressed(w, GLFW_KEY_RIGHT_BRACKET)) { doc.bump("a", +0.05f); dirty = true; }
        if (keys.pressed(w, GLFW_KEY_0)) {
            doc.camera = Camera{};
            for (size_t i = 0; i < doc.params.size(); ++i) doc.params[i].value = def->params[i].def;
            dirty = true;
        }
        if (keys.pressed(w, GLFW_KEY_F)) {
            int tw = std::max(1, int(fbW * quality.baseScale));
            int th = std::max(1, int(fbH * quality.baseScale));
            renderer.ensureTarget(tw, th);
            renderer.draw(shader, makeUniforms(doc, tw, th, quality.baseScale));
            std::vector<uint8_t> px;
            renderer.readPixels(px);
            char name[96];
            std::snprintf(name, sizeof(name), "%s_%03d.png", def->id.c_str(), ++shot);
            savePngRGBA(name, tw, th, px.data());
            dirty = true;                       // вернуть экранное качество
        }
        if (keys.pressed(w, GLFW_KEY_TAB)) {
            size_t next = (cur + 1) % defs.size();
            const FractalDef* prevDef = def;
            def = &defs[next];
            applyFractal();
            if (rebuild()) {
                cur = next;
                dirty = true;
                std::printf("формула: %s\n", def->id.c_str());
            }
            else { // возвращаем модель к рабочему шейдеру
                def = prevDef;
                applyFractal();
            }
            quality.resetAuto();
        }


        if (changed) {
            quality.touch(now);
            dirty = true;
        }
        float eff = quality.effectiveScale(now);
        if (eff != lastEff) {
            lastEff = eff;
            dirty = true;
        }

        int tw = std::max(1, int(fbW * eff));
        int th = std::max(1, int(fbH * eff));
        if (tw != renderer.targetW() || th != renderer.targetH()) dirty = true;

        if (dirty) {
            renderer.ensureTarget(tw, th);
            gpuTimer.begin();
            renderer.draw(shader, makeUniforms(doc, tw, th, eff));
            gpuTimer.end();
            dirty = false;
        }
        renderer.present(fbW, fbH);
        ctx.present();

        // Авто-качество только во время взаимодействия
        if (quality.isInteracting(now)) {
            float ms = gpuTimer.getMs();
            quality.adaptToGpuTime(ms);
            // если scale изменился — следующий кадр перерисуется
            // (не ставим dirty здесь: изменение применится естественно
            //  через проверку eff != lastEff в начале следующего цикла)
        }

        fps = fps * 0.9 + (dt > 0 ? 1.0 / dt : 60.0) * 0.1;
        if (now - titleT > 0.2) {
            titleT = now;
            char buf[320];
            std::snprintf(buf, sizeof(buf),
                "%s | z=(%.6g, %.6g) | zoom %.4g | %.2fx | %.0f fps%s",
                def->id.c_str(), input.mouseWorld().x, input.mouseWorld().y,
                baseUpp / doc.camera.unitsPerPixel, eff, fps,
                atPrecisionLimit(doc.camera) ? " | [PRECISION LIMIT]" : "");
            glfwSetWindowTitle(w, buf);
        }
    }
    gpuTimer.shutdown();
    renderer.shutdown();
    ctx.shutdown();
    return 0;
}