#pragma once
#include "core/Document.h"
#include <algorithm>
#include <cmath>

struct ScreenPt { double x, y; };

struct CanvasRect {
    double x = 0, y = 0, w = 1, h = 1;   // пиксели фреймбуфера, Y вверх
};

struct InputFrame {
    double mouseX = 0, mouseY = 0;        // fb-пиксели, Y вверх
    bool   mouseDown = false;
    bool   hovered = false;               // курсор над канвасом
    double wheel = 0;
};

inline double minUnitsPerPixel(const Camera& c) {
    double m = std::max({ std::abs(c.cx), std::abs(c.cy), 1e-30 });
    return 5e-7 * m;
}

inline bool atPrecisionLimit(const Camera& c) {
    return c.unitsPerPixel <= minUnitsPerPixel(c) * 1.001;
}

inline ScreenPt screenToWorld(const Camera& c, int fbW, int fbH, double sx, double sy) {
    return { c.cx + (sx - 0.5 * fbW) * c.unitsPerPixel,
             c.cy + (sy - 0.5 * fbH) * c.unitsPerPixel };
}

inline ScreenPt worldToScreen(const Camera& c, int fbW, int fbH, double wx, double wy) {
    return { (wx - c.cx) / c.unitsPerPixel + 0.5 * fbW,
             (wy - c.cy) / c.unitsPerPixel + 0.5 * fbH };
}

inline void panByPixels(Camera& c, double dxPix, double dyPix) {
    c.cx -= dxPix * c.unitsPerPixel;
    c.cy -= dyPix * c.unitsPerPixel;
}

inline void zoomAt(Camera& c, int fbW, int fbH, double sx, double sy, double factor) {
    ScreenPt w = screenToWorld(c, fbW, fbH, sx, sy);
    double upp = std::clamp(c.unitsPerPixel * factor, minUnitsPerPixel(c), 4.0);
    c.unitsPerPixel = upp;
    c.cx = w.x - (sx - 0.5 * fbW) * upp;
    c.cy = w.y - (sy - 0.5 * fbH) * upp;
}