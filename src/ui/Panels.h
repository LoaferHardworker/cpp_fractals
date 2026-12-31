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

    // --- видео ---
    int videoTimeParam = -1;       // индекс в doc.params, -1 = нет
    float videoDuration = 4.0f;    // секунды
    int videoFps = 30;
    int videoCodec = 0;            // 0=H264, 1=VP9, 2=PNG
    int videoCrf = 23;
    char videoPath[256] = "video.mp4";
    bool videoExporting = false;
    float videoProgress = 0.0f;    // 0..
};

struct UiActions {
    int  switchTo = -1;
    bool rebuild = false;
    bool paramsChanged = false;
    bool resetView = false;
    bool exportNow = false;
    bool animScrubbed = false;   // время перемотали вручную — применить без advance

    bool videoStart = false;
    bool videoCancel = false;
};

void drawPanels(Document& doc, UiState& ui, UiActions& act,
                const FractalDef* def, Quality& quality,
                float gpuMs, float fps, double baseUpp,
                const CanvasRect& cv, double now);