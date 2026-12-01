// Utilitários mínimos de OpenGL: programas de shader e uniformes.
#pragma once

#include <string>
#include <unordered_map>

#include <glad/gl.h>
#include <glm/glm.hpp>

namespace cardiac::gl {

class Program {
 public:
  Program() = default;
  Program(const Program&) = delete;
  Program& operator=(const Program&) = delete;
  ~Program();

  bool build(const char* vertexSrc, const char* fragmentSrc, const char* name);
  void use() const { glUseProgram(id_); }
  GLuint id() const { return id_; }

  void set(const char* n, int v) const { glUniform1i(loc(n), v); }
  void set(const char* n, float v) const { glUniform1f(loc(n), v); }
  void set(const char* n, const glm::vec2& v) const { glUniform2fv(loc(n), 1, &v.x); }
  void set(const char* n, const glm::vec3& v) const { glUniform3fv(loc(n), 1, &v.x); }
  void set(const char* n, const glm::vec4& v) const { glUniform4fv(loc(n), 1, &v.x); }
  void set(const char* n, const glm::mat4& m) const { glUniformMatrix4fv(loc(n), 1, GL_FALSE, &m[0][0]); }
  void setArray(const char* n, const glm::vec3* v, int count) const { glUniform3fv(loc(n), count, &v[0].x); }

 private:
  GLint loc(const char* name) const;
  GLuint id_ = 0;
  mutable std::unordered_map<std::string, GLint> cache_;
};

// Malha na GPU (VAO + VBO + EBO opcional).
struct GpuMesh {
  GLuint vao = 0, vbo = 0, ebo = 0;
  GLsizei indexCount = 0;
  GLsizei vertexCount = 0;
  void release();
};

}  // namespace cardiac::gl
