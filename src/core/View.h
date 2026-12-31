#pragma once
#include "core/Document.h"
#include <algorithm>
#include <cmath>

struct ScreenPt { double x, y; };

struct CanvasRect { double x = 0, y = 0, w = 1, h = 1; };   // fb-пиксели, Y вверх

struct InputFrame {
    double mouseX = 0, mouseY = 0;
    bool   mouseDown = false;
    bool   hovered = false;
    double wheel = 0;
};

// Относительный предел float32 + абсолютный пол.
// Пол 1e-15 нужен не из-за представления (у нуля относительная точность сохраняется),
// а из-за самой функции: при |z| < ~6e-16 у z^3-1 величина |f'| = 3|z|^2 падает ниже
// порога singular в шейдере, и весь экран становится чёрным без объяснений.
inline double minUnitsPerPixel(const Camera& c) {
    double m = std::max(std::abs(c.cx), std::abs(c.cy));
    return std::max(5e-7 * m, 1e-15);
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