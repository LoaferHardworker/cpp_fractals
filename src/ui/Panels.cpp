#include "ui/Panels.h"
#include "core/View.h"
#include "core/Animation.h"
#include "render/FractalRegistry.h"
#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

static void clampParam(Param& p) {
    p.re = std::clamp(p.re, p.minv, p.maxv);
    if (p.kind == ParamKind::Complex) p.im = std::clamp(p.im, p.minv, p.maxv);
}

void drawPanels(Document& doc, UiState& ui, UiActions& act,
                const FractalDef* def, Quality& quality,
                float gpuMs, float fps, double baseUpp,
                const CanvasRect& cv, double now) {
    auto& defs = fractalRegistry();

    // Дефолт экспорта = текущий канвас, иначе аспект 16:9 тихо режет кадр по вертикали.
    if (!ui.exportSizeInit) {
        ui.exportW = std::max(1, int(std::lround(cv.w)));
        ui.exportH = std::max(1, int(std::lround(cv.h)));
        ui.exportSizeInit = true;
    }

    ImGui::SetNextWindowPos(ImVec2(0, 0), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(380, 0), ImGuiCond_FirstUseEver);
    ImGui::Begin("Controls");

    // --- выбор фрактала ---
    int curIdx = 0;
    for (size_t i = 0; i < defs.size(); ++i)
        if (&defs[i] == def) { curIdx = int(i); break; }

    if (ImGui::BeginCombo("fractal", def->title.c_str())) {
        for (size_t i = 0; i < defs.size(); ++i) {
            bool sel = (int(i) == curIdx);
            if (ImGui::Selectable(defs[i].title.c_str(), sel)) act.switchTo = int(i);
            if (sel) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }

    // --- диагностика ---
    if (!ui.compileError.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 110, 110, 255));
        ImGui::TextWrapped("%s", ui.compileError.c_str());
        if (ui.errorPos >= 0) ImGui::TextDisabled("at column %d", ui.errorPos + 1);
        ImGui::PopStyleColor();
    }
    if (!ui.warning.empty())
        ImGui::TextColored(ImVec4(1.f, 0.8f, 0.3f, 1.f), "%s", ui.warning.c_str());

    // --- формула ---
    if (def->kind == FractalKind::NewtonExpr) {
        if (ImGui::InputText("f(z)", ui.exprBuf, sizeof(ui.exprBuf),
                             ImGuiInputTextFlags_EnterReturnsTrue))
            act.rebuild = true;
        ImGui::SameLine();
        if (ImGui::Button("Apply")) act.rebuild = true;
        ImGui::TextDisabled("z, i, pi, e; sin cos tan exp log sqrt pow conj abs re im");
    }

    // --- параметры ---
    ImGui::SeparatorText("params");
    ImGui::TextDisabled("uniform slots %d / %d", doc.slotsUsed(), Document::kMaxSlots);

    for (auto& p : doc.params) {
        ImGui::PushID(p.name.c_str());
        const int ncomp = (p.kind == ParamKind::Complex) ? 2 : 1;
        bool anyPlaying = false;
        for (int c = 0; c < ncomp; ++c) anyPlaying |= p.anim[c].playing;

        // ручное редактирование глушит треки этого параметра — как в Desmos
        auto edited = [&](bool ch) {
            if (!ch) return;
            for (int c = 0; c < ncomp; ++c) p.anim[c].playing = false;
            act.paramsChanged = true;
        };

        if (ImGui::SmallButton(anyPlaying ? "pause" : "play")) {
            if (anyPlaying) {
                for (int c = 0; c < ncomp; ++c) p.anim[c].playing = false;
            } else {
                for (int c = 0; c < ncomp; ++c) startTrack(doc, p, c);
                doc.anim.playing = true;
            }
        }
        ImGui::SameLine();

        if (ImGui::CollapsingHeader(p.name.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Indent();
            if (p.kind == ParamKind::Complex) {
                float v[2] = {p.re, p.im};
                if (ImGui::DragFloat2("value", v, 0.005f, p.minv, p.maxv, "%.4f")) {
                    p.re = v[0]; p.im = v[1]; edited(true);
                }
                float e[2] = {p.re, p.im};
                if (ImGui::InputFloat2("exact", e, "%.6f",
                                       ImGuiInputTextFlags_EnterReturnsTrue |
                                       ImGuiInputTextFlags_AutoSelectAll)) {
                    p.re = e[0]; p.im = e[1]; clampParam(p); edited(true);
                }
            } else {
                if (ImGui::DragFloat("value", &p.re, 0.01f, p.minv, p.maxv, "%.4f"))
                    edited(true);
                float e = p.re;
                if (ImGui::InputFloat("exact", &e, 0.f, 0.f, "%.6f",
                                      ImGuiInputTextFlags_EnterReturnsTrue |
                                      ImGuiInputTextFlags_AutoSelectAll)) {
                    p.re = e; clampParam(p); edited(true);
                }
            }

            float limits[2] = {p.minv, p.maxv};
            if (ImGui::DragFloat2("limits", limits, 0.1f, -1e6f, 1e6f, "%.3f")) {
                if (limits[0] >= limits[1]) limits[1] = limits[0] + 1e-6f;
                p.minv = limits[0]; p.maxv = limits[1];
                clampParam(p);
                // диапазон изменился — сохраняем текущее значение, чтобы не было скачка
                for (int c = 0; c < ncomp; ++c)
                    if (p.anim[c].playing) reanchorTrack(doc, p, c);
                act.paramsChanged = true;
            }

            if (ImGui::TreeNode("animation")) {
                for (int c = 0; c < ncomp; ++c) {
                    AnimTrack& tr = p.anim[c];
                    ImGui::PushID(c);
                    if (ncomp == 2) ImGui::TextDisabled(c == 0 ? "re" : "im");

                    if (ImGui::SmallButton(tr.playing ? "stop" : "run")) {
                        if (tr.playing) tr.playing = false;
                        else { startTrack(doc, p, c); doc.anim.playing = true; }
                    }
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(110);
                    int mode = int(tr.mode);
                    if (ImGui::Combo("mode", &mode, "loop\0ping-pong\0once\0")) {
                        tr.mode = AnimMode(mode);
                        reanchorTrack(doc, p, c);
                    }
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(80);
                    int wave = int(tr.wave);
                    if (ImGui::Combo("wave", &wave, "linear\0smooth\0")) {
                        tr.wave = AnimWave(wave);
                        reanchorTrack(doc, p, c);
                    }
                    ImGui::SetNextItemWidth(160);
                    if (ImGui::DragFloat("speed", &tr.speed, 0.005f, 0.01f, 8.0f, "%.3f cyc/s")) {
                        tr.speed = std::max(tr.speed, 0.01f);
                        reanchorTrack(doc, p, c);
                    }
                    ImGui::SameLine();
                    ImGui::TextDisabled("%.1f s/cycle%s", trackPeriodSeconds(tr),
                                        (tr.mode == AnimMode::Once && tr.finished) ? "  done" : "");
                    ImGui::PopID();
                    if (c + 1 < ncomp) ImGui::Separator();
                }
                if (p.kind == ParamKind::Complex && ImGui::Button("orbit preset"))
                    orbitPreset(doc, p);
                ImGui::TreePop();
            }
            ImGui::Unindent();
        }
        ImGui::PopID();
    }

    // --- транспорт анимации ---
    ImGui::SeparatorText("animation");
    if (ImGui::Button(doc.anim.playing ? "Pause [space]" : "Play [space]")) toggleMasterPlay(doc);
    ImGui::SameLine();
    if (ImGui::Button("Restart")) { restartAnimation(doc); act.animScrubbed = true; }
    ImGui::SameLine();
    if (ImGui::Button("All"))  startAllTracks(doc);
    ImGui::SameLine();
    if (ImGui::Button("None")) stopAllTracks(doc);

    ImGui::SetNextItemWidth(170);
    ImGui::SliderFloat("speed scale", &doc.anim.speedScale, 0.05f, 4.0f, "%.2fx",
                       ImGuiSliderFlags_Logarithmic);

    double t = doc.anim.time, lo = 0.0, hi = doc.anim.scrubRange;
    ImGui::SetNextItemWidth(210);
    if (ImGui::SliderScalar("time", ImGuiDataType_Double, &t, &lo, &hi, "%.2f s")) {
        doc.anim.time = t;
        act.animScrubbed = true;
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("x2 range")) doc.anim.scrubRange *= 2.0;
    ImGui::TextDisabled("t = %.3f animation seconds", doc.anim.time);

    // --- качество ---
    ImGui::SeparatorText("quality");
    if (ImGui::SliderInt("max iterations", &doc.maxIter, 16, 1024)) quality.touch(now);
    const char* colorModes[] = {"roots hash", "phase", "psychedelic"};
    ImGui::Combo("coloring", &doc.colorMode, colorModes, 3);

    float bs = quality.baseScale;
    bool q = false;
    if (ImGui::RadioButton("0.5x", bs == 0.5f)) { quality.baseScale = 0.5f; q = true; }
    ImGui::SameLine();
    if (ImGui::RadioButton("1x", bs == 1.0f))   { quality.baseScale = 1.0f; q = true; }
    ImGui::SameLine();
    if (ImGui::RadioButton("2x", bs == 2.0f))   { quality.baseScale = 2.0f; q = true; }
    if (q) quality.resetAuto();

    ImGui::SetNextItemWidth(170);
    ImGui::SliderFloat("anim target", &quality.animTargetMs, 8.0f, 60.0f, "%.0f ms/frame");
    ImGui::Text("gpu %.1f ms | inter %.2f | anim %.2f | %.0f fps",
                gpuMs, quality.interactiveScale, quality.animScale, fps);

    // --- вид ---
    ImGui::SeparatorText("view");
    ImGui::Text("center (%.8g, %.8g)", doc.camera.cx, doc.camera.cy);
    ImGui::Text("zoom %.4g%s", baseUpp / doc.camera.unitsPerPixel,
                atPrecisionLimit(doc.camera) ? " [LIMIT]" : "");
    if (ImGui::Button("Reset view")) act.resetView = true;

    // --- экспорт ---
    ImGui::SeparatorText("export");
    const double aspect = cv.h / std::max(cv.w, 1.0);
    if (ImGui::InputInt("width", &ui.exportW)) {
        ui.exportW = std::clamp(ui.exportW, 1, 16384);
        if (ui.lockAspect) ui.exportH = std::max(1, int(std::lround(ui.exportW * aspect)));
    }
    if (ImGui::InputInt("height", &ui.exportH)) {
        ui.exportH = std::clamp(ui.exportH, 1, 16384);
        if (ui.lockAspect)
            ui.exportW = std::max(1, int(std::lround(ui.exportH / std::max(aspect, 1e-9))));
    }
    ImGui::Checkbox("lock aspect to canvas", &ui.lockAspect);
    const char* ssLabels[] = {"1x", "2x", "4x"};
    ImGui::Combo("supersample", &ui.ssIndex, ssLabels, 3);
    ImGui::InputText("file", ui.exportPath, sizeof(ui.exportPath));

    if (ImGui::Button("Match canvas")) {
        ui.exportW = std::max(1, int(std::lround(cv.w)));
        ui.exportH = std::max(1, int(std::lround(cv.h)));
    }
    ImGui::SameLine();
    if (ImGui::Button("Export PNG")) act.exportNow = true;

    const int ss = 1 << ui.ssIndex;
    const double upp = doc.camera.unitsPerPixel;
    const double worldW = cv.w * upp;                       // горизонтальный охват всегда экранный
    const double worldH = ui.exportW > 0
                        ? worldW * double(ui.exportH) / double(ui.exportW) : 0.0;
    const double screenH = cv.h * upp;
    ImGui::TextDisabled("= %lld x %lld px | world %.4g x %.4g",
                        (long long)ui.exportW * ss, (long long)ui.exportH * ss, worldW, worldH);
    if (screenH > 0.0 && std::abs(worldH - screenH) > 0.01 * screenH)
        ImGui::TextColored(ImVec4(1.f, 0.8f, 0.3f, 1.f),
                           "aspect differs from canvas (screen height %.4g)", screenH);

    if (!ui.exportError.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 110, 110, 255));
        ImGui::TextWrapped("%s", ui.exportError.c_str());
        ImGui::PopStyleColor();
    }

    ImGui::End();

        // --- экспорт видео ---
    ImGui::SeparatorText("export video");
    
    if (doc.params.empty()) {
        ImGui::TextDisabled("нет параметров для анимации");
    } else {
        ImGui::TextDisabled("параметр времени:");
        
        // Комбо с именами параметров
        std::vector<const char*> names;
        names.push_back("(none)");
        for (const auto& p : doc.params) names.push_back(p.name.c_str());
        
        int selected = ui.videoTimeParam + 1;  // +1 из-за "(none)"
        if (ImGui::Combo("time param", &selected, names.data(), names.size())) {
            ui.videoTimeParam = selected - 1;
        }
        
        if (ui.videoTimeParam >= 0) {
            const Param& p = doc.params[ui.videoTimeParam];
            ImGui::TextDisabled("%.3f → %.3f", p.minv, p.maxv);
        }
        
        ImGui::SliderFloat("duration (s)", &ui.videoDuration, 0.5f, 60.0f, "%.1f");
        ImGui::SliderInt("fps", &ui.videoFps, 24, 60);
        
        const char* codecs[] = {"H.264 (MP4)", "VP9 (WebM)", "PNG sequence"};
        ImGui::Combo("codec", &ui.videoCodec, codecs, 3);
        
        if (ui.videoCodec != 2) {  // не PNG
            ImGui::SliderInt("CRF (quality)", &ui.videoCrf, 0, 51);
            ImGui::SameLine();
            ImGui::TextDisabled(ui.videoCrf < 18 ? "(lossless)" : 
                               ui.videoCrf > 28 ? "(low)" : "");
        }
        
        ImGui::InputText("output", ui.videoPath, sizeof(ui.videoPath));
        
        const int totalFrames = int(ui.videoDuration * ui.videoFps);
        ImGui::TextDisabled("= %d frames", totalFrames);
        
        if (!ui.videoExporting) {
            if (ImGui::Button("Export Video") && ui.videoTimeParam >= 0) {
                act.videoStart = true;
            }
        } else {
            ImGui::ProgressBar(ui.videoProgress);
            if (ImGui::Button("Cancel")) act.videoCancel = true;
        }
    }
}