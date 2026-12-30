#pragma once
#include <string>
#include <vector>

struct Camera {
    double cx = 0.0, cy = 0.0;
    double unitsPerPixel = 3.2 / 800.0;   // по вертикали видно ~[-1.6, 1.6]
};

struct Param {
    std::string name;
    float value, minv, maxv;
};

struct Document {
    Camera camera;
    std::string fractalId = "newton_z3";
    std::vector<Param> params;
    // int   maxIter     = 96;
    int   maxIter     = 196;
    float eps         = 1e-8f;
    // float renderScale = 1.0f;   // 0.5 / 1 / 2 — качество vs скорость
    double time       = 0.0;    // задел под анимацию (этап 3.3)

    float* param(const char* name) {
        for (auto& p : params) if (p.name == name) return &p.value;
        return nullptr;
    }
    void bump(const char* name, float delta) {
        for (auto& p : params)
            if (p.name == name) {
                p.value += delta;
                if (p.value < p.minv) p.value = p.minv;
                if (p.value > p.maxv) p.value = p.maxv;
            }
    }
};