#include <cmath>

#include <catch2/catch_test_macros.hpp>

#include "geometry/anatomy.hpp"
#include "model/simulation.hpp"
#include "render/flow_particles.hpp"

using namespace cardiac;

namespace {
SceneState defaultScene() {
  SceneState s;
  s.scaleInner = glm::vec4(1.0f);
  s.scaleOuter = glm::vec4(1.0f);
  return s;
}
}  // namespace

TEST_CASE("Partículas: posições finitas e dentro da região do coração", "[particulas]") {
  Anatomy a;
  FlowParticles fp(a, 1200);
  Simulation sim;
  const SceneState scene = defaultScene();
  REQUIRE(fp.vertices().size() > 1000);
  for (int i = 0; i < 600; ++i) {
    sim.advance(1.0 / 60.0);
    fp.update(1.0 / 60.0, sim.hemo(), scene);
  }
  const glm::vec3 lo = a.boundsMin() - glm::vec3(8.0f), hi = a.boundsMax() + glm::vec3(8.0f);
  for (const auto& v : fp.vertices()) {
    for (int k = 0; k < 3; ++k) {
      REQUIRE(std::isfinite(v.pos[k]));
      REQUIRE(v.pos[k] > lo[k]);
      REQUIRE(v.pos[k] < hi[k]);
    }
    REQUIRE(v.color[0] >= 0.0f);
    REQUIRE(v.color[2] >= 0.0f);
  }
}

TEST_CASE("Partículas: o sangue circula (as partículas se movem com o fluxo)", "[particulas]") {
  Anatomy a;
  FlowParticles fp(a, 1200);
  Simulation sim;
  const SceneState scene = defaultScene();
  fp.update(0.0, sim.hemo(), scene);
  const auto before = fp.vertices();
  for (int i = 0; i < 240; ++i) {
    sim.advance(1.0 / 60.0);
    fp.update(1.0 / 60.0, sim.hemo(), scene);
  }
  double moved = 0;
  for (std::size_t i = 0; i < before.size(); ++i) {
    const auto& a0 = before[i];
    const auto& a1 = fp.vertices()[i];
    moved += std::hypot(a1.pos[0] - a0.pos[0], std::hypot(a1.pos[1] - a0.pos[1], a1.pos[2] - a0.pos[2]));
  }
  CHECK(moved / static_cast<double>(before.size()) > 1.0);  // deslocamento médio de alguns cm em 4 s
}

TEST_CASE("Partículas: na fibrilação ventricular o fluxo cessa", "[particulas]") {
  Anatomy a;
  FlowParticles fp(a, 1200);
  Simulation sim;
  SimParams p;
  p.rhythm = Rhythm::VentricularFibrillation;
  sim.setParams(p);
  sim.settle(30.0);  // pressões equalizadas
  const SceneState scene = defaultScene();
  fp.update(0.0, sim.hemo(), scene);
  const auto before = fp.vertices();
  for (int i = 0; i < 120; ++i) {
    sim.advance(1.0 / 60.0);
    fp.update(1.0 / 60.0, sim.hemo(), scene);
  }
  double moved = 0;
  for (std::size_t i = 0; i < before.size(); ++i) {
    const auto& a0 = before[i];
    const auto& a1 = fp.vertices()[i];
    moved += std::hypot(a1.pos[0] - a0.pos[0], std::hypot(a1.pos[1] - a0.pos[1], a1.pos[2] - a0.pos[2]));
  }
  CHECK(moved / static_cast<double>(before.size()) < 0.4);
}
