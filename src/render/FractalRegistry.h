#pragma once
#include <string>
#include <vector>

enum class FractalKind { NewtonFile, NewtonExpr, Escape };

struct ParamDef {
    std::string name;
    float defRe, defIm;
    float minv, maxv;
    bool complex;
};

struct FractalDef {
    std::string id;
    std::string title;
    FractalKind kind = FractalKind::NewtonFile;
    std::string fragTemplate = "newton.frag";
    std::string bodyFile;                 // пусто для NewtonExpr
    std::vector<ParamDef> params;
    double defaultUpp = 3.2 / 800.0;
    int    defaultMaxIter = 256;
};

void scanFractals(const std::string& shaderRoot);
std::vector<FractalDef>& fractalRegistry();
std::string buildFragmentSource(const FractalDef& def, const std::string& shaderRoot,
                                const std::string& exprBody = "");

std::string buildProbeSource(const FractalDef& def, const std::string& shaderRoot,
                             const std::string& exprBody = "");