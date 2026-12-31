// Shader.h
#pragma once
#include <glad/gl.h>
#include <string>
#include <unordered_map>
#include <utility>

class Shader {
public:
    Shader() = default;
    ~Shader();

    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    Shader(Shader&& o) noexcept : prog_(o.prog_), cache_(std::move(o.cache_)) {
        o.prog_ = 0; o.cache_.clear();
    }
    Shader& operator=(Shader&& o) noexcept {
        if (this != &o) {
            if (prog_) glDeleteProgram(prog_);
            prog_ = o.prog_;
            cache_ = std::move(o.cache_);
            o.prog_ = 0; o.cache_.clear();
        }
        return *this;
    }

    bool build(const std::string& vsSrc, const std::string& fsSrc);
    bool valid() const { return prog_ != 0; }
    void use() const;
    GLint loc(const char* name) const;
    void set1i(const char*, int) const;
    void set1f(const char*, float) const;
    void set2f(const char*, float, float) const;
    void set2fv(const char*, int count, const float*) const;

private:
    GLuint prog_ = 0;
    mutable std::unordered_map<std::string, GLint> cache_;
};

std::string readTextFile(const std::string& path);
std::string loadGlsl(const std::string& relPath, const std::string& root, int depth = 0);