#include "ui/Panels.h"
#include "core/View.h" 
#include "render/FractalRegistry.h"
#include <imgui.h>
#include <cstdio>
#include <cstring>

void drawPanels(Document& doc, UiState& ui, UiActions& act,
                const FractalDef* def, Quality& quality,
                float gpuMs, float fps, double baseUpp,
                const CanvasRect& cv) {
    auto& defs = fractalRegistry();

    ImGui::SetNextWindowPos(ImVec2(0, 0), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(340, 0), ImGuiCond_FirstUseEver);
    
    // Добавляем флаги явно (хотя по умолчанию они и так есть)
    ImGuiWindowFlags flags = ImGuiWindowFlags_None;
    // ImGuiWindowFlags_NoCollapse = нельзя сворачивать
    // ImGuiWindowFlags_NoMove = нельзя двигать
    // ImGuiWindowFlags_NoResize = нельзя менять размер
    
    ImGui::Begin("Controls", nullptr, flags);

    // --- выбор фрактала ---
    int curIdx = 0;
    for (size_t i = 0; i < defs.size(); ++i)
        if (&defs[i] == def) { curIdx = int(i); break; }

    if (ImGui::BeginCombo("fractal", def->title.c_str())) {
        for (size_t i = 0; i < defs.size(); ++i) {
            bool sel = (int(i) == curIdx);
            if (ImGui::Selectable(defs[i].title.c_str(), sel))
                act.switchTo = int(i);
            if (sel) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }

    // --- формула (только для NewtonExpr) ---
    if (def->kind == FractalKind::NewtonExpr) {
        if (ui.exprBuf[0] == '\0')
            std::strncpy(ui.exprBuf, doc.expression.c_str(), sizeof(ui.exprBuf) - 1);

        if (ImGui::InputText("f(z)", ui.exprBuf, sizeof(ui.exprBuf),
                             ImGuiInputTextFlags_EnterReturnsTrue))
            act.rebuild = true;
        if (ImGui::IsItemEdited()) {
            ui.exprEdited = true;
            ui.lastEdit = ImGui::GetTime();
        }
        if (ImGui::Button("Apply")) act.rebuild = true;

        if (!ui.compileError.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 110, 110, 255));
            ImGui::TextWrapped("%s", ui.compileError.c_str());
            if (ui.errorPos >= 0) {
                std::string pad(ui.errorPos, ' ');
                ImGui::TextUnformatted((pad + "^").c_str());
            }
            ImGui::PopStyleColor();
        }
        if (!ui.warning.empty())
            ImGui::TextColored(ImVec4(1.f, 0.8f, 0.3f, 1.f), "%s", ui.warning.c_str());
    }

    // --- параметры ---
    ImGui::SeparatorText("params");
    for (auto& p : doc.params) {
        // Заголовок параметра
        ImGui::PushID(p.name.c_str());
        
        if (ImGui::CollapsingHeader(p.name.c_str())) {
            ImGui::Indent();
            
            if (p.kind == ParamKind::Complex) {
                // Два float с точным вводом
                float v[2] = {p.re, p.im};
                if (ImGui::DragFloat2("value", v, 0.005f, p.minv, p.maxv, "%.4f")) {
                    p.re = v[0]; p.im = v[1];
                    act.paramsChanged = true;
                }
                // Точный ввод клавиатурой
                if (ImGui::InputFloat2("exact", v)) {
                    p.re = v[0]; p.im = v[1];
                    act.paramsChanged = true;
                }
            } else {
                // Один float
                if (ImGui::DragFloat("value", &p.re, 0.01f, p.minv, p.maxv, "%.4f"))
                    act.paramsChanged = true;
                if (ImGui::InputFloat("exact", &p.re))
                    act.paramsChanged = true;
            }
            
            // Пределы слайдера
            float limits[2] = {p.minv, p.maxv};
            if (ImGui::DragFloat2("limits", limits, 0.1f)) {
                if (limits[0] >= limits[1]) limits[1] = limits[0] + 1e-6f;
                p.minv = limits[0];
                p.maxv = limits[1];
                p.re = std::clamp(p.re, p.minv, p.maxv);
                if (p.kind == ParamKind::Complex)
                    p.im = std::clamp(p.im, p.minv, p.maxv);
                act.paramsChanged = true;
            }
            
            ImGui::Unindent();
        }
        
        ImGui::PopID();
    }

    // --- качество / итерации / раскраска ---
    ImGui::SeparatorText("quality");
    ImGui::SliderInt("max iterations", &doc.maxIter, 16, 1024);
    const char* colorModes[] = {"roots hash", "phase", "psychedelic"};
    ImGui::Combo("coloring", &doc.colorMode, colorModes, 3);

    float bs = quality.baseScale;
    if (ImGui::RadioButton("0.5x", bs == 0.5f)) quality.baseScale = 0.5f;
    ImGui::SameLine();
    if (ImGui::RadioButton("1x", bs == 1.0f)) quality.baseScale = 1.0f;
    ImGui::SameLine();
    if (ImGui::RadioButton("2x", bs == 2.0f)) quality.baseScale = 2.0f;

    ImGui::Text("gpu %.1f ms | auto %.2f | %.0f fps", gpuMs, quality.interactiveScale, fps);

    // --- вид ---
    ImGui::SeparatorText("view");
    ImGui::Text("center (%.8g, %.8g)", doc.camera.cx, doc.camera.cy);
    ImGui::Text("zoom %.4g%s", baseUpp / doc.camera.unitsPerPixel,
                atPrecisionLimit(doc.camera) ? " [LIMIT]" : "");
    if (ImGui::Button("Reset view")) act.resetView = true;

    // --- экспорт ---
    ImGui::SeparatorText("export");
    ImGui::InputInt("width",  &ui.exportW);
    ImGui::InputInt("height", &ui.exportH);
    const char* ssLabels[] = {"1x", "2x", "4x"};
    ImGui::Combo("supersample", &ui.ssIndex, ssLabels, 3);
    ImGui::InputText("file", ui.exportPath, sizeof(ui.exportPath));
        if (ImGui::Button("Match canvas")) {
        double ratio = cv.h / std::max(cv.w, 1.0);
        ui.exportH = std::max(1, int(std::round(ui.exportW * ratio)));
    }
    ImGui::SameLine();
    if (ImGui::Button("Export PNG")) act.exportNow = true;

    ImGui::End();
}