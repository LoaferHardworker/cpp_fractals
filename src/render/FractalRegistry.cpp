// FractalRegistry.cpp
#include "render/FractalRegistry.h"
#include "render/Shader.h"
#include <cstdio>

static const char* kNewtonZ3 = R"GLSL(
// f(z) = z^3 - 1,  f'(z) = 3 z^2

vec2 complexCos(vec2 z) {
    float x = z.x;
    float y = z.y;

    return vec2(
        cos(x) * cosh(y),
        -sin(x) * sinh(y)
    );
}

vec4 f_df(vec2 z) {
    vec2 f = complexCos(z);
    vec2 df = complexCos(z + vec2(3.14159265359 / 2.0, 0));
    return vec4(f, df);
}
)GLSL";

static const FractalDef kRegistry[] = {
    { "newton_z3", "Newton: z^3 - 1", "newton.frag", kNewtonZ3,
      { { "a", 1.0f, 0.1f, 2.0f } } },     // a — коэффициент релаксации
};

const FractalDef* findFractal(const std::string& id) {
    for (const auto& d : kRegistry) if (id == d.id) return &d;
    return nullptr;
}

std::string buildFragmentSource(const FractalDef& def, const std::string& shaderRoot) {
    std::string src = loadGlsl(def.fragTemplate, shaderRoot);
    const std::string marker = "{{FUNCTION_BODY}}";
    auto pos = src.find(marker);
    if (pos == std::string::npos) {
        std::fprintf(stderr, "в шаблоне нет маркера %s\n", marker.c_str());
        return {};
    }
    src.replace(pos, marker.size(), def.body);
    return src;
}