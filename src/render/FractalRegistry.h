// FractalRegistry.h
#pragma once
#include <string>
#include <vector>

struct ParamDef { const char* name; float def, minv, maxv; };

struct FractalDef {
    const char* id;
    const char* title;
    const char* fragTemplate;          // файл в shaders/
    const char* body;                  // GLSL, встаёт на место {{FUNCTION_BODY}}
    std::vector<ParamDef> params;
};

const FractalDef* findFractal(const std::string& id);
std::string buildFragmentSource(const FractalDef& def, const std::string& shaderRoot);