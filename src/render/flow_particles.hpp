// Partículas que acompanham o fluxo de sangue pelo circuito (câmaras, valvas e vasos).
//
// O circuito é um grafo de segmentos. Em cada segmento a velocidade varia linearmente entre
// o fluxo de entrada e o de saída; assim o refluxo (insuficiência valvar) aparece naturalmente.
#pragma once

#include <array>
#include <cstdint>
#include <random>
#include <vector>

#include <glm/glm.hpp>

#include "geometry/anatomy.hpp"
#include "model/hemodynamics.hpp"
#include "render/scene.hpp"

namespace cardiac {

class FlowParticles {
 public:
  FlowParticles(const Anatomy& anatomy, int count = 1800, std::uint64_t seed = 5);

  // Avança as partículas `dt` segundos de simulação com os fluxos atuais.
  void update(double dt, const HemoSnapshot& hemo, const SceneState& scene);
  const std::vector<ParticleVertex>& vertices() const { return vertices_; }

 private:
  enum class Flow { Venous, Tricuspid, Pulmonic, Pulmonary, PulmonaryVeins, Mitral, Aortic, Systemic };
  struct Segment {
    std::vector<glm::vec3> pts;
    std::vector<float> cum;  // comprimento acumulado
    float length = 1.0f;
    float volume = 50.0f;  // volume nominal de sangue (mL) que define a velocidade
    float radius = 0.5f;
    bool visible = true;
    int chamber = -1;  // 0..3 (VE, VD, AE, AD) se for câmara
    Flow flowIn = Flow::Venous, flowOut = Flow::Venous;
    float oxyIn = 0.0f, oxyOut = 0.0f;
    std::vector<int> next, prev;
  };
  struct Particle {
    int seg = 0;
    float s = 0.0f;  // posição ao longo do segmento (cm)
    glm::vec2 lat{0.0f};
    float spin = 0.0f;
    float shade = 1.0f;
  };

  int addSegment(std::vector<glm::vec3> pts, float volume, float radius, Flow in, Flow out, float oxyIn, float oxyOut,
                 bool visible = true, int chamber = -1);
  void link(int a, int b);
  static float flowValue(Flow f, const HemoSnapshot& h);
  void place(const Particle& p, const SceneState& scene, ParticleVertex& out) const;
  int chooseNext(const Segment& s);
  int choosePrev(const Segment& s);

  std::vector<Segment> segments_;
  std::vector<Particle> particles_;
  std::vector<ParticleVertex> vertices_;
  std::array<glm::vec3, 4> chamberCenters_{};
  std::mt19937 rng_;
};

}  // namespace cardiac
