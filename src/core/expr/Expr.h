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
    std::string glsl;
    std::string error;
    int errorPos = -1;
    std::vector<std::string> newVars;      // новые имена для создания
    std::vector<std::string> usedVars;     // ВСЕ имена, встреченные в формуле
    bool nonHolomorphic = false;
};

// syms пополняется неизвестными именами; слоты выделяются последовательно
Result compileNewton(const std::string& text, Symbols& syms, int maxSlots = 16);

} // namespace expr