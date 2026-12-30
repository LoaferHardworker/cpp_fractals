#include "render/FractalRegistry.h"
#include "render/Shader.h"
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;
static std::vector<FractalDef> g_defs;

static std::vector<ParamDef> parseParams(const std::string& body) {
    std::vector<ParamDef> out;
    std::istringstream in(body);
    std::string line;
    while (std::getline(in, line)) {
        auto pos = line.find("// @param");
        if (pos == std::string::npos) continue;
        std::istringstream ls(line.substr(pos + 9));
        std::string name;
        float defR = 1.f, minv = -2.f, maxv = 2.f;
        bool cmplx = false;
        ls >> name >> defR >> minv >> maxv;
        std::string tag;
        if (ls >> tag && tag == "complex") cmplx = true;
        if (!name.empty())
            out.push_back({name.c_str(), defR, 0.f, minv, maxv, cmplx});
    }
    return out;
}

void scanFractals(const std::string& shaderRoot) {
    g_defs.clear();

    // Встроенные записи
    FractalDef newtonExpr;
    newtonExpr.id = "newton_expr";
    newtonExpr.title = "Newton (formula)";
    newtonExpr.kind = FractalKind::NewtonExpr;
    newtonExpr.fragTemplate = "newton.frag";
    newtonExpr.params = {{"relaxation", 1.0f, 0.f, 0.1f, 2.0f, false}};  // relax всегда на слоте 0
    newtonExpr.defaultUpp = 3.2 / 800.0;
    newtonExpr.defaultMaxIter = 256;
    g_defs.push_back(newtonExpr);

    FractalDef julia;
    julia.id = "julia"; julia.title = "Julia z^2+c";
    julia.kind = FractalKind::Escape; julia.fragTemplate = "escape.frag";
    julia.bodyFile = "bodies/julia.glsl";
    julia.params = {{"c", -0.8f, 0.156f, -2.f, 2.f, true}};
    julia.defaultUpp = 4.0 / 800.0; julia.defaultMaxIter = 512;
    g_defs.push_back(julia);

    FractalDef mand;
    mand.id = "mandelbrot"; mand.title = "Mandelbrot";
    mand.kind = FractalKind::Escape; mand.fragTemplate = "escape.frag";
    mand.bodyFile = "bodies/mandelbrot.glsl";
    mand.defaultUpp = 3.5 / 800.0; mand.defaultMaxIter = 512;
    g_defs.push_back(mand);

    // Сканирование bodies/*.glsl → только ньютоновские файлы
    std::error_code ec;
    fs::path dir = fs::path(shaderRoot) / "bodies";
    if (fs::exists(dir)) {
        for (auto& e : fs::directory_iterator(dir, ec)) {
            if (ec) break;
            if (e.path().extension() != ".glsl") continue;
            std::string stem = e.path().stem().string();
            if (stem == "julia" || stem == "mandelbrot") continue;  // уже добавлены
            std::string body = readTextFile(e.path().string());
            FractalDef d;
            d.id = stem;
            d.title = "Newton: " + stem;
            d.kind = FractalKind::NewtonFile;
            d.fragTemplate = "newton.frag";
            d.bodyFile = "bodies/" + e.path().filename().string();
            d.params = parseParams(body);
            if (d.params.empty()) d.params = {{"a", 1.0f, 0.f, 0.1f, 2.0f, false}};
            g_defs.push_back(d);
        }
    }

    std::sort(g_defs.begin(), g_defs.end(),
              [](const FractalDef& a, const FractalDef& b) { return a.id < b.id; });
    std::printf("фракталов: %zu\n", g_defs.size());
}

std::vector<FractalDef>& fractalRegistry() { return g_defs; }

std::string buildFragmentSource(const FractalDef& def, const std::string& shaderRoot,
                                const std::string& exprBody) {
    std::string src = loadGlsl(def.fragTemplate, shaderRoot);
    std::string body;
    if (def.kind == FractalKind::NewtonExpr) {
        body = exprBody;
    } else {
        body = readTextFile(shaderRoot + "/" + def.bodyFile);
    }

    const std::string marker = "{{FUNCTION_BODY}}";
    auto pos = src.find(marker);
    if (pos == std::string::npos || body.empty() || src.empty()) {
        std::fprintf(stderr, "не собрался исходник для %s\n", def.id.c_str());
        return {};
    }
    src.replace(pos, marker.size(), body);
    return src;
}