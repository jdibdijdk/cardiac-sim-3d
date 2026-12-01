#include "render/heart_renderer.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <numbers>

#include <glm/gtc/matrix_transform.hpp>

#include "render/shaders.hpp"

namespace cardiac {

using glm::vec3;

namespace {

constexpr float kPi = std::numbers::pi_v<float>;

float smooth01(float x) {
  x = std::clamp(x, 0.0f, 1.0f);
  return x * x * (3.0f - 2.0f * x);
}

template <class V>
void layoutAttrib(GLuint index, GLint size, std::size_t offset) {
  glEnableVertexAttribArray(index);
  glVertexAttribPointer(index, size, GL_FLOAT, GL_FALSE, sizeof(V), reinterpret_cast<const void*>(offset));
}

}  // namespace

void HeartRenderer::release() {
  if (!released_ && anatomy_ != nullptr) {
    heart_.release();
    coronary_.release();
    valves_.release();
    cap_.release();
    particles_.release();
    if (emptyVao_) glDeleteVertexArrays(1, &emptyVao_);
    emptyVao_ = 0;
  }
  released_ = true;
}

bool HeartRenderer::init(const Anatomy& anatomy, const HeartMesh& mesh, bool hasStencil) {
  anatomy_ = &anatomy;
  released_ = false;
  hasStencil_ = hasStencil;
  bool ok = heartProg_.build(shaders::kHeartVert, shaders::kHeartFrag, "coracao");
  ok &= solidProg_.build(shaders::kSolidVert, shaders::kSolidFrag, "solido");
  ok &= capProg_.build(shaders::kSolidVert, shaders::kCapFrag, "tampa");
  ok &= particleProg_.build(shaders::kParticleVert, shaders::kParticleFrag, "particulas");
  ok &= bgProg_.build(shaders::kBackgroundVert, shaders::kBackgroundFrag, "fundo");
  if (!ok) return false;

  centers_ = {anatomy.chamberCenter(Structure::LeftVentricle), anatomy.chamberCenter(Structure::RightVentricle),
              anatomy.chamberCenter(Structure::LeftAtrium), anatomy.chamberCenter(Structure::RightAtrium)};

  // Malha do tecido
  glGenVertexArrays(1, &heart_.vao);
  glBindVertexArray(heart_.vao);
  glGenBuffers(1, &heart_.vbo);
  glBindBuffer(GL_ARRAY_BUFFER, heart_.vbo);
  glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(mesh.vertices.size() * sizeof(HeartVertex)),
               mesh.vertices.data(), GL_STATIC_DRAW);
  glGenBuffers(1, &heart_.ebo);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, heart_.ebo);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(mesh.indices.size() * sizeof(std::uint32_t)),
               mesh.indices.data(), GL_STATIC_DRAW);
  layoutAttrib<HeartVertex>(0, 3, offsetof(HeartVertex, pos));
  layoutAttrib<HeartVertex>(1, 3, offsetof(HeartVertex, normal));
  layoutAttrib<HeartVertex>(2, 4, offsetof(HeartVertex, w0));
  layoutAttrib<HeartVertex>(3, 4, offsetof(HeartVertex, w1));
  layoutAttrib<HeartVertex>(4, 1, offsetof(HeartVertex, w2));
  layoutAttrib<HeartVertex>(5, 2, offsetof(HeartVertex, act));
  layoutAttrib<HeartVertex>(6, 1, offsetof(HeartVertex, inner));
  heart_.indexCount = static_cast<GLsizei>(mesh.indices.size());

  // Coronárias (usam o formato "sólido")
  std::vector<SolidVertex> cv;
  cv.reserve(mesh.coronaryVertices.size());
  for (const auto& v : mesh.coronaryVertices) {
    SolidVertex s{};
    std::copy(v.pos, v.pos + 3, s.pos);
    std::copy(v.normal, v.normal + 3, s.normal);
    s.color[0] = 0.80f;
    s.color[1] = 0.10f;
    s.color[2] = 0.10f;
    std::copy(v.w0, v.w0 + 4, s.w0);
    cv.push_back(s);
  }
  glGenVertexArrays(1, &coronary_.vao);
  glBindVertexArray(coronary_.vao);
  glGenBuffers(1, &coronary_.vbo);
  glBindBuffer(GL_ARRAY_BUFFER, coronary_.vbo);
  glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(cv.size() * sizeof(SolidVertex)), cv.data(), GL_STATIC_DRAW);
  glGenBuffers(1, &coronary_.ebo);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, coronary_.ebo);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(mesh.coronaryIndices.size() * sizeof(std::uint32_t)),
               mesh.coronaryIndices.data(), GL_STATIC_DRAW);
  layoutAttrib<SolidVertex>(0, 3, offsetof(SolidVertex, pos));
  layoutAttrib<SolidVertex>(1, 3, offsetof(SolidVertex, normal));
  layoutAttrib<SolidVertex>(2, 3, offsetof(SolidVertex, color));
  layoutAttrib<SolidVertex>(3, 4, offsetof(SolidVertex, w0));
  coronary_.indexCount = static_cast<GLsizei>(mesh.coronaryIndices.size());

  // Buffers dinâmicos: valvas e tampa do corte (formato sólido) e partículas.
  for (gl::GpuMesh* m : {&valves_, &cap_}) {
    glGenVertexArrays(1, &m->vao);
    glBindVertexArray(m->vao);
    glGenBuffers(1, &m->vbo);
    glBindBuffer(GL_ARRAY_BUFFER, m->vbo);
    layoutAttrib<SolidVertex>(0, 3, offsetof(SolidVertex, pos));
    layoutAttrib<SolidVertex>(1, 3, offsetof(SolidVertex, normal));
    layoutAttrib<SolidVertex>(2, 3, offsetof(SolidVertex, color));
    layoutAttrib<SolidVertex>(3, 4, offsetof(SolidVertex, w0));
  }
  glGenVertexArrays(1, &particles_.vao);
  glBindVertexArray(particles_.vao);
  glGenBuffers(1, &particles_.vbo);
  glBindBuffer(GL_ARRAY_BUFFER, particles_.vbo);
  layoutAttrib<ParticleVertex>(0, 3, offsetof(ParticleVertex, pos));
  layoutAttrib<ParticleVertex>(1, 3, offsetof(ParticleVertex, color));
  layoutAttrib<ParticleVertex>(2, 1, offsetof(ParticleVertex, size));
  glGenVertexArrays(1, &emptyVao_);
  glBindVertexArray(0);

  // Pesos de câmara no centro de cada valva (para acompanhá-las na contração).
  for (int v = 0; v < kValveCount; ++v) {
    const auto d = anatomy.structureDistances(anatomy.valves()[static_cast<std::size_t>(v)].center);
    const float dmin = *std::min_element(d.begin(), d.end());
    float w[kStructureCount], sum = 0.0f;
    for (int k = 0; k < kStructureCount; ++k) {
      w[k] = std::exp(-(d[static_cast<std::size_t>(k)] - dmin) / 0.30f);
      sum += w[k];
    }
    for (int k = 0; k < 4; ++k) valveWeights_[static_cast<std::size_t>(v)][static_cast<std::size_t>(k)] = w[k] / sum;
  }
  return true;
}

vec3 HeartRenderer::deform(const vec3& p, const std::array<float, 4>& w0, float inner, const SceneState& s) const {
  vec3 d(0.0f);
  for (std::size_t i = 0; i < 4; ++i) {
    const float sc = s.scaleOuter[static_cast<int>(i)] +
                     (s.scaleInner[static_cast<int>(i)] - s.scaleOuter[static_cast<int>(i)]) * inner;
    d += w0[i] * (sc - 1.0f) * (p - centers_[i]);
  }
  return p + d;
}

void HeartRenderer::setDeformUniforms(const gl::Program& p, const SceneState& s) const {
  p.setArray("uCenters", centers_.data(), 4);
  p.set("uScaleOuter", s.scaleOuter);
  p.set("uScaleInner", s.scaleInner);
  p.set("uTime", s.time);
  p.set("uChaos", glm::vec2(static_cast<float>(s.electrical.atrialChaos), static_cast<float>(s.electrical.ventChaos)));
}

void HeartRenderer::uploadDynamic(gl::GpuMesh& mesh, const void* data, std::size_t bytes, GLsizei vertexCount,
                                  GLenum usage) const {
  glBindVertexArray(mesh.vao);
  glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
  glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(bytes), data, usage);
  mesh.vertexCount = vertexCount;
}

void HeartRenderer::drawHeart(const SceneState& s, int pass, const glm::mat4& viewProj) {
  heartProg_.use();
  heartProg_.set("uViewProj", viewProj);
  heartProg_.set("uClip", s.clipPlane);
  heartProg_.set("uClipOn", s.clipEnabled ? 1.0f : 0.0f);
  setDeformUniforms(heartProg_, s);
  heartProg_.set("uCamPos", s.camPos);
  heartProg_.set("uLightDir", s.lightDir);
  heartProg_.set("uOpacity", s.opacity);
  heartProg_.set("uPass", pass);
  heartProg_.set("uShowAct", s.showActivation ? 1.0f : 0.0f);
  heartProg_.set("uElec",
                 glm::vec4(static_cast<float>(s.electrical.atrialT), static_cast<float>(s.electrical.ventT),
                           static_cast<float>(s.electrical.atrialSpread), static_cast<float>(s.electrical.ventSpread)));
  heartProg_.set("uApd",
                 glm::vec2(static_cast<float>(s.electrical.atrialApd), static_cast<float>(s.electrical.ventApd)));
  heartProg_.set("uSelected", s.selectedStructure);
  heartProg_.set("uPulse", s.pulse);
  glBindVertexArray(heart_.vao);
  glDrawElements(GL_TRIANGLES, heart_.indexCount, GL_UNSIGNED_INT, nullptr);
}

void HeartRenderer::buildValves(const SceneState& s, std::vector<SolidVertex>& out) const {
  auto push = [&](const vec3& p, const vec3& n, const vec3& c) {
    SolidVertex v{};
    v.pos[0] = p.x;
    v.pos[1] = p.y;
    v.pos[2] = p.z;
    v.normal[0] = n.x;
    v.normal[1] = n.y;
    v.normal[2] = n.z;
    v.color[0] = c.x;
    v.color[1] = c.y;
    v.color[2] = c.z;
    out.push_back(v);
  };
  auto tri = [&](const vec3& a, const vec3& b, const vec3& c, const vec3& col) {
    vec3 n = glm::cross(b - a, c - a);
    const float l = glm::length(n);
    n = l > 1e-8f ? n / l : vec3(0, 1, 0);
    push(a, n, col);
    push(b, n, col);
    push(c, n, col);
  };

  constexpr int kArc = 8, kRows = 5, kRing = 28;
  for (int vi = 0; vi < kValveCount; ++vi) {
    const ValveAnchor& a = anatomy_->valves()[static_cast<std::size_t>(vi)];
    const bool selected = (s.selectedValve == vi);
    const float open = smooth01(s.valveOpen[static_cast<std::size_t>(vi)]);
    const vec3 c = deform(a.center, valveWeights_[static_cast<std::size_t>(vi)], 0.5f, s);
    const vec3 n = a.normal;
    const vec3 e1 = glm::normalize(glm::cross(n, std::abs(n.y) < 0.9f ? vec3(0, 1, 0) : vec3(1, 0, 0)));
    const vec3 e2 = glm::cross(n, e1);
    const float R = a.radius;
    const vec3 leafColor = selected ? vec3(0.65, 0.92, 1.0) : vec3(0.95, 0.88, 0.78);
    const vec3 ringColor = selected ? vec3(0.45, 0.85, 1.0) : vec3(0.90, 0.80, 0.55);

    // Anel valvar (tubo fino)
    const float tubeR = 0.09f * std::max(R, 0.8f);
    for (int i = 0; i < kRing; ++i) {
      const float t0 = 2.0f * kPi * static_cast<float>(i) / kRing, t1 = 2.0f * kPi * static_cast<float>(i + 1) / kRing;
      const vec3 r0 = std::cos(t0) * e1 + std::sin(t0) * e2, r1 = std::cos(t1) * e1 + std::sin(t1) * e2;
      const vec3 p0 = c + r0 * (R + tubeR * 0.3f), p1 = c + r1 * (R + tubeR * 0.3f);
      for (int k = 0; k < 4; ++k) {
        const float a0 = 0.5f * kPi * static_cast<float>(k), a1 = 0.5f * kPi * static_cast<float>(k + 1);
        const vec3 o0 = (std::cos(a0) * r0 + std::sin(a0) * n) * tubeR,
                   o1 = (std::cos(a1) * r0 + std::sin(a1) * n) * tubeR;
        const vec3 q0 = (std::cos(a0) * r1 + std::sin(a0) * n) * tubeR,
                   q1 = (std::cos(a1) * r1 + std::sin(a1) * n) * tubeR;
        tri(p0 + o0, p0 + o1, p1 + q0, ringColor);
        tri(p0 + o1, p1 + q1, p1 + q0, ringColor);
      }
    }

    // Folhetos: ligados ao anel; fechados se encontram no centro, abertos encostam na parede.
    const float sector = 2.0f * kPi / static_cast<float>(a.leaflets);
    for (int l = 0; l < a.leaflets; ++l) {
      const float th0 = sector * static_cast<float>(l) + 0.12f;
      const float th1 = th0 + sector - 0.24f;
      const float thm = 0.5f * (th0 + th1);
      const vec3 radial = std::cos(thm) * e1 + std::sin(thm) * e2;
      const vec3 tipClosed = c + n * (0.22f * R);
      const vec3 tipOpen = c + radial * (0.93f * R) + n * (0.95f * R);
      const vec3 tip = tipClosed + (tipOpen - tipClosed) * open;
      auto vertexAt = [&](int u, int v) {
        const float th = th0 + (th1 - th0) * static_cast<float>(u) / kArc;
        const vec3 ring = c + (std::cos(th) * e1 + std::sin(th) * e2) * R;
        const float f = static_cast<float>(v) / kRows;
        vec3 p = ring + (tip - ring) * f;
        p -= n * ((1.0f - open) * 0.20f * R * std::sin(kPi * f));  // abaulamento contra a pressão
        return p;
      };
      for (int v = 0; v < kRows; ++v) {
        for (int u = 0; u < kArc; ++u) {
          const vec3 p00 = vertexAt(u, v), p10 = vertexAt(u + 1, v), p01 = vertexAt(u, v + 1),
                     p11 = vertexAt(u + 1, v + 1);
          tri(p00, p10, p11, leafColor);
          tri(p00, p11, p01, leafColor);
        }
      }
    }
  }
}

void HeartRenderer::render(const SceneState& s, const std::vector<ParticleVertex>& particles) {
  const glm::mat4 viewProj = s.proj * s.view;
  glViewport(s.viewport.x, s.viewport.y, s.viewport.z, s.viewport.w);
  glEnable(GL_SCISSOR_TEST);
  glScissor(s.viewport.x, s.viewport.y, s.viewport.z, s.viewport.w);
  glClearColor(0.05f, 0.07f, 0.10f, 1.0f);
  glClearStencil(0);
  glDepthMask(GL_TRUE);
  glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
  glStencilMask(0xFF);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

  // Fundo em degradê
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_CULL_FACE);
  glDisable(GL_BLEND);
  bgProg_.use();
  bgProg_.set("uTop", vec3(0.10f, 0.13f, 0.19f));
  bgProg_.set("uBottom", vec3(0.03f, 0.04f, 0.06f));
  glBindVertexArray(emptyVao_);
  glDrawArrays(GL_TRIANGLES, 0, 3);

  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LEQUAL);
  glEnable(GL_CULL_FACE);
  glCullFace(GL_BACK);
  if (s.clipEnabled) glEnable(GL_CLIP_DISTANCE0);

  // 1) Superfície interna (endocárdio e íntima dos vasos), opaca.
  drawHeart(s, 0, viewProj);

  // 2) Tampa do corte (stencil): preenche a secção do miocárdio no plano de corte.
  if (s.clipEnabled && hasStencil_) {
    glEnable(GL_STENCIL_TEST);
    glClear(GL_STENCIL_BUFFER_BIT);
    glDisable(GL_CULL_FACE);
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    glDepthMask(GL_FALSE);
    glDisable(GL_DEPTH_TEST);  // a paridade conta todas as superfícies, independentemente da profundidade
    glStencilFunc(GL_ALWAYS, 0, 0xFF);
    glStencilOpSeparate(GL_FRONT, GL_KEEP, GL_KEEP, GL_INCR_WRAP);
    glStencilOpSeparate(GL_BACK, GL_KEEP, GL_KEEP, GL_DECR_WRAP);
    // O shader descarta por `uPass`; usa o passe 2 (nenhum descarte) para contar todas as superfícies.
    drawHeart(s, 2, viewProj);

    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glStencilFunc(GL_NOTEQUAL, 0, 0xFF);
    glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
    glDisable(GL_CLIP_DISTANCE0);

    const vec3 nrm = glm::normalize(vec3(s.clipPlane));
    const vec3 p0 = -s.clipPlane.w / glm::length(vec3(s.clipPlane)) * nrm;
    const vec3 u = glm::normalize(glm::cross(nrm, std::abs(nrm.y) < 0.9f ? vec3(0, 1, 0) : vec3(1, 0, 0)));
    const vec3 v = glm::cross(nrm, u);
    const float h = 22.0f;
    const vec3 corners[4] = {p0 - u * h - v * h, p0 + u * h - v * h, p0 + u * h + v * h, p0 - u * h + v * h};
    std::vector<SolidVertex> quad;
    for (int idx : {0, 1, 2, 0, 2, 3}) {
      SolidVertex sv{};
      sv.pos[0] = corners[idx].x;
      sv.pos[1] = corners[idx].y;
      sv.pos[2] = corners[idx].z;
      sv.normal[0] = nrm.x;
      sv.normal[1] = nrm.y;
      sv.normal[2] = nrm.z;
      sv.color[0] = 0.78f;
      sv.color[1] = 0.32f;
      sv.color[2] = 0.28f;
      quad.push_back(sv);
    }
    uploadDynamic(cap_, quad.data(), quad.size() * sizeof(SolidVertex), 6, GL_DYNAMIC_DRAW);
    capProg_.use();
    capProg_.set("uViewProj", viewProj);
    capProg_.set("uClip", s.clipPlane);
    capProg_.set("uClipOn", 0.0f);
    capProg_.set("uDeform", 0.0f);
    capProg_.set("uCamPos", s.camPos);
    setDeformUniforms(capProg_, s);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glDisable(GL_STENCIL_TEST);
    glEnable(GL_CLIP_DISTANCE0);
    glEnable(GL_CULL_FACE);
  }

  // 3) Valvas
  glDisable(GL_CULL_FACE);
  if (s.showValves) {
    std::vector<SolidVertex> vv;
    buildValves(s, vv);
    uploadDynamic(valves_, vv.data(), vv.size() * sizeof(SolidVertex), static_cast<GLsizei>(vv.size()),
                  GL_DYNAMIC_DRAW);
    solidProg_.use();
    solidProg_.set("uViewProj", viewProj);
    solidProg_.set("uClip", s.clipPlane);
    solidProg_.set("uClipOn", s.clipEnabled ? 1.0f : 0.0f);
    solidProg_.set("uDeform", 0.0f);
    solidProg_.set("uCamPos", s.camPos);
    solidProg_.set("uLightDir", s.lightDir);
    solidProg_.set("uHighlight", 0.0f);
    setDeformUniforms(solidProg_, s);
    glDrawArrays(GL_TRIANGLES, 0, valves_.vertexCount);
  }

  // 4) Partículas de sangue (aditivas, sem escrita de profundidade)
  if (s.showParticles && !particles.empty()) {
    uploadDynamic(particles_, particles.data(), particles.size() * sizeof(ParticleVertex),
                  static_cast<GLsizei>(particles.size()), GL_STREAM_DRAW);
    glEnable(GL_PROGRAM_POINT_SIZE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(GL_FALSE);
    particleProg_.use();
    particleProg_.set("uViewProj", viewProj);
    particleProg_.set("uClip", s.clipPlane);
    particleProg_.set("uClipOn", s.clipEnabled ? 1.0f : 0.0f);
    particleProg_.set("uPixelScale", 0.30f * static_cast<float>(s.viewport.w));
    glDrawArrays(GL_POINTS, 0, particles_.vertexCount);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
  }

  // 5) Superfície externa (opaca ou translúcida) e coronárias
  glEnable(GL_CULL_FACE);
  const bool translucent = s.opacity < 0.995f;
  if (translucent) {
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
  }
  drawHeart(s, 1, viewProj);
  if (translucent) {
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
  }
  if (s.showCoronaries && coronary_.indexCount > 0) {
    glDisable(GL_CULL_FACE);
    solidProg_.use();
    solidProg_.set("uViewProj", viewProj);
    solidProg_.set("uClip", s.clipPlane);
    solidProg_.set("uClipOn", s.clipEnabled ? 1.0f : 0.0f);
    solidProg_.set("uDeform", 1.0f);
    solidProg_.set("uCamPos", s.camPos);
    solidProg_.set("uLightDir", s.lightDir);
    solidProg_.set("uHighlight", 0.0f);
    setDeformUniforms(solidProg_, s);
    if (translucent) {
      glEnable(GL_BLEND);
      glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }
    glBindVertexArray(coronary_.vao);
    glDrawElements(GL_TRIANGLES, coronary_.indexCount, GL_UNSIGNED_INT, nullptr);
    glDisable(GL_BLEND);
  }

  glDisable(GL_CLIP_DISTANCE0);
  glDisable(GL_SCISSOR_TEST);
  glBindVertexArray(0);
}

}  // namespace cardiac
