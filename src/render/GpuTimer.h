#pragma once
#include <glad/gl.h>

class GpuTimer {
public:
    bool init();
    void shutdown();
    bool ok() const { return ok_; }

    void begin();                 // no-op, если !ok_
    void end();

    // Время кадра N-1 в мс; -1 если не готово/уже забрано/таймер выключен.
    // Не блокирует. Каждый сэмпл выдаётся ровно один раз.
    float takeMs();

    // Выбросить накопленные сэмплы (сменился масштаб/формула/размер цели).
    void invalidate();

    float lastMs() const { return lastMs_; }   // для HUD, без потребления

private:
    GLuint queries_[2] = {0, 0};
    int  next_ = 0;               // слот для следующей записи
    int  last_ = -1;              // записан в последнем кадре
    int  prev_ = -1;              // записан кадром раньше — его и читаем
    bool consumed_ = true;
    bool ok_ = false;
    int  zeroStreak_ = 0;
    float lastMs_ = -1.0f;
};