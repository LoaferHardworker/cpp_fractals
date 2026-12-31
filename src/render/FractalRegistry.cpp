#include "render/FractalRegistry.h"
#include "render/Shader.h"
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <sstream>

namespace fs = std::filesystem;
static std::vector<FractalDef> g_defs;

static const ParamDef kRelaxation{"relaxation", 1.0f, 0.f, 0.1f, 2.0f, false};

static std::vector<ParamDef> parseParams(const std::string& body) {
    std::vector<ParamDef> out;
    std::istringstream in(body);
    std::string line;
    while (std::getline(in, line)) {
        auto pos = line.find("@param");
        if (pos == std::string::npos) continue;
        std::istringstream ls(line.substr(pos + 6));
        std::vector<std::string> t; std::string s;
        while (ls >> s) t.push_back(s);
        if (t.size() < 4) continue;
        bool cx = (t.back() == "complex");
        ParamDef d{};
        d.name = t[0];
        try {
            if (cx && t.size() == 6) {
                d.defRe = std::stof(t[1]); d.defIm = std::stof(t[2]);
                d.minv  = std::stof(t[3]); d.maxv  = std::stof(t[4]);
                d.complex = true;
            } else if (!cx && t.size() == 4) {
                d.defRe = std::stof(t[1]); d.defIm = 0.f;
                d.minv  = std::stof(t[2]); d.maxv  = std::stof(t[3]);
            } else continue;
        } catch (...) { continue; }
        if (d.minv >= d.maxv) { d.minv = -2.f; d.maxv = 2.f; }
        out.push_back(d);
    }
    return out;
}

static void pushUnique(std::vector<ParamDef>& v, const ParamDef& p) {
    for (const auto& e : v) if (e.name == p.name) return;
    v.push_back(p);
}

void scanFractals(const std::string& shaderRoot) {
    g_defs.clear();

    FractalDef newtonExpr;
    newtonExpr.id = "newton_expr";
    newtonExpr.title = "Newton (formula)";
    newtonExpr.kind = FractalKind::NewtonExpr;
    newtonExpr.fragTemplate = "newton.frag";
    newtonExpr.params = { kRelaxation };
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

    std::error_code ec;
    fs::path dir = fs::path(shaderRoot) / "bodies";
    if (fs::exists(dir)) {
        for (auto& e : fs::directory_iterator(dir, ec)) {
            if (ec) break;
            if (e.path().extension() != ".glsl") continue;
            std::string stem = e.path().stem().string();
            if (stem == "julia" || stem == "mandelbrot") continue;
            std::string body = readTextFile(e.path().string());
            if (body.empty()) continue;
            FractalDef d;
            d.id = stem;
            d.title = "Newton: " + stem;
            d.kind = FractalKind::NewtonFile;
            d.fragTemplate = "newton.frag";
            d.bodyFile = "bodies/" + e.path().filename().string();
            // ЕДИНОЕ соглашение для всех ньютоновских тел: u_p[0] = relaxation,
            // пользовательские @param начинаются с u_p[1]. farForward читает u_p[0].
            d.params.push_back(kRelaxation);
            for (const auto& pd : parseParams(body)) pushUnique(d.params, pd);
            g_defs.push_back(d);
        }
    }

    auto rank = [](const FractalDef& d) {
        if (d.id == "newton_expr") return 0;
        if (d.id == "julia")       return 1;
        if (d.id == "mandelbrot")  return 2;
        return 3;
    };
    std::sort(g_defs.begin(), g_defs.end(), [&](const FractalDef& a, const FractalDef& b) {
        int ra = rank(a), rb = rank(b);
        return ra != rb ? ra < rb : a.id < b.id;
    });
    std::printf("фракталов: %zu\n", g_defs.size());
}

std::vector<FractalDef>& fractalRegistry() { return g_defs; }

std::string buildFragmentSource(const FractalDef& def, const std::string& shaderRoot,
                                const std::string& exprBody) {
    std::string src = loadGlsl(def.fragTemplate, shaderRoot);
    std::string body = (def.kind == FractalKind::NewtonExpr)
                     ? exprBody
                     : readTextFile(shaderRoot + "/" + def.bodyFile);

    const std::string marker = "{{FUNCTION_BODY}}";
    auto pos = src.find(marker);
    if (pos == std::string::npos || body.empty() || src.empty()) {
        std::fprintf(stderr, "не собрался исходник для %s\n", def.id.c_str());
        return {};
    }
    src.replace(pos, marker.size(), body);
    return src;
}

std::string buildProbeSource(const FractalDef& def, const std::string& shaderRoot,
                             const std::string& exprBody) {
    if (def.kind == FractalKind::Escape) return {};   // у escape нет корней
    FractalDef probe = def;
    probe.fragTemplate = "roots.frag";
    return buildFragmentSource(probe, shaderRoot, exprBody);
}