#include "render/FractalRegistry.h"
#include "render/Shader.h"
#include <algorithm>
#include <filesystem>
#include <cstdio>

namespace fs = std::filesystem;
static std::vector<FractalDef> g_defs;

void scanFractals(const std::string& shaderRoot) {
    g_defs.clear();
    std::error_code ec;
    fs::path dir = fs::path(shaderRoot) / "bodies";
    for (auto& e : fs::directory_iterator(dir, ec)) {
        if (ec) break;
        if (e.path().extension() != ".glsl") continue;
        FractalDef d;
        d.id       = e.path().stem().string();
        d.title    = d.id;
        d.bodyFile = "bodies/" + e.path().filename().string();
        d.params   = { { "a", 1.0f, 0.1f, 2.0f } };
        g_defs.push_back(d);
    }
    std::sort(g_defs.begin(), g_defs.end(),
              [](const FractalDef& a, const FractalDef& b){ return a.id < b.id; });
    std::printf("формул найдено: %zu\n", g_defs.size());
}

std::vector<FractalDef>& fractalRegistry() { return g_defs; }

std::string buildFragmentSource(const FractalDef& def, const std::string& shaderRoot) {
    std::string src  = loadGlsl(def.fragTemplate, shaderRoot);
    std::string body = readTextFile(shaderRoot + "/" + def.bodyFile);
    const std::string marker = "{{FUNCTION_BODY}}";
    auto pos = src.find(marker);
    if (pos == std::string::npos || body.empty() || src.empty()) {
        std::fprintf(stderr, "не собрался исходник для %s\n", def.id.c_str());
        return {};
    }
    src.replace(pos, marker.size(), body);
    return src;
}