#pragma once
#include <string>
#include <vector>

struct ParamDef { const char* name; float def, minv, maxv; };

struct FractalDef {
    std::string id;                       // имя файла без расширения
    std::string title;
    std::string fragTemplate = "newton.frag";
    std::string bodyFile;                 // "bodies/cos.glsl"
    std::vector<ParamDef> params;
};

void scanFractals(const std::string& shaderRoot);
std::vector<FractalDef>& fractalRegistry();
std::string buildFragmentSource(const FractalDef& def, const std::string& shaderRoot);