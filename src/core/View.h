#pragma once
#include "core/Document.h"
#include <algorithm>
#include <cmath>

inline constexpr double kMaxUnitsPerPixel = 4.0;

// Экранные координаты: пиксели ФРЕЙМБУФЕРА, Y ВВЕРХ (как gl_FragCoord).
struct ScreenPt { double x, y; };

// предел float32: шаг пикселя должен быть заметно больше ulp(center)
inline double minUnitsPerPixel(const Camera& c) {
    double m = std::max({ 1.0, std::abs(c.cx), std::abs(c.cy) });
    return 5e-7 * m;                   // ~4 ulp float32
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

// ЕДИНСТВЕННАЯ точка, где масштаб приводится к допустимому диапазону.
// Вызывать после всех изменений камеры за кадр.
inline void clampCamera(Camera& c) {
    c.unitsPerPixel = std::clamp(c.unitsPerPixel, minUnitsPerPixel(c), kMaxUnitsPerPixel);
}

// только сдвиг, масштаб не трогаем — иначе панорама не 1:1
inline void panByPixels(Camera& c, double dxPix, double dyPix) {
    c.cx -= dxPix * c.unitsPerPixel;
    c.cy -= dyPix * c.unitsPerPixel;
}

// мгновенный зум с якорем (нужен на этапе 3.2 для «центрировать на точке»)
inline void zoomAt(Camera& c, int fbW, int fbH, double sx, double sy, double factor) {
    ScreenPt w = screenToWorld(c, fbW, fbH, sx, sy);
    double upp = std::clamp(c.unitsPerPixel * factor, minUnitsPerPixel(c), kMaxUnitsPerPixel);
    c.unitsPerPixel = upp;
    c.cx = w.x - (sx - 0.5 * fbW) * upp;
    c.cy = w.y - (sy - 0.5 * fbH) * upp;
}