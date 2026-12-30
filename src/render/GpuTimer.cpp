#include "render/GpuTimer.h"

bool GpuTimer::init() {
    glGenQueries(2, queries_);
    return queries_[0] != 0 && queries_[1] != 0;
}

void GpuTimer::shutdown() {
    if (queries_[0]) { glDeleteQueries(2, queries_); queries_[0] = queries_[1] = 0; }
    primed_ = false;
}

void GpuTimer::begin() {
    glBeginQuery(GL_TIME_ELAPSED, queries_[writeIdx_]);
}

void GpuTimer::end() {
    glEndQuery(GL_TIME_ELAPSED);
    writeIdx_ = 1 - writeIdx_;
    primed_ = true;
}

float GpuTimer::getMs() const {
    if (!primed_) return -1.0f;
    int readIdx = 1 - writeIdx_;           // читаем предыдущий
    GLint avail = 0;
    glGetQueryObjectiv(queries_[readIdx], GL_QUERY_RESULT_AVAILABLE, &avail);
    if (!avail) return -1.0f;              // GPU ещё не закончил — не ждём
    GLuint64 ns = 0;
    glGetQueryObjectui64v(queries_[readIdx], GL_QUERY_RESULT, &ns);
    return float(ns) * 1e-6f;
}