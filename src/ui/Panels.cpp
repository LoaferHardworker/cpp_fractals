#include "ui/Panels.h"
#include "core/View.h"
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
                const CanvasRect& cv) {
    auto& defs = fractalRegistry();

    ImGui::SetNextWindowPos(ImVec2(0, 0), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(360, 0), ImGuiCond_FirstUseEver);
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

    // --- диагностика: ВНЕ зависимости от типа фрактала ---
    if (!ui.compileError.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 110, 110, 255));
        ImGui::TextWrapped("%s", ui.compileError.c_str());
        if (ui.errorPos >= 0) {
            int pad = std::clamp(ui.errorPos, 0, 120);
            ImGui::TextUnformatted((std::string(pad, ' ') + "^").c_str());
        }
        ImGui::PopStyleColor();
    }
    if (!ui.warning.empty())
        ImGui::TextColored(ImVec4(1.f, 0.8f, 0.3f, 1.f), "%s", ui.warning.c_str());

    // --- формула ---
    if (def->kind == FractalKind::NewtonExpr) {
        // Буфер НЕ перезаполняется каждый кадр: иначе поле невозможно очистить.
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
        if (ImGui::CollapsingHeader(p.name.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Indent();
            if (p.kind == ParamKind::Complex) {
                float v[2] = {p.re, p.im};
                if (ImGui::DragFloat2("value", v, 0.005f, p.minv, p.maxv, "%.4f")) {
                    p.re = v[0]; p.im = v[1];
                    act.paramsChanged = true;
                }
                float e[2] = {p.re, p.im};
                // EnterReturnsTrue: клампим на коммите, а не на каждом нажатии клавиши
                if (ImGui::InputFloat2("exact", e, "%.6f",
                                       ImGuiInputTextFlags_EnterReturnsTrue |
                                       ImGuiInputTextFlags_AutoSelectAll)) {
                    p.re = e[0]; p.im = e[1];
                    clampParam(p);
                    act.paramsChanged = true;
                }
            } else {
                if (ImGui::DragFloat("value", &p.re, 0.01f, p.minv, p.maxv, "%.4f"))
                    act.paramsChanged = true;
                float e = p.re;
                if (ImGui::InputFloat("exact", &e, 0.f, 0.f, "%.6f",
                                      ImGuiInputTextFlags_EnterReturnsTrue |
                                      ImGuiInputTextFlags_AutoSelectAll)) {
                    p.re = e;
                    clampParam(p);
                    act.paramsChanged = true;
                }
            }
            float limits[2] = {p.minv, p.maxv};
            if (ImGui::DragFloat2("limits", limits, 0.1f, -1e6f, 1e6f, "%.3f")) {
                if (limits[0] >= limits[1]) limits[1] = limits[0] + 1e-6f;
                p.minv = limits[0]; p.maxv = limits[1];
                clampParam(p);
                act.paramsChanged = true;
            }
            ImGui::Unindent();
        }
        ImGui::PopID();
    }

    // --- качество ---
    ImGui::SeparatorText("quality");
    if (ImGui::SliderInt("max iterations", &doc.maxIter, 16, 1024)) quality.touch(ImGui::GetTime());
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

    ImGui::Text("gpu %.1f ms | auto %.2f | %.0f fps", gpuMs, quality.interactiveScale, fps);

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
        if (ui.lockAspect) ui.exportW = std::max(1, int(std::lround(ui.exportH / std::max(aspect, 1e-9))));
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
    ImGui::TextDisabled("= %lld x %lld px", (long long)ui.exportW * ss, (long long)ui.exportH * ss);
    if (!ui.exportError.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 110, 110, 255));
        ImGui::TextWrapped("%s", ui.exportError.c_str());
        ImGui::PopStyleColor();
    }

    ImGui::End();
}