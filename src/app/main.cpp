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

struct Keys {
    std::unordered_map<int, bool> prev;
    bool pressed(GLFWwindow* w, int key) {
        bool now = glfwGetKey(w, key) == GLFW_PRESS;
        bool was = prev[key];
        prev[key] = now;
        return now && !was;
    }
};

static constexpr int kTileSide = 512;   // 0.26 Mpx на draw call — заведомо ниже порога TDR

static FractalUniforms makeUniforms(const Document& doc, int tw, int th, float effScale) {
    FractalUniforms u{};
    u.res[0] = float(tw);
    u.res[1] = float(th);
    u.center[0] = float(doc.camera.cx);
    u.center[1] = float(doc.camera.cy);
    u.scale = float(doc.camera.unitsPerPixel / effScale);
    u.unitsPerPixel = float(doc.camera.unitsPerPixel);   // не зависит от качества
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

    scanFractals(shaderRoot);
    auto& defs = fractalRegistry();
    if (defs.empty()) {
        std::fprintf(stderr, "нет файлов shaders/bodies/*.glsl\n");
        ctx.shutdown(); return 1;
    }

    size_t cur = 0;
    Document doc;
    const FractalDef* def = &defs[cur];

    Renderer renderer; renderer.init();
    Shader shader;

    auto applyFractal = [&] {
        doc.fractalId = def->id;
        doc.params.clear();
        for (const auto& pd : def->params)
            doc.params.push_back({pd.name, pd.def, pd.minv, pd.maxv});
    };
    auto rebuild = [&] {
        std::string vs = loadGlsl("fullscreen.vert", shaderRoot);
        std::string fs = buildFragmentSource(*def, shaderRoot);
        if (vs.empty() || fs.empty()) return false;
        return shader.build(vs, fs);
    };

    applyFractal();
    if (!rebuild()) {
        std::fprintf(stderr, "стартовый шейдер не собрался\n");
        ctx.shutdown(); return 1;
    }

    GpuTimer gpuTimer;
    if (!gpuTimer.init())
        std::printf("GPU timer недоступен, авто-качество отключено\n");

    std::printf("формула: %s\n", def->id.c_str());
    std::printf("ЛКМ — панорама | колесо — зум к курсору | стрелки, +/- — то же\n"
                "Tab — формула | R — перезагрузить | F — PNG | 1/2/3/4 — качество | 0 — сброс\n");

    InputController input; input.attach(ctx.window());
    Quality quality;
    Keys keys;

    bool dirty = true;
    int shot = 0;
    float lastEff = -1.0f;
    double prevT = glfwGetTime(), titleT = 0.0, fps = 60.0;
    const double baseUpp = Camera{}.unitsPerPixel;

    while (!ctx.shouldClose()) {
        ctx.poll();
        GLFWwindow* w = ctx.window();
        double now = glfwGetTime();
        double dt = std::min(0.1, now - prevT); prevT = now;

        int fbW = ctx.width(), fbH = ctx.height();
        if (fbW == 0 || fbH == 0) { ctx.present(); continue; }

        bool changed = input.update(doc, fbW, fbH, dt);

        // --- клавиатурная панорама (взгляд едет, картинка — наоборот) ---
        const double panSpeed = 700.0;
        double dx = 0.0, dy = 0.0;
        if (glfwGetKey(w, GLFW_KEY_LEFT)  == GLFW_PRESS) dx += panSpeed * dt;
        if (glfwGetKey(w, GLFW_KEY_RIGHT) == GLFW_PRESS) dx -= panSpeed * dt;
        if (glfwGetKey(w, GLFW_KEY_DOWN)  == GLFW_PRESS) dy += panSpeed * dt;
        if (glfwGetKey(w, GLFW_KEY_UP)    == GLFW_PRESS) dy -= panSpeed * dt;
        if (dx != 0.0 || dy != 0.0) {
            panByPixels(doc.camera, dx, dy);
            clampCamera(doc.camera);
            changed = true;
        }

        // --- клавиатурный зум: якорь — ЦЕНТР окна, не курсор ---
        const ScreenPt center{ fbW * 0.5, fbH * 0.5 };
        if (glfwGetKey(w, GLFW_KEY_EQUAL) == GLFW_PRESS ||
            glfwGetKey(w, GLFW_KEY_KP_ADD) == GLFW_PRESS)
            input.addScrollAt(dt * 8.0, center);      // changed НЕ ставим — сообщит update()
        if (glfwGetKey(w, GLFW_KEY_MINUS) == GLFW_PRESS ||
            glfwGetKey(w, GLFW_KEY_KP_SUBTRACT) == GLFW_PRESS)
            input.addScrollAt(-dt * 8.0, center);

        if (keys.pressed(w, GLFW_KEY_ESCAPE)) break;
        if (keys.pressed(w, GLFW_KEY_R)) { if (rebuild()) dirty = true; }
        if (keys.pressed(w, GLFW_KEY_1)) { quality.baseScale = 0.5f; quality.resetAuto(); }
        if (keys.pressed(w, GLFW_KEY_2)) { quality.baseScale = 1.0f; quality.resetAuto(); }
        if (keys.pressed(w, GLFW_KEY_3)) { quality.baseScale = 2.0f; quality.resetAuto(); }
        if (keys.pressed(w, GLFW_KEY_4)) { quality.baseScale = 4.0f; quality.resetAuto(); }
        if (keys.pressed(w, GLFW_KEY_LEFT_BRACKET))  { doc.bump("a", -0.05f); changed = true; }
        if (keys.pressed(w, GLFW_KEY_RIGHT_BRACKET)) { doc.bump("a", +0.05f); changed = true; }
        if (keys.pressed(w, GLFW_KEY_0)) {
            doc.camera = Camera{};
            input.resetZoom();
            for (size_t i = 0; i < doc.params.size(); ++i)
                doc.params[i].value = def->params[i].def;
            changed = true;
        }

        // --- экспорт: всегда полное качество, тайлами ---
        if (keys.pressed(w, GLFW_KEY_F)) {
            int tw = std::max(1, int(fbW * quality.baseScale));
            int th = std::max(1, int(fbH * quality.baseScale));
            renderer.ensureTarget(tw, th);
            renderer.draw(shader, makeUniforms(doc, tw, th, quality.baseScale), kTileSide);
            std::vector<uint8_t> px;
            renderer.readPixels(px);
            char name[96];
            std::snprintf(name, sizeof(name), "%s_%03d.png", def->id.c_str(), ++shot);
            savePngRGBA(name, tw, th, px.data());
            gpuTimer.invalidate();
            dirty = true;
        }

        if (keys.pressed(w, GLFW_KEY_TAB)) {
            size_t next = (cur + 1) % defs.size();
            const FractalDef* prevDef = def;
            def = &defs[next];
            applyFractal();
            if (rebuild()) {
                cur = next; dirty = true;
                std::printf("формула: %s\n", def->id.c_str());
            } else {
                def = prevDef; applyFractal();
            }
            quality.resetAuto();
            gpuTimer.invalidate();
        }

        if (changed) { quality.touch(now); dirty = true; }

        float eff = quality.effectiveScale(now, fbW, fbH);
        if (eff != lastEff) {
            lastEff = eff;
            dirty = true;
            gpuTimer.invalidate();      // сэмплы от другого разрешения не годятся
        }

        int tw = std::max(1, int(fbW * eff));
        int th = std::max(1, int(fbH * eff));
        if (tw != renderer.targetW() || th != renderer.targetH()) {
            dirty = true;
            gpuTimer.invalidate();
        }

        if (dirty) {
            renderer.ensureTarget(tw, th);
            gpuTimer.begin();                   // внутри сам no-op, если таймер выключен
            renderer.draw(shader, makeUniforms(doc, tw, th, eff), kTileSide);
            gpuTimer.end();
            dirty = false;
        }
        renderer.present(fbW, fbH);
        ctx.present();

        // адаптируемся только если реально работаем в пониженном качестве
        if (quality.isInteracting(now) && eff < quality.baseScale)
            quality.adaptToGpuTime(gpuTimer.takeMs());

        fps = fps * 0.9 + (dt > 0 ? 1.0 / dt : 60.0) * 0.1;
        if (now - titleT > 0.2) {
            titleT = now;
            char buf[384];
            std::snprintf(buf, sizeof(buf),
                "%s | z=(%.6g, %.6g) | zoom %.4g | %.2fx (auto %.2f) | %.0f fps | gpu %.1f ms%s",
                def->id.c_str(), input.mouseWorld().x, input.mouseWorld().y,
                baseUpp / doc.camera.unitsPerPixel, eff, quality.interactiveScale,
                fps, gpuTimer.lastMs(),
                atPrecisionLimit(doc.camera) ? " | [PRECISION LIMIT]" : "");
            glfwSetWindowTitle(w, buf);
        }
    }

    gpuTimer.shutdown();
    renderer.shutdown();
    ctx.shutdown();
    return 0;
}