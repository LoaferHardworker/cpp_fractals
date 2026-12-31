// Shader.cpp
#include "render/Shader.h"
#include <cstdio>
#include <fstream>
#include <sstream>

std::string readTextFile(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) { std::fprintf(stderr, "не открылся файл: %s\n", path.c_str()); return {}; }
    std::ostringstream ss; ss << f.rdbuf();
    return ss.str();
}

std::string loadGlsl(const std::string& relPath, const std::string& root, int depth) {
    if (depth > 8) { std::fprintf(stderr, "слишком глубокий #include\n"); return {}; }
    std::istringstream in(readTextFile(root + "/" + relPath));
    std::ostringstream out;
    std::string line;
    while (std::getline(in, line)) {
        auto pos = line.find("#include");
        if (pos != std::string::npos) {
            auto q1 = line.find('"', pos);
            auto q2 = (q1 == std::string::npos) ? std::string::npos : line.find('"', q1 + 1);
            if (q1 != std::string::npos && q2 != std::string::npos) {
                std::string inc = line.substr(q1 + 1, q2 - q1 - 1);
                out << "// >>> " << inc << "\n" << loadGlsl(inc, root, depth + 1)
                    << "// <<< " << inc << "\n";
                continue;
            }
        }
        out << line << "\n";
    }
    return out.str();
}

static GLuint compile(GLenum type, const std::string& src, const char* label) {
    GLuint s = glCreateShader(type);
    const char* p = src.c_str();
    glShaderSource(s, 1, &p, nullptr);
    glCompileShader(s);
    GLint ok = GL_FALSE;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        GLint len = 0; glGetShaderiv(s, GL_INFO_LOG_LENGTH, &len);
        std::string log(len > 0 ? len : 1, '\0');
        glGetShaderInfoLog(s, len, nullptr, &log[0]);
        std::fprintf(stderr, "[%s] %s\n", label, log.c_str());
        std::ofstream("failed_shader.glsl") << src;   // строки в логе — про этот файл
        std::fprintf(stderr, "исходник сохранён в failed_shader.glsl\n");
        glDeleteShader(s);
        return 0;
    }
    return s;
}

Shader::~Shader() { if (prog_) glDeleteProgram(prog_); }

bool Shader::build(const std::string& vsSrc, const std::string& fsSrc) {
    GLuint vs = compile(GL_VERTEX_SHADER,   vsSrc, "vert");
    if (!vs) return false;
    GLuint fs = compile(GL_FRAGMENT_SHADER, fsSrc, "frag");
    if (!fs) { glDeleteShader(vs); return false; }

    GLuint p = glCreateProgram();
    glAttachShader(p, vs); glAttachShader(p, fs);
    glLinkProgram(p);
    glDeleteShader(vs); glDeleteShader(fs);

    GLint ok = GL_FALSE; glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        GLint len = 0; glGetProgramiv(p, GL_INFO_LOG_LENGTH, &len);
        std::string log(len > 0 ? len : 1, '\0');
        glGetProgramInfoLog(p, len, nullptr, &log[0]);
        std::fprintf(stderr, "[link] %s\n", log.c_str());
        glDeleteProgram(p);
        return false;                       // старая программа остаётся рабочей
    }
    if (prog_) glDeleteProgram(prog_);
    prog_ = p;
    cache_.clear();
    return true;
}

void Shader::use() const { glUseProgram(prog_); }

GLint Shader::loc(const char* name) const {
    auto it = cache_.find(name);
    if (it != cache_.end()) return it->second;
    GLint l = glGetUniformLocation(prog_, name);
    cache_.emplace(name, l);
    return l;                               // -1 = uniform выкинут оптимизатором, это норма
}
void Shader::set1i(const char* n, int v) const { glUniform1i(loc(n), v); }
void Shader::set1f(const char* n, float v) const { glUniform1f(loc(n), v); }
void Shader::set2f(const char* n, float x, float y) const { glUniform2f(loc(n), x, y); }
void Shader::set2fv(const char* n, int count, const float* v) const { glUniform2fv(loc(n), count, v); }