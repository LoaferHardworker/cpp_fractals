#include "core/Document.h"
#include "core/View.h"
#include "core/Animation.h"
#include "core/expr/Expr.h"
#include "render/GLContext.h"
#include "render/Shader.h"
#include "render/Renderer.h"
#include "render/FractalRegistry.h"
#include "render/GpuTimer.h"
#include "render/RootTracker.h"
#include "export/PngWriter.h"
#include "export/VideoWriter.h"
#include "app/InputController.h"
#include "app/Quality.h"
#include "ui/ImGuiLayer.h"
#include "ui/Panels.h"

#include <GLFW/glfw3.h>
#include <imgui.h>
#include <algorithm>
#include <clocale>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>
#include <deque>

static constexpr int kTileSide = 512;
static constexpr long long kMaxExportPixels = 32'000'000LL;   // ~128 МБ текстура + readback

// Заполняет u_p[] из параметров модели. Используется и для экрана, и для пробы корней.
static void fillParamSlots(const Document& doc, float* out) {
    for (int i = 0; i < 16; ++i) out[i] = 0.f;
    for (const auto& p : doc.params) {
        if (p.slot < 0 || p.slot >= Document::kMaxSlots) continue;
        out[p.slot] = p.re;
        if (p.kind == ParamKind::Complex && p.slot + 1 < Document::kMaxSlots)
            out[p.slot + 1] = p.im;
    }
}

// effScale задаёт unitsPerPixel цели так, чтобы видимая область не менялась
// при переключении качества. Для экспорта вызывающий подменяет это на пиксель ЦЕЛИ.
static FractalUniforms makeUniforms(const Document& doc, int tw, int th, float effScale,
                                    const RootTracker* roots) {
    FractalUniforms u{};
    u.res[0] = float(tw);
    u.res[1] = float(th);
    u.center[0] = float(doc.camera.cx);
    u.center[1] = float(doc.camera.cy);
    u.scale = float(doc.camera.unitsPerPixel / effScale);
    u.unitsPerPixel = float(doc.camera.unitsPerPixel);
    u.maxIter = doc.maxIter;
    u.eps = doc.eps;
    fillParamSlots(doc, u.p);

    // Нет слежения за корнями -> раскраска «roots» недоступна, переключаем на phase.
    const bool usable = roots && roots->ok();
    u.colorMode = (doc.colorMode == 0 && !usable) ? 1 : doc.colorMode;

    // Порог классификации: половина пикселя или абсолютный минимум,
    // чтобы при глубоком зуме не матчить шум.
    u.rootTol = std::max(2e-3f, 0.5f * u.unitsPerPixel);

    if (usable) {
        std::memcpy(u.roots, roots->xy(), sizeof(u.roots));
    } else {
        for (float& v : u.roots) v = RootTracker::kDead;
    }
    return u;
}

static void setExprBuf(UiState& ui, const std::string& s) {
    std::snprintf(ui.exprBuf, sizeof(ui.exprBuf), "%s", s.c_str());
}

// Готовит модель под фрактал. UiState не трогает — его синхронизирует вызывающий.
static void applyFractal(Document& doc, const FractalDef& def, const char* exprText) {
    doc.fractalId = def.id;
    doc.maxIter = def.defaultMaxIter;
    doc.camera = Camera{};
    doc.camera.unitsPerPixel = def.defaultUpp;
    doc.params.clear();
    doc.anim = Animation{};          // смена фрактала сбрасывает транспорт и треки
    for (const auto& pd : def.params) {
        Param p;
        p.name = pd.name;
        p.kind = pd.complex ? ParamKind::Complex : ParamKind::Real;
        p.re = pd.defRe; p.im = pd.defIm;
        p.minv = pd.minv; p.maxv = pd.maxv;
        doc.params.push_back(p);
    }
    doc.assignSlots();
    if (def.kind == FractalKind::NewtonExpr)
        doc.expression = (exprText && exprText[0]) ? exprText : "z^3 - 1";
    if (def.kind != FractalKind::Escape && !doc.params.empty())
        doc.params[0].reserved = true;
}

// Компилирует в переданные (пробные) doc/shader/probeShader.
// Вызывающий коммитит их только при true. При ошибке пробы — warning, не fatal.
static bool buildInto(Document& doc, const FractalDef& def, const std::string& shaderRoot,
                      Shader& outShader, Shader& outProbe, UiState& ui) {
    ui.compileError.clear();
    ui.errorPos = -1;
    ui.warning.clear();

    std::string body;
    if (def.kind == FractalKind::NewtonExpr) {
        // --- проход 1: разведка состава переменных ---
        // Лимит слотов здесь заведомо большой: разведка не должна падать из-за
        // мусорных слотов, которые мы как раз собираемся освободить.
        {
            expr::Symbols probe;
            for (const auto& p : doc.params)
                probe[p.name] = expr::Symbol{p.slot, p.kind == ParamKind::Complex};
            auto pre = expr::compileNewton(doc.expression, probe, 4096);
            if (pre.ok) {
                doc.params.erase(
                    std::remove_if(doc.params.begin(), doc.params.end(),
                        [&pre](const Param& p) {
                            if (p.reserved) return false;
                            return std::find(pre.usedVars.begin(), pre.usedVars.end(), p.name)
                                   == pre.usedVars.end();
                        }),
                    doc.params.end());
                doc.assignSlots();      // компактно; финальный GLSL ещё НЕ сгенерирован
            }
        }

        // --- проход 2: настоящий codegen по компактным слотам ---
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

        // После этой точки слоты не меняются: они уже зашиты в GLSL.
        for (const auto& kv : syms) {
            Param* p = doc.find(kv.first);
            if (!p) {
                Param np;
                np.name = kv.first;
                np.kind = kv.second.complex ? ParamKind::Complex : ParamKind::Real;
                np.re = 1.0f; np.im = 0.0f;
                np.minv = -2.0f; np.maxv = 2.0f;
                np.slot = kv.second.slot;
                doc.params.push_back(np);
            } else {
                p->slot = kv.second.slot;
            }
        }
        if (res.nonHolomorphic)
            ui.warning = "warning: conj/abs/re/im are not holomorphic";
    }

    // makeUniforms молча выкидывает слоты за пределами u_p[16] — ловим это здесь.
    if (doc.slotsOverflow()) {
        ui.compileError = "too many parameters: " + std::to_string(doc.slotsUsed()) +
                          " slots used, limit " + std::to_string(Document::kMaxSlots);
        return false;
    }

    std::string vs = loadGlsl("fullscreen.vert", shaderRoot);
    std::string fs = buildFragmentSource(def, shaderRoot, body);
    if (vs.empty() || fs.empty()) {
        ui.compileError = "failed to assemble shader source";
        return false;
    }
    if (!outShader.build(vs, fs)) {
        ui.compileError = "shader compilation failed (see console)";
        return false;
    }

    // Проба корней — опциональна. Если не собралась, основной шейдер остаётся рабочим,
    // раскраска «roots» автоматически переключается на «phase».
    if (def.kind != FractalKind::Escape) {
        std::string pfs = buildProbeSource(def, shaderRoot, body);
        if (pfs.empty() || !outProbe.build(vs, pfs))
            ui.warning = "probe shader failed — root tracking disabled";
    }
    return true;
}

int main(int argc, char** argv) {
    std::string shaderRoot =
        (argc > 1) ? argv[1]
        : (std::filesystem::exists("shaders/newton.frag") ? "shaders" : FRONTALAB_SHADER_DIR);

    GLContext ctx;
    if (!ctx.init(1280, 800, "cpp fractals")) { ctx.shutdown(); return 1; }

    // GLFW трогает только LC_CTYPE, но если кто-то позже поставит LC_ALL="",
    // strtod в лексере и snprintf("%.17g") в codegen начнут работать с запятой.
    std::setlocale(LC_NUMERIC, "C");

    scanFractals(shaderRoot);
    auto& defs = fractalRegistry();
    if (defs.empty()) {
        std::fprintf(stderr, "нет фракталов в реестре\n");
        ctx.shutdown(); return 1;
    }

    size_t curIdx = 0;
    for (size_t i = 0; i < defs.size(); ++i)
        if (defs[i].id == "newton_expr") { curIdx = i; break; }
    const FractalDef* def = &defs[curIdx];

    Document doc;
    UiState ui;
    applyFractal(doc, *def, nullptr);
    setExprBuf(ui, doc.expression);

    Renderer renderer; renderer.init();
    Shader shader, probeShader;
    RootTracker roots;
    if (!roots.init()) std::printf("RootTracker недоступен, раскраска roots -> phase\n");

    if (!buildInto(doc, *def, shaderRoot, shader, probeShader, ui)) {
        std::fprintf(stderr, "стартовый шейдер не собрался: %s\n", ui.compileError.c_str());
        ctx.shutdown(); return 1;
    }

    GpuTimer gpuTimer;
    if (!gpuTimer.init()) std::printf("GPU timer недоступен, авто-качество отключено\n");

    ImGuiLayer imgui;
    imgui.init(ctx.window());

    InputController input;
    Quality quality;

    bool dirty = true;
    float lastEff = -1.f;
    FractalUniforms uLast{};
    bool uLastValid = false;
    double prevT = glfwGetTime(), titleT = 0;
    std::deque<double> presentTimes;      // метки реально показанных кадров
    double wallFps = 0.0;                 // частота показа, окно 1 с
    const double baseUpp = Camera{}.unitsPerPixel;

    bool forceDiscover = true;            // первый discover сразу после старта/смены фрактала
    double lastDiscover = -1e9;           // время последнего discover

    std::printf("формула: %s\n", def->id.c_str());
    std::printf("space — play/pause анимации | R — перезагрузить тело\n");

    VideoWriter videoWriter;
    bool videoExportRequested = false;
    int videoTimeParam = -1;
    float videoDuration = 4.0f;
    int videoFps = 30;
    int videoCodec = 0;
    int videoCrf = 23;
    std::string videoPath = "video.mp4";

    while (!ctx.shouldClose()) {
        ctx.poll();
        double now = glfwGetTime();
        double dt = std::min(0.1, now - prevT);
        prevT = now;

        int fbW = ctx.width(), fbH = ctx.height();
        if (!fbW || !fbH) { ctx.present(); continue; }

        imgui.beginFrame();
        ImGuiIO& io = ImGui::GetIO();
        UiActions act;

        // ---------- канвас: фоновое окно во весь экран ----------
        ImGui::SetNextWindowPos(ImVec2(0.f, 0.f));
        ImGui::SetNextWindowSize(io.DisplaySize);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::Begin("Canvas", nullptr,
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar |
            ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBringToFrontOnFocus |
            ImGuiWindowFlags_NoNavInputs | ImGuiWindowFlags_NoSavedSettings);
        ImVec2 org = ImGui::GetCursorScreenPos();
        ImVec2 av  = ImGui::GetContentRegionAvail();
        ImVec2 fbs = io.DisplayFramebufferScale;
        CanvasRect cv;
        cv.w = std::max(1.0, double(av.x) * fbs.x);
        cv.h = std::max(1.0, double(av.y) * fbs.y);
        cv.x = double(org.x) * fbs.x;
        cv.y = double(fbH) - (double(org.y) + av.y) * fbs.y;   // единственный переворот Y
        ImGui::Image((ImTextureID)(intptr_t)renderer.texture(), av, ImVec2(0, 1), ImVec2(1, 0));
        bool hovered = ImGui::IsItemHovered();
        ImGui::End();
        ImGui::PopStyleVar();

        drawPanels(doc, ui, act, def, quality, gpuTimer.lastMs(), float(wallFps), baseUpp, cv, now);

        // ---------- ввод ----------
        InputFrame in;
        in.mouseX = double(io.MousePos.x) * fbs.x;
        in.mouseY = double(fbH) - double(io.MousePos.y) * fbs.y;
        in.mouseDown = io.MouseDown[0];
        in.hovered = hovered;
        in.wheel = double(io.MouseWheel);
        bool changed = input.update(doc, cv, in, dt);

        if (!io.WantTextInput) {
            double dx = 0, dy = 0, sp = 700.0 * dt;
            if (ImGui::IsKeyDown(ImGuiKey_LeftArrow))  dx += sp;
            if (ImGui::IsKeyDown(ImGuiKey_RightArrow)) dx -= sp;
            if (ImGui::IsKeyDown(ImGuiKey_DownArrow))  dy += sp;
            if (ImGui::IsKeyDown(ImGuiKey_UpArrow))    dy -= sp;
            if (dx != 0 || dy != 0) { panByPixels(doc.camera, dx, dy); changed = true; }
            ScreenPt mid{ cv.w * 0.5, cv.h * 0.5 };
            if (ImGui::IsKeyDown(ImGuiKey_Equal) || ImGui::IsKeyDown(ImGuiKey_KeypadAdd))
                input.addScrollAt(dt * 8.0, mid);
            if (ImGui::IsKeyDown(ImGuiKey_Minus) || ImGui::IsKeyDown(ImGuiKey_KeypadSubtract))
                input.addScrollAt(-dt * 8.0, mid);
            if (ImGui::IsKeyPressed(ImGuiKey_R))     act.rebuild = true;
            if (ImGui::IsKeyPressed(ImGuiKey_Space)) toggleMasterPlay(doc);
        }

        // ---------- переключение фрактала: транзакция ----------
        if (act.switchTo >= 0 && size_t(act.switchTo) < defs.size() && size_t(act.switchTo) != curIdx) {
            const FractalDef& nd = defs[size_t(act.switchTo)];
            Document trial = doc;
            applyFractal(trial, nd, ui.exprBuf);
            Shader trialShader, trialProbe;
            if (buildInto(trial, nd, shaderRoot, trialShader, trialProbe, ui)) {
                doc = std::move(trial);
                shader = std::move(trialShader);
                probeShader = std::move(trialProbe);
                curIdx = size_t(act.switchTo);
                def = &defs[curIdx];
                if (def->kind == FractalKind::NewtonExpr) setExprBuf(ui, doc.expression);
                input.resetZoom();
                quality.resetAuto();
                gpuTimer.invalidate();
                roots.reset();              // новый фрактал — новые корни
                forceDiscover = true;
                dirty = true;
                std::printf("фрактал: %s\n", def->id.c_str());
            }
            // при неудаче не меняется НИЧЕГО: ни камера, ни параметры, ни программа
        }

        // ---------- пересборка формулы / перезагрузка тела ----------
        if (act.rebuild) {
            Document trial = doc;
            if (def->kind == FractalKind::NewtonExpr) trial.expression = ui.exprBuf;
            Shader trialShader, trialProbe;
            if (buildInto(trial, *def, shaderRoot, trialShader, trialProbe, ui)) {
                doc = std::move(trial);      // треки переезжают вместе с параметрами
                shader = std::move(trialShader);
                probeShader = std::move(trialProbe);
                gpuTimer.invalidate();
                forceDiscover = true;       // формула сменилась — пересканировать корни
                dirty = true;
            }
        }

        if (act.resetView) {
            doc.camera = Camera{};
            doc.camera.unitsPerPixel = def->defaultUpp;
            input.resetZoom();
            changed = true;
        }
        // if (act.resetRoots) {
        //     roots.reset();
        //     forceDiscover = true;
        //     dirty = true;
        // }
        if (act.paramsChanged) changed = true;

        // ---------- анимация: чистая функция t; quality.touch НЕ зовём ----------
        // Иначе isInteracting() останется true навсегда и полный кадр не нарисуется.
        if (act.animScrubbed) { applyAnimation(doc, doc.anim.time); dirty = true; }
        if (doc.anim.playing) {
            advanceAnimation(doc, dt);
            if (!applyAnimation(doc, doc.anim.time)) doc.anim.playing = false;  // все once доехали
        }

        // ---------- экспорт ----------
        if (act.exportNow) {
            ui.exportError.clear();
            const int ss = 1 << ui.ssIndex;
            const int maxTex = renderer.maxTextureSize();
            const long long ew = (long long)ui.exportW * ss;
            const long long eh = (long long)ui.exportH * ss;
            if (ui.exportW < 1 || ui.exportH < 1) {
                ui.exportError = "размер должен быть >= 1";
            } else if (ew > maxTex || eh > maxTex) {
                ui.exportError = "предел текстуры GPU: " + std::to_string(maxTex) + " px по стороне";
            } else if (ew * eh > kMaxExportPixels) {
                ui.exportError = "слишком большой кадр: лимит 32 Mpx";
            } else {
                renderer.ensureTarget(int(ew), int(eh));
                const float es = float(double(ew) / cv.w);
                FractalUniforms eu = makeUniforms(doc, int(ew), int(eh), es, &roots);
                eu.unitsPerPixel = float(doc.camera.unitsPerPixel / es);  // пиксель ЦЕЛИ
                eu.rootTol = std::max(2e-3f, 0.5f * eu.unitsPerPixel);
                renderer.draw(shader, eu, kTileSide, /*syncTiles=*/true);
                std::vector<uint8_t> px;
                renderer.readPixels(px);
                if (!savePngSupersampled(ui.exportPath, ui.exportW, ui.exportH, ss, px.data()))
                    ui.exportError = "не удалось записать файл";
                gpuTimer.invalidate();
                dirty = true;
            }
        }

        // --- экспорт видео ---
        
                 // --- Video export ---
        if (act.videoStart && ui.videoTimeParam >= 0) {
            videoTimeParam = ui.videoTimeParam;
            videoDuration = ui.videoDuration;
            videoFps = ui.videoFps;
            videoCodec = ui.videoCodec;
            videoCrf = ui.videoCrf;
            videoPath = ui.videoPath;
            
            ui.videoExporting = true;
            videoExportRequested = true;
        }
        
        if (act.videoCancel) {
            videoWriter.close();
            ui.videoExporting = false;
            videoExportRequested = false;
        }
        
        if (videoExportRequested) {
            // Save state
            Document savedDoc = doc;
            Animation savedAnim = doc.anim;
            double savedTime = doc.anim.time;
            
            const int ss = 1 << ui.ssIndex;
            const int ew = ui.exportW * ss;
            const int eh = ui.exportH * ss;
            
            const char* codecStr = videoCodec == 0 ? "libx264" : 
                                   videoCodec == 1 ? "libvpx-vp9" : "png";
            
            if (!videoWriter.open(ew, eh, videoFps, videoPath, videoCrf, codecStr)) {
                ui.exportError = "не удалось запустить ffmpeg";
                videoWriter.close();
                ui.videoExporting = false;
                videoExportRequested = false;
            } else {
                const int totalFrames = int(videoDuration * videoFps);
                const double dt = 1.0 / videoFps;
                
                Param& timeParam = doc.params[videoTimeParam];
                const float minVal = timeParam.minv;
                const float maxVal = timeParam.maxv;
                
                renderer.ensureTarget(ew, eh);
                const float es = float(double(ew) / cv.w);
                
                std::printf("видео: %d кадров, %dx%d ss=%d\n", 
                           totalFrames, ew, eh, ss);
                
                for (int frame = 0; frame < totalFrames; ++frame) {
                    if (act.videoCancel) break;
                    
                    double t = double(frame) * dt;
                    float progress = float(frame) / float(totalFrames);
                    timeParam.re = minVal + progress * (maxVal - minVal);
                    
                    applyAnimation(doc, t);
                    
                    FractalUniforms eu = makeUniforms(doc, ew, eh, es, &roots);
                    eu.unitsPerPixel = float(doc.camera.unitsPerPixel / es);
                    renderer.draw(shader, eu, kTileSide, true);
                    
                    std::vector<uint8_t> px;
                    renderer.readPixels(px);
                    
                    // Supersample if needed
                    std::vector<uint8_t> finalPx;
                    if (ss > 1) {
                        finalPx.resize(size_t(ui.exportW) * ui.exportH * 4);
                        for (int y = 0; y < ui.exportH; ++y) {
                            for (int x = 0; x < ui.exportW; ++x) {
                                float acc[3] = {0.f, 0.f, 0.f};
                                for (int j = 0; j < ss; ++j) {
                                    for (int i = 0; i < ss; ++i) {
                                        int sy = (ui.exportH - 1 - y) * ss + j;
                                        int sx = x * ss + i;
                                        const uint8_t* p = &px[(sy * ew + sx) * 4];
                                        acc[0] += p[0]; acc[1] += p[1]; acc[2] += p[2];
                                    }
                                }
                                uint8_t* d = &finalPx[(size_t(y) * ui.exportW + x) * 4];
                                d[0] = uint8_t(acc[0] / (ss * ss));
                                d[1] = uint8_t(acc[1] / (ss * ss));
                                d[2] = uint8_t(acc[2] / (ss * ss));
                                d[3] = 255;
                            }
                        }
                        videoWriter.writeFrame(finalPx.data(), ui.exportW, ui.exportH);
                    } else {
                        videoWriter.writeFrame(px.data(), ew, eh);
                    }
                    
                    ui.videoProgress = float(frame + 1) / float(totalFrames);
                    
                    ctx.poll();
                    if (ctx.shouldClose()) { act.videoCancel = true; break; }
                }
                
                videoWriter.close();
                
                // Restore state
                doc = savedDoc;
                doc.anim = savedAnim;
                doc.anim.time = savedTime;
                applyAnimation(doc, savedTime);
                
                ui.videoExporting = false;
                videoExportRequested = false;
                dirty = true;
                
                std::printf("видео сохранено: %s (%d кадров)\n", 
                           videoPath.c_str(), totalFrames);
            }
        }

        if (changed) { quality.touch(now); dirty = true; }

        // ---------- интерактивный рендер ----------
        Activity activity = quality.isInteracting(now) ? Activity::Interacting
                          : (doc.anim.playing          ? Activity::Animating
                                                       : Activity::Idle);

        float eff = quality.effectiveScale(now, int(cv.w), int(cv.h), activity);
        if (eff != lastEff) { lastEff = eff; gpuTimer.invalidate(); }

        int tw = std::max(1, int(cv.w * eff));
        int th = std::max(1, int(cv.h * eff));

        // uniforms БЕЗ учёта корней — для проверки «изменились ли входные данные».
        // Проба запускается только когда что-то реально изменилось; иначе idle = 0 GPU.
        FractalUniforms uBase = makeUniforms(doc, tw, th, eff, &roots);
        bool inputsChanged = dirty || !uLastValid ||
                             std::memcmp(&uBase, &uLast, sizeof(uBase)) != 0;

        // --- проба корней: refine каждый redraw, discover раз в 0.25 с или по флагу ---
        if (inputsChanged && def->kind != FractalKind::Escape && roots.ok() && probeShader.valid()) {
            RootProbeInput pp;
            pp.center[0] = float(doc.camera.cx);
            pp.center[1] = float(doc.camera.cy);
            pp.span = float(std::max(cv.w, cv.h) * doc.camera.unitsPerPixel);
            bool empty = roots.aliveCount() == 0;
            if (empty) { pp.center[0] = pp.center[1] = 0.f; pp.span = 8.0f; }  // глубокий зум: ищем у нуля
            pp.maxIter = std::min(1024, doc.maxIter * 2);
            pp.eps = 1e-7f;
            fillParamSlots(doc, pp.p);

            bool doDiscover = forceDiscover || empty || (now - lastDiscover > 0.25);
            roots.update(probeShader, pp, doDiscover);
            if (doDiscover) { lastDiscover = now; forceDiscover = false; }
        }

        // Перечитать uniforms ПОСЛЕ пробы: корни могли переехать, memcmp подхватит.
        FractalUniforms u = makeUniforms(doc, tw, th, eff, &roots);
        bool needDraw = dirty || !uLastValid ||
                        std::memcmp(&u, &uLast, sizeof(u)) != 0;   // паддинга нет, см. static_assert
        if (needDraw) {
            renderer.ensureTarget(tw, th);
            gpuTimer.begin();
            renderer.draw(shader, u, kTileSide, /*syncTiles=*/activity == Activity::Idle);
            gpuTimer.end();
            uLast = u;
            uLastValid = true;
            dirty = false;
        }

        if (activity == Activity::Interacting && eff < quality.baseScale)
            quality.adaptToGpuTime(gpuTimer.takeMs());
        else if (activity == Activity::Animating)
            quality.adaptAnim(gpuTimer.takeMs());

        imgui.prepareRender();
        imgui.finishRender();
        ctx.present();

        presentTimes.push_back(now);
        while (!presentTimes.empty() && now - presentTimes.front() > 1.0)
            presentTimes.pop_front();
        wallFps = presentTimes.size() >= 2
                ? double(presentTimes.size() - 1) / (now - presentTimes.front())
                : 0.0;

        if (now - titleT > 0.2) {
            titleT = now;
            const char* state =
                activity == Activity::Interacting ? "busy" :
                activity == Activity::Animating   ? "anim" :
                needDraw                          ? "idle(render)" : "idle";

            char animBuf[48] = "";
            if (doc.anim.playing)
                std::snprintf(animBuf, sizeof animBuf, " | t=%.2f", doc.anim.time);

            char buf[512];
            std::snprintf(buf, sizeof(buf),
                "%s | z=(%.6g, %.6g) | zoom %.4g | %.2fx | present %.0f fps | gpu %.1f ms | roots %d | %s%s%s",
                def->id.c_str(), input.mouseWorld().x, input.mouseWorld().y,
                baseUpp / doc.camera.unitsPerPixel, eff,
                wallFps, gpuTimer.lastMs(), roots.aliveCount(), state, animBuf,
                atPrecisionLimit(doc.camera) ? " | [LIMIT]" : "");
            glfwSetWindowTitle(ctx.window(), buf);
        }
    }

    imgui.shutdown();
    gpuTimer.shutdown();
    renderer.shutdown();
    ctx.shutdown();
    return 0;
}