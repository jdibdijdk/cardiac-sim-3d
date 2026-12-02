#include <algorithm>
#include <cmath>
#include <map>
#include <utility>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "geometry/anatomy.hpp"
#include "geometry/heart_mesh.hpp"
#include "geometry/surface_nets.hpp"

using namespace cardiac;
using glm::vec3;

TEST_CASE("Anatomia: camaras, parede e exterior tem sinais coerentes", "[geometria]") {
  Anatomy a;
  // Centros das câmaras estão dentro das cavidades (fora do tecido).
  for (Structure s : {Structure::LeftVentricle, Structure::LeftAtrium, Structure::RightAtrium}) {
    const vec3 c = a.chamberCenter(s);
    CHECK(a.cavity(c) < 0.0f);
    CHECK(a.tissue(c) > 0.0f);
  }
  CHECK(a.cavity(a.chamberCenter(Structure::RightVentricle)) < 0.0f);
  // A parede do VE (septo) é tecido: ponto entre a cavidade do VE e o exterior.
  const vec3 lv = a.chamberCenter(Structure::LeftVentricle);
  bool foundWall = false;
  for (float r = 0.5f; r < 6.0f; r += 0.05f) {
    if (a.tissue(lv + vec3(r, 0, 0)) < 0.0f) foundWall = true;
  }
  CHECK(foundWall);
  // Longe do coração tudo é exterior.
  CHECK(a.tissue(vec3(40, 40, 40)) > 10.0f);
  CHECK(a.outer(vec3(0, 1.5f, -0.5f)) < 0.0f);
}

TEST_CASE("Anatomia: selecao por proximidade identifica a estrutura correta", "[geometria]") {
  Anatomy a;
  CHECK(a.nearestCavity(a.chamberCenter(Structure::LeftVentricle)) == Structure::LeftVentricle);
  CHECK(a.nearestCavity(a.chamberCenter(Structure::LeftAtrium)) == Structure::LeftAtrium);
  CHECK(a.nearestCavity(a.chamberCenter(Structure::RightAtrium)) == Structure::RightAtrium);
  const auto paths = a.vesselPaths();
  CHECK(a.nearestStructure(paths.aorta[2]) == Structure::Aorta);
  CHECK(a.nearestStructure(paths.svc[2]) == Structure::SuperiorVenaCava);
  CHECK(a.nearestStructure(paths.ivc[2]) == Structure::InferiorVenaCava);
  CHECK(a.nearestStructure(paths.paTrunk[2]) == Structure::PulmonaryArtery);
  CHECK(paths.pulmonaryVeins.size() == 4);
}

TEST_CASE("Anatomia: valvas estao nas juncoes entre camaras", "[geometria]") {
  Anatomy a;
  for (int v = 0; v < kValveCount; ++v) {
    const ValveAnchor& va = a.valves()[static_cast<std::size_t>(v)];
    INFO("valva " << v);
    CHECK(va.radius > 0.55f);
    CHECK(va.radius < 1.8f);
    CHECK(std::abs(glm::length(va.normal) - 1.0f) < 1e-3f);
    // o anel está dentro do lúmen
    CHECK(a.cavity(va.center) < 0.0f);
  }
  const auto& mitral = a.valves()[static_cast<std::size_t>(Valve::Mitral)];
  const auto& aortic = a.valves()[static_cast<std::size_t>(Valve::Aortic)];
  // A valva mitral fica atrás e abaixo da aórtica (referencial: +y superior, +z anterior).
  CHECK(mitral.center.z < aortic.center.z + 2.5f);
  CHECK(a.valves()[static_cast<std::size_t>(Valve::Tricuspid)].center.x < mitral.center.x);  // direita do paciente
}

TEST_CASE("Surface nets gera uma esfera fechada com o volume correto", "[geometria]") {
  const float radius = 2.0f;
  SurfaceNetsOptions opt;
  opt.cell = 0.12f;
  opt.threads = 2;
  const RawMesh m = extractSurfaceNets([&](const vec3& p) { return glm::length(p) - radius; }, vec3(-3), vec3(3), opt);
  REQUIRE(m.positions.size() > 500);
  REQUIRE(m.indices.size() % 3 == 0);

  // Toda aresta é compartilhada por exatamente duas faces (malha fechada).
  std::map<std::pair<std::uint32_t, std::uint32_t>, int> edges;
  for (std::size_t i = 0; i < m.indices.size(); i += 3) {
    for (int k = 0; k < 3; ++k) {
      std::uint32_t a = m.indices[i + static_cast<std::size_t>(k)],
                    b = m.indices[i + static_cast<std::size_t>((k + 1) % 3)];
      if (a > b) std::swap(a, b);
      ++edges[{a, b}];
    }
  }
  std::size_t bad = 0;
  for (const auto& e : edges) bad += (e.second != 2);
  CHECK(bad == 0);

  // Volume positivo (normais para fora) e próximo de 4/3·π·r³.
  double vol = 0;
  for (std::size_t i = 0; i < m.indices.size(); i += 3) {
    const vec3 &a = m.positions[m.indices[i]], &b = m.positions[m.indices[i + 1]], &c = m.positions[m.indices[i + 2]];
    vol += static_cast<double>(glm::dot(a, glm::cross(b, c))) / 6.0;
  }
  const double expected = 4.0 / 3.0 * 3.14159265358979 * radius * radius * radius;
  CHECK(vol == Catch::Approx(expected).epsilon(0.03));
  for (const auto& p : m.positions) CHECK(std::abs(glm::length(p) - radius) < 0.05f);
}

TEST_CASE("Malha do coracao: fechada, finita e com atributos validos", "[geometria][malha]") {
  Anatomy a;
  HeartMeshOptions opt;
  opt.cell = 0.16f;  // grosseira para manter o teste rápido
  const HeartMesh mesh = buildHeartMesh(a, opt);
  REQUIRE(mesh.vertices.size() > 5000);
  REQUIRE(mesh.indices.size() % 3 == 0);
  REQUIRE(!mesh.coronaryVertices.empty());

  for (const auto& v : mesh.vertices) {
    for (float f : v.pos) REQUIRE(std::isfinite(f));
    const float nl = std::hypot(v.normal[0], std::hypot(v.normal[1], v.normal[2]));
    REQUIRE(nl == Catch::Approx(1.0f).margin(0.02f));
    const float sum = v.w0[0] + v.w0[1] + v.w0[2] + v.w0[3] + v.w1[0] + v.w1[1] + v.w1[2] + v.w1[3] + v.w2;
    REQUIRE(sum == Catch::Approx(1.0f).margin(1e-3f));
    REQUIRE(v.inner >= 0.0f);
    REQUIRE(v.inner <= 1.0f);
    REQUIRE(v.act[0] >= 0.0f);
    REQUIRE(v.act[0] <= 1.0f);
    REQUIRE(v.act[1] >= 0.0f);
    REQUIRE(v.act[1] <= 1.0f);
  }
  for (auto idx : mesh.indices) REQUIRE(idx < mesh.vertices.size());

  // Há superfície interna e externa, e o volume de tecido é plausível (alguns centenas de mL).
  std::size_t inner = 0;
  for (const auto& v : mesh.vertices) inner += (v.inner > 0.5f);
  CHECK(inner > mesh.vertices.size() / 5);
  CHECK(inner < mesh.vertices.size() * 4 / 5);
  const double tissueVolume = meshVolume(mesh);
  CHECK(tissueVolume > 150.0);
  CHECK(tissueVolume < 900.0);

  // O ápice (extremo inferior-esquerdo) ativa depois do septo; a base posterior do VE é a última região.
  float firstVent = 1.0f, lastVent = 0.0f;
  for (const auto& v : mesh.vertices) {
    if (v.w0[0] + v.w0[1] > 0.7f) {
      firstVent = std::min(firstVent, v.act[1]);
      lastVent = std::max(lastVent, v.act[1]);
    }
  }
  CHECK(firstVent < 0.2f);
  CHECK(lastVent > 0.9f);
}
