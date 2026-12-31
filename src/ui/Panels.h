#pragma once
#include "core/Document.h"
#include "app/Quality.h"
#include "core/View.h"
#include <string>

struct FractalDef;

struct UiState {
    char exprBuf[1024] = {};
    std::string compileError;
    int errorPos = -1;
    std::string warning;         // предупреждения компиляции (неголоморфность)
    std::string exportError;     // отдельное поле: не затирает warning
    int exportW = 1920, exportH = 1080;
    int ssIndex = 0;             // 0=1x, 1=2x, 2=4x
    bool lockAspect = true;
    bool exportSizeInit = false; // первый кадр подставляет размер канваса
    char exportPath[512] = "export.png";
};

struct UiActions {
    int  switchTo = -1;
    bool rebuild = false;
    bool paramsChanged = false;
    bool resetView = false;
    bool exportNow = false;
    bool animScrubbed = false;   // время перемотали вручную — применить без advance
};

void drawPanels(Document& doc, UiState& ui, UiActions& act,
                const FractalDef* def, Quality& quality,
                float gpuMs, float fps, double baseUpp,
                const CanvasRect& cv, double now);