// Shader.h
#pragma once
#include <glad/gl.h>
#include <string>
#include <unordered_map>

class Shader {
public:
    ~Shader();
    bool build(const std::string& vsSrc, const std::string& fsSrc);
    bool valid() const { return prog_ != 0; }
    void use() const;
    GLint loc(const char* name) const;
    void set1i(const char*, int) const;
    void set1f(const char*, float) const;
    void set2f(const char*, float, float) const;
private:
    GLuint prog_ = 0;
    mutable std::unordered_map<std::string, GLint> cache_;
};

std::string readTextFile(const std::string& path);
// читает GLSL и рекурсивно раскрывает #include "..." относительно root
std::string loadGlsl(const std::string& relPath, const std::string& root, int depth = 0);