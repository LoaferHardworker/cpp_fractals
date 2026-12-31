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
    std::string warning;
    std::string exportError;
    int exportW = 1920, exportH = 1080;
    int ssIndex = 0;
    bool lockAspect = true;
    bool exportSizeInit = false;
    char exportPath[512] = "export.png";
    
    // Video export settings
    int videoTimeParam = -1;
    float videoDuration = 4.0f;
    int videoFps = 30;
    int videoCodec = 0;
    int videoCrf = 23;
    char videoPath[256] = "video.mp4";
    bool videoExporting = false;
    float videoProgress = 0.0f;
};

struct UiActions {
    int  switchTo = -1;
    bool rebuild = false;
    bool paramsChanged = false;
    bool resetView = false;
    bool exportNow = false;
    bool animScrubbed = false;
    bool videoStart = false;
    bool videoCancel = false;
};

void drawPanels(Document& doc, UiState& ui, UiActions& act,
                const FractalDef* def, Quality& quality,
                float gpuMs, float fps, double baseUpp,
                const CanvasRect& cv, double now);