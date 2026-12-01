// Anatomia procedural do coração: câmaras, grandes vasos e valvas, descritos por SDFs.
//
// Referencial: +x = esquerda do paciente, +y = superior, +z = anterior (vista anterior padrão
// de livros-texto: o ventrículo esquerdo aparece à direita da imagem).
#pragma once

#include <array>
#include <vector>

#include <glm/glm.hpp>

#include "geometry/sdf.hpp"
#include "model/types.hpp"

namespace cardiac {

// Estruturas anatômicas selecionáveis. A ordem define o layout dos atributos da malha.
enum class Structure : int {
  LeftVentricle,
  RightVentricle,
  LeftAtrium,
  RightAtrium,
  Aorta,
  PulmonaryArtery,
  SuperiorVenaCava,
  InferiorVenaCava,
  PulmonaryVeins,
  Count
};
constexpr int kStructureCount = static_cast<int>(Structure::Count);

const char* structureName(Structure s);
const char* structureDescription(Structure s);

// Posição e orientação de uma valva (normal = sentido do fluxo).
struct ValveAnchor {
  glm::vec3 center{0};
  glm::vec3 normal{0, -1, 0};
  float radius = 1.0f;
  int leaflets = 3;
};

// Semente para a malha do sistema de condução (visualização).
struct ConductionLandmarks {
  glm::vec3 sinoatrialNode;
  glm::vec3 atrioventricularNode;
  glm::vec3 bachmannBundle;
  std::vector<glm::vec3> purkinjeSources;
};

class Anatomy {
 public:
  Anatomy();

  // Campo de distância do tecido (miocárdio e paredes dos vasos); <0 dentro do tecido.
  float tissue(const glm::vec3& p) const;
  float outer(const glm::vec3& p) const;   // superfície externa (epicárdio/adventícia)
  float cavity(const glm::vec3& p) const;  // lúmen: cavidades das câmaras e dos vasos
  glm::vec3 tissueNormal(const glm::vec3& p, float eps = 0.04f) const;

  // Distância ao sólido externo de cada estrutura (para pesos e seleção).
  std::array<float, kStructureCount> structureDistances(const glm::vec3& p) const;
  std::array<float, kStructureCount> cavityDistances(const glm::vec3& p) const;
  Structure nearestStructure(const glm::vec3& p) const;
  Structure nearestCavity(const glm::vec3& p) const;

  const std::array<ValveAnchor, kValveCount>& valves() const { return valves_; }
  const ConductionLandmarks& conduction() const { return landmarks_; }
  const std::vector<std::vector<glm::vec3>>& coronaryPaths() const { return coronaryPaths_; }

  // Linhas centrais dos vasos (usadas pelas partículas de sangue).
  struct VesselPaths {
    std::vector<glm::vec3> aorta, paTrunk, paRight, paLeft, svc, ivc;
    std::vector<std::vector<glm::vec3>> pulmonaryVeins;  // 4 veias, orientadas do pulmão para o AE
  };
  VesselPaths vesselPaths() const;

  // Limites da região de interesse (cm).
  glm::vec3 boundsMin() const { return {-9.5f, -7.5f, -7.0f}; }
  glm::vec3 boundsMax() const { return {9.0f, 9.5f, 6.0f}; }
  glm::vec3 center() const { return {0.0f, 1.5f, -0.5f}; }

  // Centros nominais das câmaras (para a deformação da contração).
  glm::vec3 chamberCenter(Structure s) const;

 private:
  void buildValves();
  void buildCoronaries();
  glm::vec3 findNeck(const glm::vec3& a, const glm::vec3& b, float& radius) const;

  // Câmaras
  sdf::Ellipsoid lvOuter_, rvOuter_, laOuter_, raOuter_;
  sdf::Ellipsoid lvCav_, rvCav_, laCav_, raCav_;
  // Vasos (grupos): aorta (+ ramos), tronco pulmonar (+ ramos), VCS, VCI, veias pulmonares
  std::vector<sdf::Tube> aortaOuter_, paOuter_, svcOuter_, ivcOuter_, pvOuter_;
  std::vector<sdf::Tube> aortaLumen_, paLumen_, svcLumen_, ivcLumen_, pvLumen_;

  std::array<ValveAnchor, kValveCount> valves_;
  ConductionLandmarks landmarks_;
  std::vector<std::vector<glm::vec3>> coronaryPaths_;
};

}  // namespace cardiac
