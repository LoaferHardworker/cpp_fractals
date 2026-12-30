#include "render/GpuTimer.h"
#include <cstdio>

bool GpuTimer::init() {
    glGenQueries(2, queries_);
    ok_ = (queries_[0] != 0 && queries_[1] != 0);
    if (!ok_) std::printf("GpuTimer: glGenQueries не удался\n");
    return ok_;
}

void GpuTimer::shutdown() {
    if (queries_[0]) glDeleteQueries(2, queries_);
    queries_[0] = queries_[1] = 0;
    next_ = 0; last_ = prev_ = -1;
    consumed_ = true; ok_ = false; lastMs_ = -1.0f;
}

void GpuTimer::begin() {
    if (!ok_) return;                         // <-- P0-3: больше нет GL_INVALID_OPERATION
    glBeginQuery(GL_TIME_ELAPSED, queries_[next_]);
}

void GpuTimer::end() {
    if (!ok_) return;
    glEndQuery(GL_TIME_ELAPSED);
    prev_ = last_;                            // предыдущий кадр уходит в чтение
    last_ = next_;
    next_ = 1 - next_;
    consumed_ = false;
}

void GpuTimer::invalidate() {
    prev_ = last_ = -1;
    consumed_ = true;
}

float GpuTimer::takeMs() {
    if (!ok_ || prev_ < 0 || consumed_) return -1.0f;
    GLint avail = 0;
    glGetQueryObjectiv(queries_[prev_], GL_QUERY_RESULT_AVAILABLE, &avail);
    if (!avail) return -1.0f;                 // не ждём — попробуем в следующем кадре
    GLuint64 ns = 0;
    glGetQueryObjectui64v(queries_[prev_], GL_QUERY_RESULT, &ns);
    consumed_ = true;                         // <-- P1-4: один сэмпл применяется один раз

    if (ns == 0) {                            // بعض драйверы врут нулём
        if (++zeroStreak_ >= 3) {
            ok_ = false;
            std::printf("GpuTimer: драйвер возвращает 0, авто-качество отключено\n");
        }
        return -1.0f;
    }
    zeroStreak_ = 0;
    lastMs_ = float(ns) * 1e-6f;
    return lastMs_;
}