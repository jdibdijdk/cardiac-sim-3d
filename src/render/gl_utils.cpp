#include "render/gl_utils.hpp"

#include <cstdio>
#include <vector>

namespace cardiac::gl {

namespace {
GLuint compile(GLenum type, const char* src, const char* name) {
  const GLuint s = glCreateShader(type);
  glShaderSource(s, 1, &src, nullptr);
  glCompileShader(s);
  GLint ok = 0;
  glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    GLint len = 0;
    glGetShaderiv(s, GL_INFO_LOG_LENGTH, &len);
    std::vector<char> log(static_cast<std::size_t>(std::max(len, 1)));
    glGetShaderInfoLog(s, len, nullptr, log.data());
    std::fprintf(stderr, "[shader %s] erro de compilação (%s):\n%s\n", name,
                 type == GL_VERTEX_SHADER ? "vertex" : "fragment", log.data());
    glDeleteShader(s);
    return 0;
  }
  return s;
}
}  // namespace

Program::~Program() {
  if (id_) glDeleteProgram(id_);
}

bool Program::build(const char* vs, const char* fs, const char* name) {
  const GLuint v = compile(GL_VERTEX_SHADER, vs, name);
  const GLuint f = compile(GL_FRAGMENT_SHADER, fs, name);
  if (!v || !f) return false;
  id_ = glCreateProgram();
  glAttachShader(id_, v);
  glAttachShader(id_, f);
  glLinkProgram(id_);
  glDeleteShader(v);
  glDeleteShader(f);
  GLint ok = 0;
  glGetProgramiv(id_, GL_LINK_STATUS, &ok);
  if (!ok) {
    char log[2048];
    glGetProgramInfoLog(id_, sizeof(log), nullptr, log);
    std::fprintf(stderr, "[shader %s] erro de link:\n%s\n", name, log);
    glDeleteProgram(id_);
    id_ = 0;
    return false;
  }
  return true;
}

GLint Program::loc(const char* name) const {
  const auto it = cache_.find(name);
  if (it != cache_.end()) return it->second;
  const GLint l = glGetUniformLocation(id_, name);
  cache_.emplace(name, l);
  return l;
}

void GpuMesh::release() {
  if (ebo) glDeleteBuffers(1, &ebo);
  if (vbo) glDeleteBuffers(1, &vbo);
  if (vao) glDeleteVertexArrays(1, &vao);
  vao = vbo = ebo = 0;
  indexCount = vertexCount = 0;
}

}  // namespace cardiac::gl
