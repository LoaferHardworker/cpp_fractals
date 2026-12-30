#pragma once
#include <map>
#include <string>
#include <vector>

namespace expr {

struct Symbol {
    int slot = 0;
    bool complex = false;
};

using Symbols = std::map<std::string, Symbol>;

struct Result {
    bool ok = false;
    std::string glsl;                     // готовое тело f_df(vec2 z) -> vec4
    std::string error;
    int errorPos = -1;                    // позиция в исходной строке
    std::vector<std::string> newVars;     // имена, под которые надо создать параметры
    bool nonHolomorphic = false;          // abs/conj/re/im использованы
};

// syms пополняется неизвестными именами; слоты выделяются последовательно
Result compileNewton(const std::string& text, Symbols& syms, int maxSlots = 16);

} // namespace expr