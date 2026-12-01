// Aplicativo: janela, loop principal, câmera, seleção e modo de captura de tela.
#pragma once

#include <memory>
#include <string>

#include <SDL.h>
#include <glad/gl.h>

#include "geometry/anatomy.hpp"
#include "geometry/heart_mesh.hpp"
#include "model/simulation.hpp"
#include "render/camera.hpp"
#include "render/flow_particles.hpp"
#include "render/heart_renderer.hpp"
#include "ui/ui.hpp"
#include "ui/ui_state.hpp"

namespace cardiac {

struct AppOptions {
  int width = 1600;
  int height = 950;
  bool vsync = true;
  float meshCell = 0.09f;  // resolução da malha (cm)

  // Modo de captura (sem interação): renderiza e salva um PNG.
  std::string screenshotPath;
  double simSeconds = 4.0;

  // Estado inicial (também usado nas capturas).
  int preset = -1;
  int rhythm = -1;
  int valve = -1;
  double severity = -1.0;
  double rate = -1.0;
  bool clip = false;
  bool activation = false;
  double waitVentSec = -1.0;    // captura: avança até este tempo após o início do QRS
  double waitAtrialSec = -1.0;  // captura: avança até este tempo após o início da onda P
  bool noParticles = false;
  bool noLabels = false;
  int tab = 0;
  int selectStructure = -1;
  int selectValve = -1;
  float yaw = 1e9f, pitch = 1e9f, distance = 0.0f;
  float opacity = 1.0f;
  float clickX = -1.0f, clickY = -1.0f;  // clique simulado (em pixels da janela) nas capturas
  float clipPos = 0.5f, clipAzimuth = 0.0f, clipElevation = 0.0f;
};

class App {
 public:
  explicit App(AppOptions options);
  ~App();
  App(const App&) = delete;
  App& operator=(const App&) = delete;

  int run();

 private:
  bool initWindow();
  bool initImGui();
  bool buildScene();
  void showLoadingFrame(const char* message);
  void applyInitialState();

  bool processEvents();
  void frame(double frameDt);
  void advanceOnly(double frameDt);  // avança simulação e partículas sem desenhar (capturas)
  SceneState makeScene(const ViewportRect& vp, float fbScale, int pixelH) const;
  void handleViewportInput(const ViewportRect& vp, const SceneState& scene);
  void pick(const ViewportRect& vp, float mx, float my);
  std::vector<ui::LabelAnchor> labelAnchors(const SceneState& scene, float fbScale, int pixelH) const;
  bool saveScreenshot(const std::string& path, int w, int h) const;
  int runScreenshot();

  AppOptions opt_;
  SDL_Window* window_ = nullptr;
  SDL_GLContext gl_ = nullptr;
  bool hasStencil_ = false;
  float uiScale_ = 1.0f;
  float fbScale_ = 1.0f;

  Anatomy anatomy_;
  HeartMesh mesh_;
  std::unique_ptr<Simulation> sim_;
  std::unique_ptr<FlowParticles> particles_;
  HeartRenderer renderer_;
  OrbitCamera camera_;
  UiState ui_;
  ViewportRect viewport_;

  bool running_ = true;
  double elapsed_ = 0.0;
  bool dragging_ = false, panning_ = false;
  float pressX_ = 0, pressY_ = 0, lastX_ = 0, lastY_ = 0;
  bool pressedInViewport_ = false;
  float wheel_ = 0.0f;
  Uint64 lastCounter_ = 0;
};

}  // namespace cardiac
