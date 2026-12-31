#pragma once
#include "core/Animation.h"
#include <algorithm>
#include <string>
#include <vector>

enum class ParamKind { Real, Complex };

struct Param {
    std::string name;
    ParamKind kind = ParamKind::Real;
    float re = 0.f, im = 0.f;
    float minv = -2.f, maxv = 2.f;
    int  slot = -1;
    bool reserved = false;      // не удаляется при чистке неиспользуемых (relaxation)
    AnimTrack anim[2];          // [0]=re, [1]=im; для Real второй не используется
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
    int   colorMode = 0;
    Animation anim;             // заменило прежнее поле time

    static constexpr int kMaxSlots = 16;

    Param* find(const std::string& n) {
        for (auto& p : params) if (p.name == n) return &p;
        return nullptr;
    }
    const Param* find(const std::string& n) const {
        for (const auto& p : params) if (p.name == n) return &p;
        return nullptr;
    }

    // Единственная точка перенумерации. Вызывать ТОЛЬКО до финального codegen.
    void assignSlots() {
        int s = 0;
        for (auto& p : params) { p.slot = s; s += (p.kind == ParamKind::Complex ? 2 : 1); }
    }
    int slotsUsed() const {
        int s = 0;
        for (const auto& p : params)
            s = std::max(s, p.slot + (p.kind == ParamKind::Complex ? 2 : 1));
        return s;
    }
    // makeUniforms молча丢掉 лишнее — лучше поймать это до сборки шейдера.
    bool slotsOverflow() const { return slotsUsed() > kMaxSlots; }
};