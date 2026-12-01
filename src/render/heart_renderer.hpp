// Renderizador OpenGL do coração: tecido, valvas, coronárias, partículas e corte com tampa.
#pragma once

#include <array>
#include <vector>

#include <glad/gl.h>

#include "geometry/anatomy.hpp"
#include "geometry/heart_mesh.hpp"
#include "render/gl_utils.hpp"
#include "render/scene.hpp"

namespace cardiac {

class HeartRenderer {
 public:
  HeartRenderer() = default;
  HeartRenderer(const HeartRenderer&) = delete;
  HeartRenderer& operator=(const HeartRenderer&) = delete;
  ~HeartRenderer() { release(); }
  // Libera os recursos de GPU (o contexto OpenGL precisa estar ativo). Idempotente.
  void release();

  // O contexto OpenGL precisa estar ativo. `hasStencil` indica se o framebuffer tem stencil.
  bool init(const Anatomy& anatomy, const HeartMesh& mesh, bool hasStencil);

  // Desenha a cena na região `scene.viewport` do framebuffer atual.
  void render(const SceneState& scene, const std::vector<ParticleVertex>& particles);

  // Posição deformada de um ponto da anatomia (mesma fórmula do shader), para rótulos e partículas.
  glm::vec3 deform(const glm::vec3& p, const std::array<float, 4>& w0, float inner, const SceneState& s) const;

  std::size_t triangleCount() const { return static_cast<std::size_t>(heart_.indexCount) / 3; }

 private:
  struct SolidVertex {
    float pos[3];
    float normal[3];
    float color[3];
    float w0[4];
  };

  void setDeformUniforms(const gl::Program& p, const SceneState& s) const;
  void drawHeart(const SceneState& s, int pass, const glm::mat4& viewProj);
  void buildValves(const SceneState& s, std::vector<SolidVertex>& out) const;
  void uploadDynamic(gl::GpuMesh& mesh, const void* data, std::size_t bytes, GLsizei vertexCount, GLenum usage) const;

  const Anatomy* anatomy_ = nullptr;
  bool hasStencil_ = false;
  bool released_ = true;

  gl::Program heartProg_, solidProg_, capProg_, particleProg_, bgProg_;
  gl::GpuMesh heart_, coronary_, valves_, cap_, particles_;
  GLuint emptyVao_ = 0;
  std::array<std::array<float, 4>, kValveCount> valveWeights_{};
  std::array<glm::vec3, 4> centers_{};
};

}  // namespace cardiac
