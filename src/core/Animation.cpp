#include "core/Animation.h"
#include "core/Document.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr double kPi = 3.14159265358979323846;

int components(const Param& p) { return p.kind == ParamKind::Complex ? 2 : 1; }

double unitPhase(double p) { return p - std::floor(p); }

// Нормализованная позиция [0,1] по фазе в циклах.
// AnimWave::Smooth на Loop — это smoothstep по циклу: на стыке циклов есть излом
// скорости (значение непрерывно, производная — нет). Для бесшовного GIF бери PingPong.
double posOf(const AnimTrack& tr, double phase) {
    if (tr.mode == AnimMode::Once) {
        double u = std::clamp(phase, 0.0, 1.0);
        return tr.wave == AnimWave::Smooth ? u * u * (3.0 - 2.0 * u) : u;
    }
    double u = unitPhase(phase);
    if (tr.mode == AnimMode::Loop)
        return tr.wave == AnimWave::Smooth ? u * u * (3.0 - 2.0 * u) : u;
    // PingPong: 0 -> 1 -> 0 за один цикл; smooth = приподнятый косинус, C1-непрерывен всюду
    if (tr.wave == AnimWave::Smooth) return 0.5 - 0.5 * std::cos(2.0 * kPi * u);
    return u < 0.5 ? 2.0 * u : 2.0 - 2.0 * u;
}

// Обратная задача на ВОСХОДЯЩЕЙ ветке. Бисекция работает для любой формы волны.
double phaseForValue(const AnimTrack& tr, double v) {
    double lo = 0.0, hi = (tr.mode == AnimMode::PingPong) ? 0.5 : 1.0;
    for (int i = 0; i < 60; ++i) {
        double mid = 0.5 * (lo + hi);
        if (posOf(tr, mid) < v) lo = mid; else hi = mid;
    }
    return 0.5 * (lo + hi);
}

double normalized(const Param& p, int comp) {
    double range = double(p.maxv) - double(p.minv);
    if (range <= 0.0) return 0.0;
    double val = (comp == 0) ? double(p.re) : double(p.im);
    return std::clamp((val - double(p.minv)) / range, 0.0, 1.0);
}
} // namespace

double trackPeriodSeconds(const AnimTrack& tr) {
    return tr.speed > 1e-6f ? 1.0 / double(tr.speed) : 0.0;
}

void advanceAnimation(Document& doc, double dt) {
    if (!doc.anim.playing) return;
    doc.anim.time += dt * double(doc.anim.speedScale);
}

bool applyAnimation(Document& doc, double t) {
    bool alive = false;
    for (auto& p : doc.params) {
        const double lo = double(p.minv), hi = double(p.maxv);
        for (int c = 0; c < components(p); ++c) {
            AnimTrack& tr = p.anim[c];
            if (!tr.playing) continue;
            double phase = t * double(tr.speed) + tr.offset;
            tr.finished = (tr.mode == AnimMode::Once && phase >= 1.0);
            float val = float(lo + (hi - lo) * posOf(tr, phase));
            if (c == 0) p.re = val; else p.im = val;
            if (!tr.finished) alive = true;
        }
    }
    return alive;
}

bool anyTrackEnabled(const Document& doc) {
    for (const auto& p : doc.params)
        for (int c = 0; c < components(p); ++c)
            if (p.anim[c].playing) return true;
    return false;
}

void reanchorTrack(Document& doc, Param& p, int comp) {
    AnimTrack& tr = p.anim[comp];
    double v = normalized(p, comp);
    if (tr.mode == AnimMode::Loop) v = std::min(v, 1.0 - 1e-9);  // иначе v=1 завернётся в 0
    tr.offset = phaseForValue(tr, v) - doc.anim.time * double(tr.speed);
    tr.finished = false;
}

void startTrack(Document& doc, Param& p, int comp) {
    AnimTrack& tr = p.anim[comp];
    tr.playing = true;
    tr.finished = false;
    if (tr.mode == AnimMode::Once && normalized(p, comp) >= 1.0 - 1e-6)
        tr.offset = -doc.anim.time * double(tr.speed);   // уже в конце — начинаем сначала
    else
        reanchorTrack(doc, p, comp);
}

void startAllTracks(Document& doc) {
    for (auto& p : doc.params)
        for (int c = 0; c < components(p); ++c)
            startTrack(doc, p, c);
    doc.anim.playing = true;
}

void stopAllTracks(Document& doc) {
    for (auto& p : doc.params)
        for (int c = 0; c < components(p); ++c)
            p.anim[c].playing = false;
    doc.anim.playing = false;
}

void restartAnimation(Document& doc) {
    doc.anim.time = 0.0;
    for (auto& p : doc.params)
        for (int c = 0; c < components(p); ++c)
            if (p.anim[c].playing) { p.anim[c].offset = 0.0; p.anim[c].finished = false; }
    applyAnimation(doc, 0.0);
}

void toggleMasterPlay(Document& doc) {
    if (doc.anim.playing) { doc.anim.playing = false; return; }
    if (!anyTrackEnabled(doc)) { startAllTracks(doc); return; }
    bool anyAlive = false;
    for (const auto& p : doc.params)
        for (int c = 0; c < components(p); ++c)
            if (p.anim[c].playing && !p.anim[c].finished) anyAlive = true;
    if (!anyAlive) restartAnimation(doc);      // все once доехали — начинаем заново
    doc.anim.playing = true;
}

void orbitPreset(Document& doc, Param& p) {
    if (p.kind != ParamKind::Complex) return;
    for (int c = 0; c < 2; ++c) {
        AnimTrack& tr = p.anim[c];
        tr.mode = AnimMode::PingPong;
        tr.wave = AnimWave::Smooth;
        tr.speed = 0.10f;
        tr.playing = true;
        tr.finished = false;
        // сдвиг четверть цикла между re и im => окружность/эллипс
        tr.offset = (c == 0 ? 0.0 : 0.25) - doc.anim.time * double(tr.speed);
    }
    doc.anim.playing = true;
}