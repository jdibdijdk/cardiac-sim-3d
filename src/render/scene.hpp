// Estado da cena enviado ao renderizador a cada quadro.
#pragma once

#include <array>

#include <glm/glm.hpp>

#include "model/simulation.hpp"

namespace cardiac {

struct SceneState {
  glm::mat4 view{1.0f};
  glm::mat4 proj{1.0f};
  glm::vec3 camPos{0.0f};
  glm::vec3 lightDir{0.3f, 0.6f, 0.75f};
  glm::ivec4 viewport{0, 0, 1, 1};  // x, y, largura, altura em pixels (origem inferior esquerda)

  bool clipEnabled = false;
  glm::vec4 clipPlane{0.0f, 0.0f, 1.0f, 0.0f};  // n·p + d >= 0 é mantido
  float opacity = 1.0f;

  bool showActivation = false;
  bool showParticles = true;
  bool showValves = true;
  bool showCoronaries = true;

  // Escala radial por câmara (VE, VD, AE, AD) a partir dos volumes (parede externa e cavidade).
  glm::vec4 scaleOuter{1.0f};
  glm::vec4 scaleInner{1.0f};

  ElectricalState electrical;
  float time = 0.0f;
  std::array<float, kValveCount> valveOpen{1, 0, 1, 0};

  int selectedStructure = -1;  // índice de Structure ou -1
  int selectedValve = -1;      // índice de Valve ou -1
  float pulse = 0.0f;          // 0..1, pulsação do destaque da seleção
};

struct ParticleVertex {
  float pos[3];
  float color[3];
  float size;
};

}  // namespace cardiac
