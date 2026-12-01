// Estado da interface (controles do usuário) compartilhado entre a UI e o aplicativo.
#pragma once

#include "model/types.hpp"

namespace cardiac {

struct UiState {
  // Simulação
  bool playing = true;
  float speed = 1.0f;  // 0,1x a 2x
  SimParams params;

  // Visualização
  bool showActivation = false;
  bool showParticles = true;
  bool showValves = true;
  bool showCoronaries = true;
  bool showLabels = true;
  float opacity = 1.0f;

  // Plano de corte
  bool clipEnabled = false;
  float clipPos = 0.5f;        // cm a partir do centro do coração, ao longo da normal
  float clipAzimuth = 0.0f;    // graus
  float clipElevation = 0.0f;  // graus

  // Seleção e abas
  int plotTab = 0;
  int requestTab = -1;  // força a seleção de uma aba (tratado uma vez)
  int selectedStructure = -1;
  int selectedValve = -1;

  // Pedidos da UI ao aplicativo (tratados e limpos a cada quadro)
  bool requestCameraReset = false;
  int requestViewPreset = -1;  // 0 anterior, 1 posterior, 2 esquerda, 3 direita, 4 superior
  bool requestRestart = false;
  bool paramsChanged = false;
  bool showHelp = false;

  float uiScale = 1.0f;  // escala de DPI do layout
};

// Retângulo (em pontos da janela) reservado para a vista 3D.
struct ViewportRect {
  float x = 0, y = 0, w = 1, h = 1;
};

}  // namespace cardiac
