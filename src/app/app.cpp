#include "app/app.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>

#include <backends/imgui_impl_opengl3.h>
#include <backends/imgui_impl_sdl2.h>
#include <imgui.h>
#include <implot.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#include "font_roboto.inc"

namespace cardiac {

using glm::vec2;
using glm::vec3;
using glm::vec4;

App::App(AppOptions options) : opt_(std::move(options)) {}

App::~App() {
  if (window_) {
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImPlot::DestroyContext();
    ImGui::DestroyContext();
  }
  renderer_.release();  // libera os recursos de GPU com o contexto ainda ativo
  if (gl_) SDL_GL_DeleteContext(gl_);
  if (window_) SDL_DestroyWindow(window_);
  SDL_Quit();
}

bool App::initWindow() {
#ifdef _WIN32
  SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
#endif
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
    std::fprintf(stderr, "Falha ao iniciar o SDL: %s\n", SDL_GetError());
    return false;
  }
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
#ifdef __APPLE__
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
#endif
  SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
  SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
  SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);

  const Uint32 flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
  // Tenta MSAA 4x; se o driver não suportar, tenta sem.
  for (int samples : {4, 0}) {
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, samples > 0 ? 1 : 0);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, samples);
    window_ = SDL_CreateWindow("Simulador Cardíaco 3D", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, opt_.width,
                               opt_.height, flags);
    if (window_) {
      gl_ = SDL_GL_CreateContext(window_);
      if (gl_) break;
      SDL_DestroyWindow(window_);
      window_ = nullptr;
    }
  }
  if (!window_ || !gl_) {
    std::fprintf(stderr, "Falha ao criar a janela/contexto OpenGL 3.3: %s\n", SDL_GetError());
    return false;
  }
  SDL_GL_MakeCurrent(window_, gl_);
  SDL_GL_SetSwapInterval(opt_.vsync && opt_.screenshotPath.empty() ? 1 : 0);

  if (!gladLoadGL(reinterpret_cast<GLADloadfunc>(SDL_GL_GetProcAddress))) {
    std::fprintf(stderr, "Falha ao carregar as funções do OpenGL.\n");
    return false;
  }
  int stencilBits = 0;
  SDL_GL_GetAttribute(SDL_GL_STENCIL_SIZE, &stencilBits);
  hasStencil_ = stencilBits >= 8;
  std::printf("OpenGL: %s | %s\n", reinterpret_cast<const char*>(glGetString(GL_VERSION)),
              reinterpret_cast<const char*>(glGetString(GL_RENDERER)));
  return true;
}

bool App::initImGui() {
  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImPlot::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

  int ww = 1, wh = 1, dw = 1, dh = 1;
  SDL_GetWindowSize(window_, &ww, &wh);
  SDL_GL_GetDrawableSize(window_, &dw, &dh);
  fbScale_ = static_cast<float>(dw) / static_cast<float>(std::max(ww, 1));
  uiScale_ = 1.0f;
#ifdef _WIN32
  float ddpi = 96.0f;
  if (SDL_GetDisplayDPI(0, &ddpi, nullptr, nullptr) == 0) uiScale_ = std::clamp(ddpi / 96.0f, 1.0f, 3.0f);
#endif

  // Fonte embutida (Roboto, Apache-2.0) com os caracteres latinos acentuados e símbolos usados na UI.
  static ImVector<ImWchar> ranges;
  ImFontGlyphRangesBuilder builder;
  builder.AddRanges(io.Fonts->GetGlyphRangesDefault());
  builder.AddText("•–—≤≥≈°×²³µ·");
  builder.BuildRanges(&ranges);
  ImFontConfig cfg;
  cfg.FontDataOwnedByAtlas = false;
  const float pixelSize = 15.0f * uiScale_ * fbScale_;
  io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(kRobotoMedium), static_cast<int>(kRobotoMedium_size),
                                 pixelSize, &cfg, ranges.Data);
  io.FontGlobalScale = 1.0f / fbScale_;

  ui::applyStyle(uiScale_);
  ui_.uiScale = uiScale_;
  ImGui_ImplSDL2_InitForOpenGL(window_, gl_);
  ImGui_ImplOpenGL3_Init("#version 330 core");
  return true;
}

void App::showLoadingFrame(const char* message) {
  ImGui_ImplOpenGL3_NewFrame();
  ImGui_ImplSDL2_NewFrame();
  ImGui::NewFrame();
  const ImVec2 ds = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowPos(ImVec2(ds.x * 0.5f, ds.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
  ImGui::Begin("##carregando", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_AlwaysAutoResize);
  ImGui::Text("%s", message);
  ImGui::End();
  ImGui::Render();
  int dw = 0, dh = 0;
  SDL_GL_GetDrawableSize(window_, &dw, &dh);
  glViewport(0, 0, dw, dh);
  glClearColor(0.04f, 0.05f, 0.08f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);
  ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
  SDL_GL_SwapWindow(window_);
}

bool App::buildScene() {
  showLoadingFrame("Gerando a anatomia 3D do coração...");
  HeartMeshOptions mo;
  mo.cell = opt_.meshCell;
  const auto t0 = std::chrono::steady_clock::now();
  mesh_ = buildHeartMesh(anatomy_, mo);
  const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  std::printf("Malha: %zu vértices, %zu triângulos (%.1f s)\n", mesh_.vertices.size(), mesh_.indices.size() / 3, secs);
  if (!renderer_.init(anatomy_, mesh_, hasStencil_)) return false;
  sim_ = std::make_unique<Simulation>();
  sim_->settle(10.0);
  particles_ = std::make_unique<FlowParticles>(anatomy_);
  camera_.reset(anatomy_.center());
  camera_.setDistance(31.0f);
  return true;
}

void App::applyInitialState() {
  if (opt_.preset >= 0) ui::applyPreset(ui_, opt_.preset);
  if (opt_.rhythm >= 0) {
    ui_.params.rhythm = static_cast<Rhythm>(std::clamp(opt_.rhythm, 0, static_cast<int>(Rhythm::Count) - 1));
    ui_.params.rate = rhythmInfo(ui_.params.rhythm).defaultRate;
  }
  if (opt_.rate > 0) ui_.params.rate = opt_.rate;
  if (opt_.valve >= 0)
    ui_.params.valve =
        static_cast<ValveCondition>(std::clamp(opt_.valve, 0, static_cast<int>(ValveCondition::Count) - 1));
  if (opt_.severity >= 0) ui_.params.valveSeverity = opt_.severity;
  ui_.clipEnabled = opt_.clip;
  ui_.clipPos = opt_.clipPos;
  ui_.clipAzimuth = opt_.clipAzimuth;
  ui_.clipElevation = opt_.clipElevation;
  ui_.showActivation = opt_.activation;
  ui_.showParticles = !opt_.noParticles;
  ui_.showLabels = !opt_.noLabels;
  ui_.opacity = opt_.opacity;
  ui_.plotTab = opt_.tab;
  ui_.requestTab = opt_.tab;
  ui_.selectedStructure = opt_.selectStructure;
  ui_.selectedValve = opt_.selectValve;
  if (opt_.yaw < 1e8f) camera_.setAngles(opt_.yaw, camera_.pitch());
  if (opt_.pitch < 1e8f) camera_.setAngles(camera_.yaw(), opt_.pitch);
  if (opt_.distance > 0) camera_.setDistance(opt_.distance);
  sim_->setParams(ui_.params);
  sim_->settle(8.0);
}

SceneState App::makeScene(const ViewportRect& vp, float fbScale, int pixelH) const {
  SceneState s;
  const float aspect = vp.w / std::max(vp.h, 1.0f);
  s.view = camera_.view();
  s.proj = camera_.projection(aspect);
  s.camPos = camera_.position();
  s.lightDir = camera_.lightDir();
  s.viewport = glm::ivec4(static_cast<int>(vp.x * fbScale),
                          static_cast<int>(static_cast<float>(pixelH) - (vp.y + vp.h) * fbScale),
                          static_cast<int>(vp.w * fbScale), static_cast<int>(vp.h * fbScale));
  s.clipEnabled = ui_.clipEnabled;
  {
    const float az = glm::radians(ui_.clipAzimuth), el = glm::radians(ui_.clipElevation);
    const vec3 n(std::cos(el) * std::sin(az), std::sin(el), std::cos(el) * std::cos(az));
    s.clipPlane = vec4(-n, glm::dot(n, anatomy_.center()) + ui_.clipPos);
  }
  s.opacity = ui_.opacity;
  s.showActivation = ui_.showActivation;
  s.showParticles = ui_.showParticles;
  s.showValves = ui_.showValves;
  s.showCoronaries = ui_.showCoronaries;

  const HemoSnapshot& h = sim_->hemo();
  const double vol[4] = {h.Vlv, h.Vrv, h.Vla, h.Vra};
  const double ref[4] = {HemodynamicModel::kRefLv, HemodynamicModel::kRefRv, HemodynamicModel::kRefLa,
                         HemodynamicModel::kRefRa};
  const double wall[4] = {140.0, 50.0, 22.0, 16.0};
  for (int i = 0; i < 4; ++i) {
    s.scaleInner[i] = static_cast<float>(std::cbrt(std::clamp(vol[i] / ref[i], 0.3, 1.5)));
    s.scaleOuter[i] = static_cast<float>(std::cbrt((vol[i] + wall[i]) / (ref[i] + wall[i])));
  }
  s.electrical = sim_->electrical();
  s.time = static_cast<float>(elapsed_);
  for (int v = 0; v < kValveCount; ++v)
    s.valveOpen[static_cast<std::size_t>(v)] = static_cast<float>(sim_->valveOpening()[static_cast<std::size_t>(v)]);
  s.selectedStructure = ui_.selectedStructure;
  s.selectedValve = ui_.selectedValve;
  s.pulse = 0.5f + 0.5f * std::sin(static_cast<float>(elapsed_) * 4.5f);
  return s;
}

std::vector<ui::LabelAnchor> App::labelAnchors(const SceneState& scene, float fbScale, int pixelH) const {
  struct Item {
    const char* text;
    vec3 pos;
    int structure;
  };
  static const Item items[] = {
      {"Ventrículo esquerdo", {3.9f, -2.4f, 1.8f}, 0},
      {"Ventrículo direito", {-2.7f, -1.8f, 3.8f}, 1},
      {"Átrio esquerdo", {3.2f, 4.6f, -2.6f}, 2},
      {"Átrio direito", {-5.7f, 2.6f, 0.6f}, 3},
      {"Aorta", {0.6f, 8.1f, -1.6f}, 4},
      {"Tronco pulmonar", {2.7f, 5.4f, 2.0f}, 5},
      {"V. cava superior", {-3.7f, 8.6f, -0.8f}, 6},
      {"V. cava inferior", {-3.3f, -3.9f, -1.2f}, 7},
      {"Veias pulmonares", {-6.3f, 3.5f, -4.2f}, 8},
  };
  std::vector<ui::LabelAnchor> out;
  const glm::mat4 vp = scene.proj * scene.view;
  for (const auto& it : items) {
    const vec4 c = vp * vec4(it.pos, 1.0f);
    ui::LabelAnchor a{it.text, vec2(0), false, it.structure};
    if (c.w > 0.1f) {
      const vec2 ndc(c.x / c.w, c.y / c.w);
      const float px =
          (static_cast<float>(scene.viewport.x) + (ndc.x * 0.5f + 0.5f) * static_cast<float>(scene.viewport.z)) /
          fbScale;
      const float py = (static_cast<float>(pixelH) - (static_cast<float>(scene.viewport.y) +
                                                      (ndc.y * 0.5f + 0.5f) * static_cast<float>(scene.viewport.w))) /
                       fbScale;
      a.screen = {px, py};
      a.valid = std::abs(ndc.x) < 1.0f && std::abs(ndc.y) < 1.0f;
    }
    out.push_back(a);
  }
  return out;
}

void App::pick(const ViewportRect& vp, float mx, float my) {
  const float nx = ((mx - vp.x) / vp.w) * 2.0f - 1.0f;
  const float ny = 1.0f - ((my - vp.y) / vp.h) * 2.0f;
  const glm::mat4 inv = glm::inverse(camera_.projection(vp.w / vp.h) * camera_.view());
  vec4 a = inv * vec4(nx, ny, -1.0f, 1.0f), b = inv * vec4(nx, ny, 1.0f, 1.0f);
  const vec3 origin = vec3(a) / a.w;
  const vec3 dir = glm::normalize(vec3(b) / b.w - origin);

  const SceneState scene = makeScene(vp, fbScale_, 1);
  auto clipped = [&](const vec3& p) {
    return scene.clipEnabled && glm::dot(vec3(scene.clipPlane), p) + scene.clipPlane.w < 0.0f;
  };

  // Valvas: discos no plano do anel
  float bestT = 1e9f;
  int bestValve = -1;
  for (int v = 0; v < kValveCount; ++v) {
    const ValveAnchor& va = anatomy_.valves()[static_cast<std::size_t>(v)];
    const float denom = glm::dot(dir, va.normal);
    if (std::abs(denom) < 1e-4f) continue;
    const float t = glm::dot(va.center - origin, va.normal) / denom;
    if (t <= 0.0f) continue;
    const vec3 p = origin + dir * t;
    if (glm::length(p - va.center) < va.radius * 1.2f && !clipped(p) && t < bestT) {
      bestT = t;
      bestValve = v;
    }
  }

  // Tecido: marcha de esferas sobre o campo de distância
  float t = std::max(0.0f, glm::dot(camera_.target() - origin, dir) - 22.0f);
  const float tEnd = t + 48.0f;
  int hitStructure = -1;
  float tissueT = 1e9f;
  for (int i = 0; i < 400 && t < tEnd; ++i) {
    const vec3 p = origin + dir * t;
    if (clipped(p)) {
      t += 0.10f;
      continue;
    }
    const float f = anatomy_.tissue(p);
    if (f < 0.02f) {
      tissueT = t;
      hitStructure = static_cast<int>(anatomy_.nearestStructure(p));
      break;
    }
    t += std::max(f * 0.85f, 0.03f);
  }

  if (bestValve >= 0 && bestT < tissueT + 0.6f) {
    ui_.selectedValve = bestValve;
    ui_.selectedStructure = -1;
  } else if (hitStructure >= 0) {
    ui_.selectedStructure = hitStructure;
    ui_.selectedValve = -1;
  } else {
    ui_.selectedStructure = -1;
    ui_.selectedValve = -1;
  }
}

void App::handleViewportInput(const ViewportRect& vp, const SceneState&) {
  ImGuiIO& io = ImGui::GetIO();
  const float mx = io.MousePos.x, my = io.MousePos.y;
  const bool inside = mx >= vp.x && mx < vp.x + vp.w && my >= vp.y && my < vp.y + vp.h;

  if (inside && !io.WantCaptureMouse && wheel_ != 0.0f) camera_.zoom(wheel_);
  wheel_ = 0.0f;

  if (inside && !io.WantCaptureMouse) {
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
      pressedInViewport_ = true;
      dragging_ = true;
      pressX_ = lastX_ = mx;
      pressY_ = lastY_ = my;
    }
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Right) || ImGui::IsMouseClicked(ImGuiMouseButton_Middle)) {
      panning_ = true;
      lastX_ = mx;
      lastY_ = my;
    }
  }
  if (dragging_ && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
    camera_.rotate(mx - lastX_, my - lastY_);
    lastX_ = mx;
    lastY_ = my;
  }
  if (panning_ && (ImGui::IsMouseDown(ImGuiMouseButton_Right) || ImGui::IsMouseDown(ImGuiMouseButton_Middle))) {
    camera_.pan(mx - lastX_, my - lastY_);
    lastX_ = mx;
    lastY_ = my;
  }
  if (ImGui::IsMouseReleased(ImGuiMouseButton_Left) && dragging_) {
    dragging_ = false;
    const float moved = std::hypot(mx - pressX_, my - pressY_);
    if (pressedInViewport_ && moved < 5.0f && inside) pick(vp, mx, my);
    pressedInViewport_ = false;
  }
  if (!ImGui::IsMouseDown(ImGuiMouseButton_Right) && !ImGui::IsMouseDown(ImGuiMouseButton_Middle)) panning_ = false;

  if (!io.WantTextInput) {
    if (ImGui::IsKeyPressed(ImGuiKey_Space, false)) ui_.playing = !ui_.playing;
    if (ImGui::IsKeyPressed(ImGuiKey_R, false)) ui_.requestCameraReset = true;
    if (ImGui::IsKeyPressed(ImGuiKey_C, false)) ui_.clipEnabled = !ui_.clipEnabled;
    if (ImGui::IsKeyPressed(ImGuiKey_A, false)) ui_.showActivation = !ui_.showActivation;
    if (ImGui::IsKeyPressed(ImGuiKey_P, false)) ui_.showParticles = !ui_.showParticles;
    if (ImGui::IsKeyPressed(ImGuiKey_L, false)) ui_.showLabels = !ui_.showLabels;
  }
}

bool App::processEvents() {
  SDL_Event e;
  while (SDL_PollEvent(&e)) {
    ImGui_ImplSDL2_ProcessEvent(&e);
    if (e.type == SDL_QUIT) return false;
    if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_CLOSE &&
        e.window.windowID == SDL_GetWindowID(window_))
      return false;
    if (e.type == SDL_MOUSEWHEEL) wheel_ += static_cast<float>(e.wheel.y);
  }
  return true;
}

void App::frame(double frameDt) {
  ImGui_ImplOpenGL3_NewFrame();
  ImGui_ImplSDL2_NewFrame();
  ImGui::NewFrame();

  int ww = 1, wh = 1, dw = 1, dh = 1;
  SDL_GetWindowSize(window_, &ww, &wh);
  SDL_GL_GetDrawableSize(window_, &dw, &dh);
  fbScale_ = static_cast<float>(dw) / static_cast<float>(std::max(ww, 1));

  viewport_ = ui::drawPanels(ui_, *sim_, static_cast<float>(ww), static_cast<float>(wh));

  // Pedidos vindos da interface
  if (ui_.requestRestart) {
    sim_ = std::make_unique<Simulation>();
    sim_->setParams(ui_.params);
    sim_->settle(8.0);
    ui_.requestRestart = false;
  }
  if (ui_.paramsChanged) {
    sim_->setParams(ui_.params);
    ui_.paramsChanged = false;
  }
  if (ui_.requestCameraReset) {
    camera_.reset(anatomy_.center());
    camera_.setDistance(31.0f);
    ui_.requestCameraReset = false;
  }
  if (ui_.requestViewPreset >= 0) {
    static constexpr float kYaw[] = {0.0f, 3.14159f, -1.5708f, 1.5708f, 0.0f};
    static constexpr float kPitch[] = {0.05f, 0.05f, 0.05f, 0.05f, 1.35f};
    camera_.setAngles(kYaw[ui_.requestViewPreset], kPitch[ui_.requestViewPreset]);
    ui_.requestViewPreset = -1;
  }

  // Avanço da simulação em tempo real
  double simDt = 0.0;
  if (ui_.playing) {
    simDt = std::min(frameDt, 0.05) * static_cast<double>(ui_.speed);
    sim_->advance(simDt);
  }
  elapsed_ += frameDt;

  SceneState scene = makeScene(viewport_, fbScale_, dh);
  particles_->update(simDt, sim_->hemo(), scene);
  handleViewportInput(viewport_, scene);
  scene = makeScene(viewport_, fbScale_, dh);

  glViewport(0, 0, dw, dh);
  glDisable(GL_SCISSOR_TEST);
  glClearColor(0.04f, 0.05f, 0.08f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
  renderer_.render(scene, particles_->vertices());

  ui::drawLabels(ui_, labelAnchors(scene, fbScale_, dh), viewport_);
  ui::drawViewportOverlay(ui_, *sim_, viewport_);

  ImGui::Render();
  glViewport(0, 0, dw, dh);
  ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void App::advanceOnly(double frameDt) {
  const double simDt = std::min(frameDt, 0.05) * static_cast<double>(ui_.speed);
  sim_->advance(simDt);
  elapsed_ += frameDt;
  int dw = 1, dh = 1;
  SDL_GL_GetDrawableSize(window_, &dw, &dh);
  const SceneState scene = makeScene(viewport_, fbScale_, dh);
  particles_->update(simDt, sim_->hemo(), scene);
}

bool App::saveScreenshot(const std::string& path, int w, int h) const {
  std::vector<unsigned char> px(static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadBuffer(GL_BACK);
  glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
  // O OpenGL entrega as linhas de baixo para cima.
  stbi_flip_vertically_on_write(1);
  for (std::size_t i = 3; i < px.size(); i += 4) px[i] = 255;
  return stbi_write_png(path.c_str(), w, h, 4, px.data(), w * 4) != 0;
}

int App::runScreenshot() {
  applyInitialState();
  const double step = 1.0 / 60.0;
  const int frames = static_cast<int>(opt_.simSeconds / step);
  int dw = 1, dh = 1;
  for (int i = 0; i < frames + 3; ++i) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) ImGui_ImplSDL2_ProcessEvent(&e);
    if (i == 1 && opt_.clickX >= 0.0f) pick(viewport_, opt_.clickX / fbScale_, opt_.clickY / fbScale_);
    if (i == frames && (opt_.waitVentSec >= 0.0 || opt_.waitAtrialSec >= 0.0)) {
      // Avança até o ponto desejado do ciclo elétrico (no máximo 4 s de simulação).
      for (int k = 0; k < 2000; ++k) {
        const ElectricalState& el = sim_->electrical();
        const bool vent = opt_.waitVentSec >= 0.0 && std::abs(el.ventT - opt_.waitVentSec) < 0.004;
        const bool atrial = opt_.waitAtrialSec >= 0.0 && std::abs(el.atrialT - opt_.waitAtrialSec) < 0.004;
        if (vent || atrial) break;
        sim_->advance(0.002);
      }
    }
    if (i < frames) {
      // Só o primeiro quadro (que calcula o layout) e os últimos são desenhados; os demais apenas simulam.
      if (i == 0 || i >= frames - 2)
        frame(step);
      else
        advanceOnly(step);
    } else {
      ui_.playing = false;
      frame(step);
    }
    SDL_GL_GetDrawableSize(window_, &dw, &dh);
    if (i == frames + 2) {
      const bool ok = saveScreenshot(opt_.screenshotPath, dw, dh);
      std::printf(ok ? "Captura salva em %s (%dx%d)\n" : "Falha ao salvar %s (%dx%d)\n", opt_.screenshotPath.c_str(),
                  dw, dh);
      return ok ? 0 : 1;
    }
    SDL_GL_SwapWindow(window_);
  }
  return 1;
}

int App::run() {
  if (!initWindow() || !initImGui() || !buildScene()) return 1;
  if (!opt_.screenshotPath.empty()) return runScreenshot();

  applyInitialState();
  lastCounter_ = SDL_GetPerformanceCounter();
  while (running_) {
    if (!processEvents()) break;
    const Uint64 now = SDL_GetPerformanceCounter();
    const double dt = static_cast<double>(now - lastCounter_) / static_cast<double>(SDL_GetPerformanceFrequency());
    lastCounter_ = now;
    frame(dt);
    SDL_GL_SwapWindow(window_);
  }
  return 0;
}

}  // namespace cardiac
