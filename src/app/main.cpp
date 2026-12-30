#include "core/Document.h"
#include "core/View.h"
#include "core/expr/Expr.h"
#include "render/GLContext.h"
#include "render/Shader.h"
#include "render/Renderer.h"
#include "render/FractalRegistry.h"
#include "render/GpuTimer.h"
#include "export/PngWriter.h"
#include "app/InputController.h"
#include "app/Quality.h"
#include "ui/ImGuiLayer.h"
#include "ui/Panels.h"

#include <GLFW/glfw3.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <imgui.h>
#include <string>
#include <vector>

static constexpr int kTileSide = 512;

static FractalUniforms makeUniforms(const Document& doc, int tw, int th, float effScale) {
    FractalUniforms u{};
    u.res[0] = float(tw);
    u.res[1] = float(th);
    u.center[0] = float(doc.camera.cx);
    u.center[1] = float(doc.camera.cy);
    u.scale = float(doc.camera.unitsPerPixel / effScale);
    u.unitsPerPixel = float(doc.camera.unitsPerPixel);
    u.maxIter = doc.maxIter;
    u.eps = doc.eps;
    u.colorMode = doc.colorMode;
    for (const auto& p : doc.params) {
        if (p.slot < 0 || p.slot >= Document::kMaxSlots) continue;
        u.p[p.slot] = p.re;
        if (p.kind == ParamKind::Complex && p.slot + 1 < Document::kMaxSlots)
            u.p[p.slot + 1] = p.im;
    }
    return u;
}

static bool applyFractal(Document& doc, const FractalDef& def, UiState& ui) {
    doc.fractalId = def.id;
    doc.maxIter = def.defaultMaxIter;
    doc.camera.unitsPerPixel = def.defaultUpp;
    doc.params.clear();
    for (const auto& pd : def.params) {
        Param p;
        p.name = pd.name;
        p.kind = pd.complex ? ParamKind::Complex : ParamKind::Real;
        p.re = pd.defRe; p.im = pd.defIm;
        p.minv = pd.minv; p.maxv = pd.maxv;
        doc.params.push_back(p);
    }
    doc.assignSlots();
    if (def.kind == FractalKind::NewtonExpr) {
        doc.expression = ui.exprBuf[0] ? ui.exprBuf : "z^3 - 1";
        std::strncpy(ui.exprBuf, doc.expression.c_str(), sizeof(ui.exprBuf) - 1);
    }
    return true;
}

static bool tryCompileAndBuild(Document& doc, const FractalDef& def,
                               const std::string& shaderRoot,
                               Shader& shader, UiState& ui) {
    ui.compileError.clear();
    ui.errorPos = -1;
    ui.warning.clear();

    std::string body;
    if (def.kind == FractalKind::NewtonExpr) {
        expr::Symbols syms;
        for (const auto& p : doc.params)
            syms[p.name] = expr::Symbol{p.slot, p.kind == ParamKind::Complex};

        auto res = expr::compileNewton(doc.expression, syms, Document::kMaxSlots);
        if (!res.ok) {
            ui.compileError = res.error;
            ui.errorPos = res.errorPos;
            return false;
        }
        body = res.glsl;

        for (const auto& nv : res.newVars)
            doc.ensure(nv);
        doc.assignSlots();

        if (res.nonHolomorphic)
            ui.warning = "warning: conj/abs/re/im are not holomorphic";
    }

    std::string vs = loadGlsl("fullscreen.vert", shaderRoot);
    std::string fs = buildFragmentSource(def, shaderRoot, body);
    if (vs.empty() || fs.empty()) {
        ui.compileError = "failed to assemble shader source";
        return false;
    }
    if (!shader.build(vs, fs)) {
        ui.compileError = "shader compilation failed (see console)";
        return false;
    }
    return true;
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
        std::fprintf(stderr, "нет фракталов в реестре\n");
        ctx.shutdown(); return 1;
    }

    Document doc;
    UiState ui;
    size_t curIdx = 0;
    const FractalDef* def = &defs[curIdx];
    applyFractal(doc, *def, ui);

    Renderer renderer; renderer.init();
    Shader shader;
    if (!tryCompileAndBuild(doc, *def, shaderRoot, shader, ui)) {
        std::fprintf(stderr, "стартовый шейдер не собрался: %s\n", ui.compileError.c_str());
        ctx.shutdown(); return 1;
    }

    GpuTimer gpuTimer;
    if (!gpuTimer.init())
        std::printf("GPU timer недоступен, авто-качество отключено\n");

    ImGuiLayer imgui;
    imgui.init(ctx.window());

    InputController input;
    Quality quality;

    bool dirty = true;
    int shot = 0;
    float lastEff = -1.f;
    double prevT = glfwGetTime(), titleT = 0, fps = 60;
    const double baseUpp = Camera{}.unitsPerPixel;

    std::printf("формула: %s\n", def->id.c_str());

    while (!ctx.shouldClose()) {
        ctx.poll();
        double now = glfwGetTime();
        double dt = std::min(0.1, now - prevT);
        prevT = now;

        int fbW = ctx.width(), fbH = ctx.height();
        if (!fbW || !fbH) { ctx.present(); continue; }

        // --- UI ---
        imgui.beginFrame();
        UiActions act;
        drawPanels(doc, ui, act, def, quality, gpuTimer.lastMs(), float(fps), baseUpp);

        // --- канвас ---
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::Begin("Canvas", nullptr,
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse |
            ImGuiWindowFlags_NoCollapse);
        ImVec2 org = ImGui::GetCursorScreenPos();
        ImVec2 av  = ImGui::GetContentRegionAvail();
        ImVec2 fs  = ImGui::GetIO().DisplayFramebufferScale;
        CanvasRect cv;
        cv.w = std::max(1.0f, av.x * fs.x);
        cv.h = std::max(1.0f, av.y * fs.y);
        cv.x = org.x * fs.x;
        cv.y = fbH - (org.y + av.y) * fs.y;
        ImGui::Image((ImTextureID)(intptr_t)renderer.texture(), av, ImVec2(0, 1), ImVec2(1, 0));
        bool hovered = ImGui::IsItemHovered();
        ImGui::End();
        ImGui::PopStyleVar();

        // --- ввод ---
        ImGuiIO& io = ImGui::GetIO();
        InputFrame in;
        in.mouseX = io.MousePos.x * fs.x;
        in.mouseY = fbH - io.MousePos.y * fs.y;
        in.mouseDown = io.MouseDown[0];
        in.hovered = hovered;
        in.wheel = io.MouseWheel;
        bool changed = input.update(doc, cv, in, dt);

        if (!io.WantTextInput) {
            double dx = 0, dy = 0, sp = 700.0 * dt;
            if (ImGui::IsKeyDown(ImGuiKey_LeftArrow))  dx += sp;
            if (ImGui::IsKeyDown(ImGuiKey_RightArrow)) dx -= sp;
            if (ImGui::IsKeyDown(ImGuiKey_DownArrow))  dy += sp;
            if (ImGui::IsKeyDown(ImGuiKey_UpArrow))    dy -= sp;
            if (dx || dy) { panByPixels(doc.camera, dx, dy); changed = true; }
            ScreenPt mid{cv.w * 0.5, cv.h * 0.5};
            if (ImGui::IsKeyDown(ImGuiKey_Equal)) input.addScrollAt(dt * 8.0, mid);
            if (ImGui::IsKeyDown(ImGuiKey_Minus)) input.addScrollAt(-dt * 8.0, mid);
        }

        // --- действия из UI ---
        if (act.switchTo >= 0 && size_t(act.switchTo) < defs.size()) {
            curIdx = size_t(act.switchTo);
            def = &defs[curIdx];
            applyFractal(doc, *def, ui);
            if (tryCompileAndBuild(doc, *def, shaderRoot, shader, ui)) {
                dirty = true;
                quality.resetAuto();
                gpuTimer.invalidate();
                std::printf("фрактал: %s\n", def->id.c_str());
            } else {
                curIdx = 0; def = &defs[0];
                applyFractal(doc, *def, ui);
            }
        }

        if (ui.exprEdited && now - ui.lastEdit > 0.25) {
            ui.exprEdited = false;
            doc.expression = ui.exprBuf;
            act.rebuild = true;
        }

        if (act.rebuild) {
            if (tryCompileAndBuild(doc, *def, shaderRoot, shader, ui)) {
                dirty = true;
                gpuTimer.invalidate();
            }
        }

        if (act.resetView) {
            doc.camera = Camera{};
            doc.camera.unitsPerPixel = def->defaultUpp;
            input.resetZoom();
            changed = true;
        }

        if (act.exportNow) {
            int ss = 1 << ui.ssIndex;
            long long ew = (long long)ui.exportW * ss;
            long long eh = (long long)ui.exportH * ss;
            if (ew * eh > 64'000'000LL) {
                ui.warning = "слишком большой кадр (>64 Mpx)";
            } else {
                renderer.ensureTarget(int(ew), int(eh));
                float es = float(double(ew) / cv.w);
                renderer.draw(shader, makeUniforms(doc, int(ew), int(eh), es),
                              kTileSide, /*syncTiles=*/true);
                std::vector<uint8_t> px;
                renderer.readPixels(px);
                savePngSupersampled(ui.exportPath, ui.exportW, ui.exportH, ss, px.data());
                gpuTimer.invalidate();
                dirty = true;
            }
        }

        if (changed) { quality.touch(now); dirty = true; }

        float eff = quality.effectiveScale(now, int(cv.w), int(cv.h));
        if (eff != lastEff) { lastEff = eff; dirty = true; gpuTimer.invalidate(); }

        int tw = std::max(1, int(cv.w * eff));
        int th = std::max(1, int(cv.h * eff));
        if (tw != renderer.targetW() || th != renderer.targetH()) {
            dirty = true; gpuTimer.invalidate();
        }

        if (dirty) {
            renderer.ensureTarget(tw, th);
            gpuTimer.begin();
            renderer.draw(shader, makeUniforms(doc, tw, th, eff),
                          kTileSide, eff >= quality.baseScale);
            gpuTimer.end();
            dirty = false;
        }

        if (quality.isInteracting(now) && eff < quality.baseScale)
            quality.adaptToGpuTime(gpuTimer.takeMs());

        imgui.endFrame();
        ctx.present();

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
            glfwSetWindowTitle(ctx.window(), buf);
        }
    }

    imgui.shutdown();
    gpuTimer.shutdown();
    renderer.shutdown();
    ctx.shutdown();
    return 0;
}