#pragma once
#include <algorithm>
#include <string>
#include <vector>

enum class ParamKind { Real, Complex };

struct Param {
    std::string name;
    ParamKind kind = ParamKind::Real;
    float re = 0.f, im = 0.f;
    float minv = -2.f, maxv = 2.f;
    int slot = -1;
    bool reserved = false;
};

struct Camera {
    double cx = 0.0, cy = 0.0;
    double unitsPerPixel = 3.2 / 800.0;
};

struct Document {
    Camera camera;
    std::string fractalId = "newton_expr";
    std::string expression = "z^3 - 1";
    std::vector<Param> params;
    int   maxIter   = 256;
    float eps       = 5e-7f;
    int   colorMode = 0;            // 0 roots-hash, 1 phase, 2 psychedelic
    double time     = 0.0;          // этап 3.3

    static constexpr int kMaxSlots = 16;

    Param* find(const std::string& n) {
        for (auto& p : params) if (p.name == n) return &p;
        return nullptr;
    }
    const Param* find(const std::string& n) const {
        for (const auto& p : params) if (p.name == n) return &p;
        return nullptr;
    }

    void assignSlots() {
        int s = 0;
        for (auto& p : params) {
            p.slot = s;
            s += (p.kind == ParamKind::Complex ? 2 : 1);
        }
    }

    Param& ensure(const std::string& n, ParamKind k = ParamKind::Real) {
        if (auto* p = find(n)) return *p;
        Param p;
        p.name = n;
        p.kind = k;
        p.re = (k == ParamKind::Complex ? -0.8f : 1.0f);
        p.im = 0.156f;
        p.minv = -2.f; p.maxv = 2.f;
        params.push_back(p);
        assignSlots();
        return params.back();
    }

    void bump(const char* n, float d) {
        if (auto* p = find(n))
            p->re = std::clamp(p->re + d, p->minv, p->maxv);
    }
};