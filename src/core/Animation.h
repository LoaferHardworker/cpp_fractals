#pragma once

struct Document;
struct Param;

enum class AnimMode { Loop = 0, PingPong = 1, Once = 2 };
enum class AnimWave { Linear = 0, Smooth = 1 };

// Один трек = один скалярный канал параметра (re или im).
struct AnimTrack {
    bool     playing  = false;
    AnimMode mode     = AnimMode::PingPong;
    AnimWave wave     = AnimWave::Smooth;
    float    speed    = 0.20f;   // циклов в секунду АНИМАЦИОННОГО времени
    double   offset   = 0.0;     // фазовый сдвиг в циклах; обеспечивает старт без скачка
    bool     finished = false;   // ВЫЧИСЛЯЕТСЯ из t, не защёлкивается (иначе ломается перемотка назад)
};

struct Animation {
    bool   playing    = false;   // master
    double time       = 0.0;     // анимационные секунды, не wall clock
    float  speedScale = 1.0f;    // влияет только на ход времени, не на фазу => смена без скачка
    double scrubRange = 16.0;    // правая граница ползунка времени
};

void   advanceAnimation(Document& doc, double dt);
bool   applyAnimation(Document& doc, double t);   // true = есть живые (незавершённые) треки
bool   anyTrackEnabled(const Document& doc);

void   startTrack(Document& doc, Param& p, int comp);
void   reanchorTrack(Document& doc, Param& p, int comp);  // сохранить текущее значение при смене mode/wave/speed
void   startAllTracks(Document& doc);
void   stopAllTracks(Document& doc);
void   restartAnimation(Document& doc);
void   toggleMasterPlay(Document& doc);
void   orbitPreset(Document& doc, Param& p);              // комплексный параметр по эллипсу
double trackPeriodSeconds(const AnimTrack& tr);