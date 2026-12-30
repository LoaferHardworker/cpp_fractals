#pragma once
#include "core/Document.h"
#include <algorithm>
#include <cmath>

// предел float32: шаг пикселя должен быть заметно больше ulp(center)
inline double minUnitsPerPixel(const Camera& c) {
    double m = std::max({ 1.0, std::abs(c.cx), std::abs(c.cy) });
    return 5e-7 * m;                   // ~4 ulp float32
    // return 1e-7 * m;                   // если захочется приблизиться несмотря на артефакты
}
inline bool atPrecisionLimit(const Camera& c) {
    return c.unitsPerPixel <= minUnitsPerPixel(c) * 1.001;
}

// Экранные координаты: пиксели ФРЕЙМБУФЕРА, Y ВВЕРХ (как gl_FragCoord).
struct ScreenPt { double x, y; };

inline ScreenPt screenToWorld(const Camera& c, int fbW, int fbH, double sx, double sy) {
    return { c.cx + (sx - 0.5 * fbW) * c.unitsPerPixel,
             c.cy + (sy - 0.5 * fbH) * c.unitsPerPixel };
}

inline ScreenPt worldToScreen(const Camera& c, int fbW, int fbH, double wx, double wy) {
    return { (wx - c.cx) / c.unitsPerPixel + 0.5 * fbW,
             (wy - c.cy) / c.unitsPerPixel + 0.5 * fbH };
}

inline void panByPixels(Camera& c, double dxPix, double dyPix) {
    c.cx -= dxPix * c.unitsPerPixel;   // тянем картинку за курсор => центр едет наоборот
    c.cy -= dyPix * c.unitsPerPixel;

    c.unitsPerPixel = std::max(c.unitsPerPixel, minUnitsPerPixel(c));
}


// зум с якорем: мировая точка под курсором остаётся на месте
inline void zoomAt(Camera& c, int fbW, int fbH, double sx, double sy, double factor) {
    ScreenPt w = screenToWorld(c, fbW, fbH, sx, sy);
    double upp = std::clamp(c.unitsPerPixel * factor, minUnitsPerPixel(c), 4.0);

    c.unitsPerPixel = std::max(c.unitsPerPixel, minUnitsPerPixel(c));
    // c.unitsPerPixel = upp;
    c.cx = w.x - (sx - 0.5 * fbW) * upp;
    c.cy = w.y - (sy - 0.5 * fbH) * upp;
}