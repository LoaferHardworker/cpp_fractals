#pragma once
#include <glad/gl.h>

class GpuTimer {
public:
    bool init();
    void shutdown();

    // Вызывать ПЕРЕД draw call
    void begin();
    // Вызывать ПОСЛЕ draw call
    void end();

    // Возвращает время последнего ЗАВЕРШЁННОГО кадра в миллисекундах.
    // -1.0 = результат ещё не готов (первый кадр или GPU перегружен).
    // Не блокирует.
    float getMs() const;

private:
    GLuint queries_[2] = {0, 0};
    int writeIdx_ = 0;          // индекс запроса, в который пишем сейчас
    bool primed_ = false;       // после первого end() можно читать readIdx
};