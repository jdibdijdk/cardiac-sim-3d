// Interface gráfica (Dear ImGui + ImPlot) do simulador, em português.
#pragma once

#include <functional>

#include <glm/glm.hpp>

#include "geometry/anatomy.hpp"
#include "model/simulation.hpp"
#include "ui/ui_state.hpp"

namespace cardiac::ui {

// Desenha todos os painéis e devolve a área livre para a vista 3D.
ViewportRect drawPanels(UiState& state, const Simulation& sim, float windowW, float windowH);

// Rótulos 3D sobrepostos à vista (projeção feita pelo chamador).
struct LabelAnchor {
  const char* text;
  glm::vec2 screen;  // posição em pontos da janela
  bool valid;
  int structure;  // índice da estrutura (para destaque), ou -1
};
void drawLabels(const UiState& state, const std::vector<LabelAnchor>& anchors, const ViewportRect& vp);

// Texto de ajuda e legenda sobrepostos à vista 3D.
void drawViewportOverlay(const UiState& state, const Simulation& sim, const ViewportRect& vp);

// Aplica o estilo escuro do aplicativo.
void applyStyle(float scale);

// Aplica uma predefinição rápida (cenário clínico).
void applyPreset(UiState& state, int index);
const char* presetName(int index);
constexpr int kPresetCount = 9;

}  // namespace cardiac::ui
