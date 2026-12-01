#include "ui/ui.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include <imgui.h>
#include <implot.h>

namespace cardiac::ui {

namespace {

const ImVec4 kGood(0.38f, 0.86f, 0.50f, 1.0f);
const ImVec4 kBad(1.00f, 0.47f, 0.36f, 1.0f);
const ImVec4 kMuted(0.62f, 0.67f, 0.74f, 1.0f);
const ImVec4 kAccent(0.35f, 0.72f, 1.00f, 1.0f);

constexpr float kLeftWidthBase = 330.0f;
constexpr float kRightWidthBase = 330.0f;
float g_uiScale = 1.0f;

float leftWidth() {
  return kLeftWidthBase * g_uiScale;
}
float rightWidth() {
  return kRightWidthBase * g_uiScale;
}
float bottomHeight(float windowH) {
  return std::clamp(windowH * 0.40f, 260.0f * g_uiScale, 420.0f * g_uiScale);
}
// Largura de cada um dos `n` botões lado a lado ocupando a linha inteira.
float buttonWidth(int n) {
  return (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x * static_cast<float>(n - 1)) /
         static_cast<float>(n);
}

// Linha da tabela de sinais vitais com faixa de referência.
void vitalRow(const char* label, double value, const char* fmt, const char* unit, double lo, double hi,
              bool applicable = true) {
  ImGui::TableNextRow();
  ImGui::TableSetColumnIndex(0);
  ImGui::TextUnformatted(label);
  ImGui::TableSetColumnIndex(1);
  if (!applicable) {
    ImGui::TextColored(kMuted, "--");
    ImGui::TableSetColumnIndex(2);
    return;
  }
  char buf[64];
  std::snprintf(buf, sizeof(buf), fmt, value);
  ImGui::Text("%s %s", buf, unit);
  ImGui::TableSetColumnIndex(2);
  if (value < lo)
    ImGui::TextColored(kBad, "baixo");
  else if (value > hi)
    ImGui::TextColored(kBad, "alto");
  else
    ImGui::TextColored(kGood, "normal");
}

void sectionHeader(const char* text) {
  ImGui::Spacing();
  ImGui::TextColored(kAccent, "%s", text);
  ImGui::Separator();
}

void helpMarker(const char* desc) {
  ImGui::SameLine();
  ImGui::TextDisabled("(?)");
  if (ImGui::IsItemHovered()) {
    ImGui::BeginTooltip();
    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 26.0f);
    ImGui::TextUnformatted(desc);
    ImGui::PopTextWrapPos();
    ImGui::EndTooltip();
  }
}

void drawControls(UiState& s, const Simulation& sim, float windowH) {
  ImGui::SetNextWindowPos(ImVec2(0, 0));
  ImGui::SetNextWindowSize(ImVec2(leftWidth(), windowH - bottomHeight(windowH)));
  ImGui::Begin("Controles", nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse);

  sectionHeader("Simulação");
  const float half = buttonWidth(2);
  if (ImGui::Button(s.playing ? "Pausar" : "Continuar", ImVec2(half, 0))) s.playing = !s.playing;
  ImGui::SameLine();
  if (ImGui::Button("Reiniciar", ImVec2(half, 0))) s.requestRestart = true;
  ImGui::SetNextItemWidth(-1);
  ImGui::SliderFloat("##velocidade", &s.speed, 0.1f, 2.0f, "Velocidade: %.2fx");

  sectionHeader("Predefinições clínicas");
  {
    const float w = buttonWidth(2);  // calculado antes do primeiro botão da linha
    for (int i = 0; i < kPresetCount; ++i) {
      if (i % 2 == 1) ImGui::SameLine();
      if (ImGui::Button(presetName(i), ImVec2(i == kPresetCount - 1 ? -1.0f : w, 0))) applyPreset(s, i);
    }
  }

  sectionHeader("Ritmo cardíaco");
  {
    const auto current = static_cast<int>(s.params.rhythm);
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##ritmo", rhythmInfo(s.params.rhythm).name)) {
      for (int i = 0; i < static_cast<int>(Rhythm::Count); ++i) {
        if (ImGui::Selectable(rhythmInfo(static_cast<Rhythm>(i)).name, i == current)) {
          s.params.rhythm = static_cast<Rhythm>(i);
          s.params.rate = rhythmInfo(s.params.rhythm).defaultRate;
          s.paramsChanged = true;
        }
      }
      ImGui::EndCombo();
    }
    const RhythmInfo& info = rhythmInfo(s.params.rhythm);
    if (s.params.rhythm == Rhythm::VentricularFibrillation) {
      ImGui::TextColored(kBad, "Sem atividade elétrica organizada (FC não se aplica).");
    }
    ImGui::BeginDisabled(s.params.rhythm == Rhythm::VentricularFibrillation);
    float rate = static_cast<float>(s.params.rate);
    ImGui::SetNextItemWidth(-1);
    const char* what =
        (s.params.rhythm == Rhythm::AtrialFibrillation || s.params.rhythm == Rhythm::VentricularTachycardia)
            ? "FC ventricular: %.0f bpm"
            : "FC atrial: %.0f bpm";
    if (s.params.rhythm != Rhythm::VentricularFibrillation &&
        ImGui::SliderFloat("##fc", &rate, static_cast<float>(std::max(info.minRate, 20.0)),
                           static_cast<float>(std::max(info.maxRate, 21.0)), what)) {
      s.params.rate = rate;
      s.paramsChanged = true;
    }
    ImGui::EndDisabled();
    ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
    ImGui::TextWrapped("%s", info.description);
    ImGui::PopStyleColor();
  }

  sectionHeader("Doença valvar");
  {
    const auto current = static_cast<int>(s.params.valve);
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##valva", valveConditionInfo(s.params.valve).name)) {
      for (int i = 0; i < static_cast<int>(ValveCondition::Count); ++i) {
        if (ImGui::Selectable(valveConditionInfo(static_cast<ValveCondition>(i)).name, i == current)) {
          s.params.valve = static_cast<ValveCondition>(i);
          s.paramsChanged = true;
        }
      }
      ImGui::EndCombo();
    }
    ImGui::BeginDisabled(s.params.valve == ValveCondition::Normal);
    float sev = static_cast<float>(s.params.valveSeverity);
    ImGui::SetNextItemWidth(-1);
    if (ImGui::SliderFloat("##gravidade", &sev, 0.0f, 1.0f, "Gravidade: %.2f")) {
      s.params.valveSeverity = sev;
      s.paramsChanged = true;
    }
    ImGui::EndDisabled();
    ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
    ImGui::TextWrapped("%s", valveConditionInfo(s.params.valve).description);
    ImGui::PopStyleColor();
  }

  sectionHeader("Condições hemodinâmicas");
  auto slider = [&](const char* id, double& v, float lo, float hi, const char* fmt, const char* tip) {
    float f = static_cast<float>(v);
    ImGui::SetNextItemWidth(-28);
    if (ImGui::SliderFloat(id, &f, lo, hi, fmt)) {
      v = f;
      s.paramsChanged = true;
    }
    helpMarker(tip);
  };
  slider("##contr", s.params.contractility, 0.3f, 2.0f, "Contratilidade: %.2fx",
         "Inotropismo: multiplica a elastância máxima dos ventrículos (Ees). Valores baixos simulam insuficiência "
         "cardíaca.");
  slider("##pre", s.params.preload, 0.5f, 1.5f, "Volemia (pré-carga): %.2fx",
         "Volume efetivo de sangue que retorna ao coração. Mais pré-carga aumenta o enchimento ventricular "
         "(Frank-Starling).");
  slider("##pos", s.params.afterload, 0.5f, 2.5f, "Resistência vascular (pós-carga): %.2fx",
         "Resistência vascular sistêmica. Valores altos elevam a pressão arterial e dificultam a ejeção do VE.");

  sectionHeader("Visualização");
  ImGui::Checkbox("Mapa de ativação elétrica", &s.showActivation);
  ImGui::Checkbox("Partículas de sangue", &s.showParticles);
  ImGui::Checkbox("Valvas", &s.showValves);
  ImGui::Checkbox("Coronárias", &s.showCoronaries);
  ImGui::Checkbox("Rótulos anatômicos", &s.showLabels);
  ImGui::SetNextItemWidth(-1);
  ImGui::SliderFloat("##opac", &s.opacity, 0.15f, 1.0f, "Opacidade do miocárdio: %.2f");

  sectionHeader("Plano de corte");
  ImGui::Checkbox("Ativar corte transversal", &s.clipEnabled);
  ImGui::BeginDisabled(!s.clipEnabled);
  ImGui::SetNextItemWidth(-1);
  ImGui::SliderFloat("##cpos", &s.clipPos, -6.0f, 6.0f, "Posição: %.1f cm");
  ImGui::SetNextItemWidth(-1);
  ImGui::SliderFloat("##caz", &s.clipAzimuth, -180.0f, 180.0f, "Azimute: %.0f°");
  ImGui::SetNextItemWidth(-1);
  ImGui::SliderFloat("##cel", &s.clipElevation, -89.0f, 89.0f, "Elevação: %.0f°");
  ImGui::EndDisabled();

  sectionHeader("Câmera");
  const float third = buttonWidth(3);
  if (ImGui::Button("Anterior", ImVec2(third, 0))) s.requestViewPreset = 0;
  ImGui::SameLine();
  if (ImGui::Button("Posterior", ImVec2(third, 0))) s.requestViewPreset = 1;
  ImGui::SameLine();
  if (ImGui::Button("Superior", ImVec2(third, 0))) s.requestViewPreset = 4;
  if (ImGui::Button("Esquerda", ImVec2(third, 0))) s.requestViewPreset = 2;
  ImGui::SameLine();
  if (ImGui::Button("Direita", ImVec2(third, 0))) s.requestViewPreset = 3;
  ImGui::SameLine();
  if (ImGui::Button("Reiniciar vista", ImVec2(third, 0))) s.requestCameraReset = true;

  ImGui::Spacing();
  if (ImGui::Button(s.showHelp ? "Ocultar ajuda" : "Ajuda e atalhos", ImVec2(-1, 0))) s.showHelp = !s.showHelp;
  if (s.showHelp) {
    ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
    ImGui::TextWrapped(
        "Arraste com o botão esquerdo para girar; botão direito ou do meio para mover; roda para aproximar. "
        "Clique em uma câmara, vaso ou valva para ver seus dados.\n"
        "Atalhos: Espaço pausa; R reinicia a câmera; C liga o corte; A liga o mapa elétrico; P as partículas; L os "
        "rótulos.");
    ImGui::PopStyleColor();
  }
  (void)sim;
  ImGui::End();
}

void drawInfo(UiState& s, const Simulation& sim, float windowW, float windowH) {
  ImGui::SetNextWindowPos(ImVec2(windowW - rightWidth(), 0));
  ImGui::SetNextWindowSize(ImVec2(rightWidth(), windowH - bottomHeight(windowH)));
  ImGui::Begin("Indicadores", nullptr,
               ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse);

  const Vitals& v = sim.vitals();
  sectionHeader("Sinais vitais");
  if (ImGui::BeginTable("##vitais", 3, ImGuiTableFlags_SizingStretchProp)) {
    ImGui::TableSetupColumn("a", ImGuiTableColumnFlags_WidthStretch, 1.5f);
    ImGui::TableSetupColumn("b", ImGuiTableColumnFlags_WidthStretch, 1.3f);
    ImGui::TableSetupColumn("c", ImGuiTableColumnFlags_WidthStretch, 0.7f);
    const bool beating = !v.circulatoryArrest || v.heartRate > 0.0;
    vitalRow("Freq. cardíaca", v.heartRate, "%.0f", "bpm", 60, 100, beating);
    vitalRow("PA sistólica", v.systolic, "%.0f", "mmHg", 90, 140);
    vitalRow("PA diastólica", v.diastolic, "%.0f", "mmHg", 60, 90);
    vitalRow("PA média", v.meanArterial, "%.0f", "mmHg", 70, 105);
    vitalRow("Débito cardíaco", v.cardiacOutput, "%.1f", "L/min", 4.0, 8.0, beating);
    vitalRow("Volume sistólico", v.strokeVolume, "%.0f", "mL", 55, 100, beating);
    vitalRow("Fração de ejeção", v.ejectionFraction, "%.0f", "%", 52, 72, beating);
    vitalRow("VDF do VE", v.edv, "%.0f", "mL", 70, 160, beating);
    vitalRow("VSF do VE", v.esv, "%.0f", "mL", 25, 70, beating);
    vitalRow("Pressão venosa central", v.cvp, "%.1f", "mmHg", 2, 8);
    vitalRow("PAP média", v.meanPap, "%.1f", "mmHg", 9, 20);
    vitalRow("PAE média", v.meanLap, "%.1f", "mmHg", 4, 12);
    const bool hasPr = v.prInterval > 0.0;
    vitalRow("Intervalo PR", v.prInterval * 1000.0, "%.0f", "ms", 120, 200, hasPr);
    vitalRow("Duração do QRS", v.qrsDuration * 1000.0, "%.0f", "ms", 70, 110, beating);
    ImGui::EndTable();
  }

  sectionHeader("Estrutura selecionada");
  const HemoSnapshot& h = sim.hemo();
  const ChamberDrive& d = sim.drive();
  if (s.selectedValve >= 0) {
    const auto valve = static_cast<Valve>(s.selectedValve);
    ImGui::TextColored(kAccent, "%s", valveName(valve));
    double flow = 0, dp = 0;
    const char* desc = "";
    switch (valve) {
      case Valve::Mitral:
        flow = h.Qmv;
        dp = h.Pla - h.Plv;
        desc =
            "Separa o átrio esquerdo do ventrículo esquerdo. Abre na diástole (enchimento) e fecha na sístole (som "
            "B1).";
        break;
      case Valve::Aortic:
        flow = h.Qav;
        dp = h.Plv - h.Pao;
        desc =
            "Valva semilunar de três cúspides entre o VE e a aorta. Abre na ejeção e fecha ao fim da sístole (som B2).";
        break;
      case Valve::Tricuspid:
        flow = h.Qtv;
        dp = h.Pra - h.Prv;
        desc = "Separa o átrio direito do ventrículo direito; tem três folhetos.";
        break;
      case Valve::Pulmonary:
        flow = h.Qpv;
        dp = h.Prv - h.Ppa;
        desc = "Valva semilunar entre o VD e o tronco pulmonar.";
        break;
      default:
        break;
    }
    const double open = sim.valveOpening()[static_cast<std::size_t>(s.selectedValve)];
    ImGui::TextWrapped("%s", desc);
    ImGui::Text("Estado: %s (%.0f%% aberta)", open > 0.5 ? "ABERTA" : "FECHADA", open * 100.0);
    ImGui::Text("Fluxo: %.0f mL/s", flow);
    ImGui::Text("Gradiente de pressão: %.1f mmHg", dp);
    const auto idx = static_cast<std::size_t>(s.selectedValve);
    const ValveDisease vd = makeValveDisease(s.params.valve, s.params.valveSeverity);
    if (vd.stenosis[idx] > 0.0) ImGui::TextColored(kBad, "Estenose (gravidade %.2f)", vd.stenosis[idx]);
    if (vd.regurgitation[idx] > 0.0) ImGui::TextColored(kBad, "Insuficiência (gravidade %.2f)", vd.regurgitation[idx]);
  } else if (s.selectedStructure >= 0) {
    const auto st = static_cast<Structure>(s.selectedStructure);
    ImGui::TextColored(kAccent, "%s", structureName(st));
    ImGui::TextWrapped("%s", structureDescription(st));
    ImGui::Spacing();
    auto chamber = [&](double vol, double p, double e) {
      ImGui::Text("Volume: %.0f mL", vol);
      ImGui::Text("Pressão: %.1f mmHg", p);
      ImGui::Text("Fase: %s (ativação %.0f%%)", e > 0.15 ? "SÍSTOLE" : "DIÁSTOLE", e * 100.0);
    };
    switch (st) {
      case Structure::LeftVentricle:
        chamber(h.Vlv, h.Plv, d.lv);
        break;
      case Structure::RightVentricle:
        chamber(h.Vrv, h.Prv, d.rv);
        break;
      case Structure::LeftAtrium:
        chamber(h.Vla, h.Pla, d.la);
        break;
      case Structure::RightAtrium:
        chamber(h.Vra, h.Pra, d.ra);
        break;
      case Structure::Aorta:
        ImGui::Text("Pressão: %.0f mmHg", h.Pao);
        ImGui::Text("Fluxo sistêmico: %.0f mL/s", h.Qsys);
        break;
      case Structure::PulmonaryArtery:
        ImGui::Text("Pressão: %.1f mmHg", h.Ppa);
        ImGui::Text("Fluxo pulmonar: %.0f mL/s", h.Qpul);
        break;
      case Structure::SuperiorVenaCava:
      case Structure::InferiorVenaCava:
        ImGui::Text("Pressão venosa: %.1f mmHg", h.Psv);
        ImGui::Text("Retorno venoso: %.0f mL/s", h.Qvr);
        break;
      case Structure::PulmonaryVeins:
        ImGui::Text("Pressão: %.1f mmHg", h.Ppv);
        ImGui::Text("Fluxo: %.0f mL/s", h.Qpvr);
        break;
      default:
        break;
    }
  } else {
    ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
    ImGui::TextWrapped(
        "Clique em uma câmara, vaso ou valva na vista 3D para ver sua função e seus valores em tempo real.");
    ImGui::PopStyleColor();
  }
  ImGui::End();
}

// Estilo comum dos gráficos de sinais (fundo escuro, grade discreta).
void pushPlotStyle() {
  ImPlot::PushStyleColor(ImPlotCol_PlotBg, ImVec4(0.03f, 0.05f, 0.06f, 1.0f));
  ImPlot::PushStyleColor(ImPlotCol_FrameBg, ImVec4(0, 0, 0, 0));
  ImPlot::PushStyleColor(ImPlotCol_AxisGrid, ImVec4(0.20f, 0.35f, 0.25f, 0.45f));
  ImPlot::PushStyleVar(ImPlotStyleVar_PlotPadding, ImVec2(4, 2));
}
void popPlotStyle() {
  ImPlot::PopStyleVar();
  ImPlot::PopStyleColor(3);
}

constexpr ImPlotFlags kPlotFlags =
    ImPlotFlags_NoTitle | ImPlotFlags_NoMenus | ImPlotFlags_NoMouseText | ImPlotFlags_NoInputs;
constexpr ImPlotAxisFlags kXFlags = ImPlotAxisFlags_NoTickLabels | ImPlotAxisFlags_NoLabel;

// Região do histórico (últimos `seconds` segundos), em ordem cronológica.
struct Window {
  std::size_t first = 0, count = 0;
};
Window lastSeconds(const History& h, double seconds) {
  const std::size_t n = h.size();
  const std::size_t cnt = std::min(n, static_cast<std::size_t>(seconds / kSampleDt));
  return {n - cnt, cnt};
}

// Copia uma grandeza da janela para vetores contíguos (x = tempo, y = valor).
struct Series {
  std::vector<float> x, y;
  template <class Getter>
  void collect(const History& h, const Window& w, Getter get) {
    x.resize(w.count);
    y.resize(w.count);
    for (std::size_t i = 0; i < w.count; ++i) {
      const Sample& smp = h.at(w.first + i);
      x[i] = smp.t;
      y[i] = get(smp);
    }
  }
  int size() const { return static_cast<int>(x.size()); }
};

void drawEcg(const Simulation& sim, float height) {
  const History& hist = sim.history();
  const Window w = lastSeconds(hist, 4.0);
  const double t1 = sim.time();
  const double t0 = t1 - 4.0;
  static Series series;
  pushPlotStyle();
  if (ImPlot::BeginSubplots("##ecg12", 3, 4, ImVec2(-1, height),
                            ImPlotSubplotFlags_NoTitle | ImPlotSubplotFlags_NoMenus | ImPlotSubplotFlags_NoResize |
                                ImPlotSubplotFlags_LinkAllX | ImPlotSubplotFlags_ColMajor)) {
    for (int lead = 0; lead < kLeadCount; ++lead) {
      char id[16];
      std::snprintf(id, sizeof(id), "##l%d", lead);
      if (ImPlot::BeginPlot(id, ImVec2(-1, -1), kPlotFlags)) {
        ImPlot::SetupAxes(nullptr, nullptr, kXFlags | ImPlotAxisFlags_NoGridLines, ImPlotAxisFlags_NoTickLabels);
        ImPlot::SetupAxisLimits(ImAxis_X1, t0, t1, ImPlotCond_Always);
        const bool precordial = lead >= LeadV1;
        ImPlot::SetupAxisLimits(ImAxis_Y1, precordial ? -2.2 : -1.4, precordial ? 2.6 : 1.7, ImPlotCond_Always);
        ImPlot::SetNextLineStyle(ImVec4(0.30f, 1.0f, 0.45f, 1.0f), 1.6f);
        if (w.count > 1) {
          series.collect(hist, w, [lead](const Sample& smp) { return smp.ecg[static_cast<std::size_t>(lead)]; });
          ImPlot::PlotLine("##ecg", series.x.data(), series.y.data(), series.size());
        }
        ImPlot::PlotText(leadName(lead), t0 + 0.12, precordial ? 2.1 : 1.35, ImVec2(0, 0));
        ImPlot::EndPlot();
      }
    }
    ImPlot::EndSubplots();
  }
  popPlotStyle();
}

void drawWiggers(const Simulation& sim, float height) {
  const History& hist = sim.history();
  const Window w = lastSeconds(hist, 4.0);
  const double t1 = sim.time();
  const double t0 = t1 - 4.0;
  static Series a, b, c;
  constexpr ImPlotFlags kFlags = kPlotFlags;
  pushPlotStyle();
  if (ImPlot::BeginSubplots("##wig", 4, 1, ImVec2(-1, height),
                            ImPlotSubplotFlags_NoTitle | ImPlotSubplotFlags_NoMenus | ImPlotSubplotFlags_NoResize |
                                ImPlotSubplotFlags_LinkAllX)) {
    if (ImPlot::BeginPlot("##w1", ImVec2(-1, -1), kFlags)) {
      ImPlot::SetupAxes(nullptr, "mV", kXFlags, 0);
      ImPlot::SetupAxisLimits(ImAxis_X1, t0, t1, ImPlotCond_Always);
      ImPlot::SetupAxisLimits(ImAxis_Y1, -0.6, 1.6, ImPlotCond_Always);
      ImPlot::SetupLegend(ImPlotLocation_NorthEast);
      if (w.count > 1) {
        a.collect(hist, w, [](const Sample& s) { return s.ecg[LeadII]; });
        ImPlot::SetNextLineStyle(ImVec4(0.30f, 1.0f, 0.45f, 1), 1.6f);
        ImPlot::PlotLine("ECG (DII)", a.x.data(), a.y.data(), a.size());
      }
      ImPlot::EndPlot();
    }
    if (ImPlot::BeginPlot("##w2", ImVec2(-1, -1), kFlags)) {
      ImPlot::SetupAxes(nullptr, "mmHg", kXFlags, 0);
      ImPlot::SetupAxisLimits(ImAxis_X1, t0, t1, ImPlotCond_Always);
      ImPlot::SetupAxisLimits(ImAxis_Y1, -5, 165, ImPlotCond_Always);
      ImPlot::SetupLegend(ImPlotLocation_NorthEast, ImPlotLegendFlags_Horizontal);
      if (w.count > 1) {
        a.collect(hist, w, [](const Sample& s) { return s.Pao; });
        b.collect(hist, w, [](const Sample& s) { return s.Plv; });
        c.collect(hist, w, [](const Sample& s) { return s.Pla; });
        ImPlot::SetNextLineStyle(ImVec4(1.0f, 0.35f, 0.30f, 1), 1.8f);
        ImPlot::PlotLine("Aorta", a.x.data(), a.y.data(), a.size());
        ImPlot::SetNextLineStyle(ImVec4(1.0f, 0.80f, 0.25f, 1), 1.8f);
        ImPlot::PlotLine("Ventrículo esquerdo", b.x.data(), b.y.data(), b.size());
        ImPlot::SetNextLineStyle(ImVec4(0.45f, 0.80f, 1.0f, 1), 1.8f);
        ImPlot::PlotLine("Átrio esquerdo", c.x.data(), c.y.data(), c.size());
      }
      ImPlot::EndPlot();
    }
    if (ImPlot::BeginPlot("##w3", ImVec2(-1, -1), kFlags)) {
      ImPlot::SetupAxes(nullptr, "mL", kXFlags, 0);
      ImPlot::SetupAxisLimits(ImAxis_X1, t0, t1, ImPlotCond_Always);
      ImPlot::SetupAxisLimits(ImAxis_Y1, 20, 180, ImPlotCond_Always);
      ImPlot::SetupLegend(ImPlotLocation_NorthEast);
      if (w.count > 1) {
        a.collect(hist, w, [](const Sample& s) { return s.Vlv; });
        ImPlot::SetNextLineStyle(ImVec4(0.75f, 0.55f, 1.0f, 1), 1.8f);
        ImPlot::PlotLine("Volume do VE", a.x.data(), a.y.data(), a.size());
      }
      ImPlot::EndPlot();
    }
    if (ImPlot::BeginPlot("##w4", ImVec2(-1, -1), kFlags)) {
      ImPlot::SetupAxes("tempo (s)", "mL/s", ImPlotAxisFlags_NoTickLabels, 0);
      ImPlot::SetupAxisLimits(ImAxis_X1, t0, t1, ImPlotCond_Always);
      ImPlot::SetupAxisLimits(ImAxis_Y1, -250, 700, ImPlotCond_Always);
      ImPlot::SetupLegend(ImPlotLocation_NorthEast, ImPlotLegendFlags_Horizontal);
      if (w.count > 1) {
        a.collect(hist, w, [](const Sample& s) { return s.Qao; });
        b.collect(hist, w, [](const Sample& s) { return s.Qmv; });
        ImPlot::SetNextLineStyle(ImVec4(1.0f, 0.35f, 0.30f, 1), 1.6f);
        ImPlot::PlotLine("Fluxo aórtico", a.x.data(), a.y.data(), a.size());
        ImPlot::SetNextLineStyle(ImVec4(0.45f, 0.80f, 1.0f, 1), 1.6f);
        ImPlot::PlotLine("Fluxo mitral", b.x.data(), b.y.data(), b.size());
      }
      ImPlot::EndPlot();
    }
    ImPlot::EndSubplots();
  }
  popPlotStyle();
}

void drawPvLoops(const Simulation& sim, float height) {
  const History& hist = sim.history();
  const Window w = lastSeconds(hist, 3.0);
  static Series loop;
  const HemoParams& hp = sim.model().params();
  const double contr = sim.params().contractility;

  pushPlotStyle();
  if (ImPlot::BeginSubplots("##pv", 1, 2, ImVec2(-1, height),
                            ImPlotSubplotFlags_NoTitle | ImPlotSubplotFlags_NoMenus | ImPlotSubplotFlags_NoResize)) {
    for (int ventricle = 0; ventricle < 2; ++ventricle) {
      const bool left = (ventricle == 0);
      const Chamber& c = left ? hp.lv : hp.rv;
      char id[16];
      std::snprintf(id, sizeof(id), "##pv%d", ventricle);
      if (ImPlot::BeginPlot(id, ImVec2(-1, -1), kPlotFlags | ImPlotFlags_NoInputs)) {
        ImPlot::SetupAxes("Volume (mL)", "mmHg", 0, 0);
        ImPlot::SetupAxisLimits(ImAxis_X1, 0, 200, ImPlotCond_Always);
        ImPlot::SetupAxisLimits(ImAxis_Y1, 0, left ? 180 : 60, ImPlotCond_Always);
        // Referências: ESPVR (reta) e EDPVR (exponencial)
        std::vector<float> vx, pes, ped;
        for (int i = 0; i <= 60; ++i) {
          const double v = 200.0 * i / 60.0;
          const double x = std::max(v - c.V0, 0.0);
          vx.push_back(static_cast<float>(v));
          pes.push_back(static_cast<float>(c.Ees * contr * x));
          // mesma curva do modelo: exponencial até a = 6 e continuação linear (pericárdio)
          const double a = c.lambda * x;
          const double passive =
              a < 6.0 ? c.P0 * (std::exp(a) - 1.0) : c.P0 * (std::exp(6.0) - 1.0 + std::exp(6.0) * (a - 6.0));
          ped.push_back(static_cast<float>(passive));
        }
        ImPlot::SetNextLineStyle(ImVec4(0.60f, 0.60f, 0.65f, 0.7f), 1.2f);
        ImPlot::PlotLine("ESPVR", vx.data(), pes.data(), static_cast<int>(vx.size()));
        ImPlot::SetNextLineStyle(ImVec4(0.45f, 0.65f, 0.85f, 0.7f), 1.2f);
        ImPlot::PlotLine("EDPVR", vx.data(), ped.data(), static_cast<int>(vx.size()));
        if (w.count > 1) {
          // x = volume, y = pressão (a série usa o campo y para a pressão e x para o volume)
          loop.x.resize(w.count);
          loop.y.resize(w.count);
          for (std::size_t i = 0; i < w.count; ++i) {
            const Sample& smp = hist.at(w.first + i);
            loop.x[i] = left ? smp.Vlv : smp.Vrv;
            loop.y[i] = left ? smp.Plv : smp.Prv;
          }
          ImPlot::SetNextLineStyle(left ? ImVec4(1.0f, 0.80f, 0.25f, 1) : ImVec4(0.45f, 0.75f, 1.0f, 1), 2.2f);
          ImPlot::PlotLine("Alça P-V", loop.x.data(), loop.y.data(), loop.size());
          const float cx = left ? static_cast<float>(sim.hemo().Vlv) : static_cast<float>(sim.hemo().Vrv);
          const float cy = left ? static_cast<float>(sim.hemo().Plv) : static_cast<float>(sim.hemo().Prv);
          ImPlot::SetNextMarkerStyle(ImPlotMarker_Circle, 7, ImVec4(1, 1, 1, 1), -1, ImVec4(1, 1, 1, 1));
          ImPlot::PlotScatter("Atual", &cx, &cy, 1);
        }
        ImPlot::PlotText(left ? "Ventrículo esquerdo" : "Ventrículo direito", 100, left ? 168 : 56, ImVec2(0, 0));
        ImPlot::EndPlot();
      }
    }
    ImPlot::EndSubplots();
  }
  popPlotStyle();
}

void drawPlots(UiState& s, const Simulation& sim, float windowW, float windowH) {
  const float h = bottomHeight(windowH);
  ImGui::SetNextWindowPos(ImVec2(0, windowH - h));
  ImGui::SetNextWindowSize(ImVec2(windowW, h));
  ImGui::Begin(
      "Sinais", nullptr,
      ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar);
  if (ImGui::BeginTabBar("##abas")) {
    const char* names[] = {"ECG de 12 derivações", "Diagrama de Wiggers", "Alça pressão-volume"};
    for (int i = 0; i < 3; ++i) {
      const ImGuiTabItemFlags tabFlags = (s.requestTab == i) ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None;
      if (ImGui::BeginTabItem(names[i], nullptr, tabFlags)) {
        s.plotTab = i;
        const float avail = ImGui::GetContentRegionAvail().y - 2.0f;
        if (i == 0)
          drawEcg(sim, avail);
        else if (i == 1)
          drawWiggers(sim, avail);
        else
          drawPvLoops(sim, avail);
        ImGui::EndTabItem();
      }
    }
    ImGui::EndTabBar();
  }
  s.requestTab = -1;
  ImGui::End();
}

}  // namespace

void applyStyle(float scale) {
  ImGui::StyleColorsDark();
  ImGuiStyle& st = ImGui::GetStyle();
  st.WindowRounding = 4.0f;
  st.FrameRounding = 3.0f;
  st.GrabRounding = 3.0f;
  st.TabRounding = 3.0f;
  st.WindowBorderSize = 1.0f;
  st.FramePadding = ImVec2(6, 3);
  st.ItemSpacing = ImVec2(8, 5);
  ImVec4* c = st.Colors;
  c[ImGuiCol_WindowBg] = ImVec4(0.07f, 0.09f, 0.12f, 0.98f);
  c[ImGuiCol_ChildBg] = ImVec4(0.07f, 0.09f, 0.12f, 0.98f);
  c[ImGuiCol_Border] = ImVec4(0.18f, 0.22f, 0.28f, 1.0f);
  c[ImGuiCol_FrameBg] = ImVec4(0.12f, 0.15f, 0.20f, 1.0f);
  c[ImGuiCol_FrameBgHovered] = ImVec4(0.17f, 0.22f, 0.30f, 1.0f);
  c[ImGuiCol_Button] = ImVec4(0.14f, 0.30f, 0.46f, 1.0f);
  c[ImGuiCol_ButtonHovered] = ImVec4(0.20f, 0.42f, 0.64f, 1.0f);
  c[ImGuiCol_ButtonActive] = ImVec4(0.12f, 0.50f, 0.80f, 1.0f);
  c[ImGuiCol_SliderGrab] = ImVec4(0.35f, 0.72f, 1.00f, 1.0f);
  c[ImGuiCol_SliderGrabActive] = ImVec4(0.55f, 0.82f, 1.00f, 1.0f);
  c[ImGuiCol_CheckMark] = ImVec4(0.35f, 0.82f, 1.00f, 1.0f);
  c[ImGuiCol_Header] = ImVec4(0.16f, 0.32f, 0.50f, 1.0f);
  c[ImGuiCol_Tab] = ImVec4(0.11f, 0.15f, 0.21f, 1.0f);
  c[ImGuiCol_TabSelected] = ImVec4(0.16f, 0.34f, 0.54f, 1.0f);
  c[ImGuiCol_TabHovered] = ImVec4(0.22f, 0.44f, 0.68f, 1.0f);
  st.ScaleAllSizes(scale);
}

const char* presetName(int i) {
  static constexpr const char* kNames[kPresetCount] = {
      "Normal",         "Estenose aórtica",        "Insuf. mitral",
      "Insuf. aórtica", "Estenose mitral",         "Fibrilação atrial",
      "BAV total",      "Taquicardia ventricular", "Fibrilação ventricular (parada)"};
  return kNames[std::clamp(i, 0, kPresetCount - 1)];
}

void applyPreset(UiState& s, int index) {
  s.params = SimParams{};
  switch (index) {
    case 1:
      s.params.valve = ValveCondition::AorticStenosis;
      s.params.valveSeverity = 0.85;
      break;
    case 2:
      s.params.valve = ValveCondition::MitralRegurgitation;
      s.params.valveSeverity = 0.8;
      break;
    case 3:
      s.params.valve = ValveCondition::AorticRegurgitation;
      s.params.valveSeverity = 0.8;
      break;
    case 4:
      s.params.valve = ValveCondition::MitralStenosis;
      s.params.valveSeverity = 0.8;
      break;
    case 5:
      s.params.rhythm = Rhythm::AtrialFibrillation;
      break;
    case 6:
      s.params.rhythm = Rhythm::AvBlock3;
      break;
    case 7:
      s.params.rhythm = Rhythm::VentricularTachycardia;
      break;
    case 8:
      s.params.rhythm = Rhythm::VentricularFibrillation;
      break;
    default:
      break;
  }
  s.params.rate = rhythmInfo(s.params.rhythm).defaultRate;
  s.paramsChanged = true;
}

ViewportRect drawPanels(UiState& state, const Simulation& sim, float windowW, float windowH) {
  g_uiScale = state.uiScale;
  drawControls(state, sim, windowH);
  drawInfo(state, sim, windowW, windowH);
  drawPlots(state, sim, windowW, windowH);
  ViewportRect vp;
  vp.x = leftWidth();
  vp.y = 0;
  vp.w = std::max(windowW - leftWidth() - rightWidth(), 100.0f);
  vp.h = std::max(windowH - bottomHeight(windowH), 100.0f);
  return vp;
}

void drawLabels(const UiState& state, const std::vector<LabelAnchor>& anchors, const ViewportRect& vp) {
  if (!state.showLabels) return;
  ImDrawList* dl = ImGui::GetForegroundDrawList();
  dl->PushClipRect(ImVec2(vp.x, vp.y), ImVec2(vp.x + vp.w, vp.y + vp.h), true);
  for (const auto& a : anchors) {
    if (!a.valid) continue;
    const ImVec2 sz = ImGui::CalcTextSize(a.text);
    const ImVec2 p(a.screen.x - sz.x * 0.5f, a.screen.y - sz.y * 0.5f);
    const bool sel = (a.structure >= 0 && a.structure == state.selectedStructure);
    dl->AddRectFilled(ImVec2(p.x - 4, p.y - 2), ImVec2(p.x + sz.x + 4, p.y + sz.y + 2),
                      sel ? IM_COL32(20, 90, 140, 235) : IM_COL32(10, 14, 20, 190), 3.0f);
    dl->AddRect(ImVec2(p.x - 4, p.y - 2), ImVec2(p.x + sz.x + 4, p.y + sz.y + 2),
                sel ? IM_COL32(90, 200, 255, 255) : IM_COL32(90, 110, 130, 200), 3.0f);
    dl->AddText(p, IM_COL32(235, 240, 245, 255), a.text);
  }
  dl->PopClipRect();
}

void drawViewportOverlay(const UiState& state, const Simulation& sim, const ViewportRect& vp) {
  ImDrawList* dl = ImGui::GetForegroundDrawList();
  dl->PushClipRect(ImVec2(vp.x, vp.y), ImVec2(vp.x + vp.w, vp.y + vp.h), true);
  const float pad = 12.0f;

  // Título e ritmo atual
  char buf[256];
  std::snprintf(buf, sizeof(buf), "%s  |  %s", rhythmInfo(state.params.rhythm).name,
                valveConditionInfo(state.params.valve).name);
  dl->AddText(ImVec2(vp.x + pad, vp.y + pad), IM_COL32(220, 230, 240, 255), buf);
  std::snprintf(buf, sizeof(buf), "Tempo de simulação: %.1f s%s", sim.time(), state.playing ? "" : "  (pausado)");
  dl->AddText(ImVec2(vp.x + pad, vp.y + pad + ImGui::GetTextLineHeightWithSpacing()), IM_COL32(150, 165, 180, 255),
              buf);

  // Banner de parada circulatória
  if (sim.vitals().circulatoryArrest && sim.params().rhythm == Rhythm::VentricularFibrillation) {
    const char* msg = "PARADA CIRCULATÓRIA - sem débito cardíaco";
    const ImVec2 sz = ImGui::CalcTextSize(msg);
    const ImVec2 p(vp.x + vp.w * 0.5f - sz.x * 0.5f, vp.y + pad);
    dl->AddRectFilled(ImVec2(p.x - 10, p.y - 5), ImVec2(p.x + sz.x + 10, p.y + sz.y + 5), IM_COL32(150, 20, 20, 230),
                      4.0f);
    dl->AddText(p, IM_COL32(255, 235, 235, 255), msg);
  }

  // Dica para ver o sangue circulando
  if (state.showParticles && !state.clipEnabled && state.opacity > 0.9f) {
    const char* hint = "Dica: ative o corte transversal (tecla C) ou reduza a opacidade para ver o sangue circulando.";
    const ImVec2 sz = ImGui::CalcTextSize(hint);
    dl->AddText(ImVec2(vp.x + vp.w * 0.5f - sz.x * 0.5f, vp.y + vp.h - pad - sz.y), IM_COL32(170, 190, 210, 230), hint);
  }

  // Legenda
  float y = vp.y + vp.h - pad - ImGui::GetTextLineHeightWithSpacing();
  auto legend = [&](ImU32 color, const char* text) {
    dl->AddCircleFilled(ImVec2(vp.x + pad + 6, y + ImGui::GetTextLineHeight() * 0.5f), 5.0f, color);
    dl->AddText(ImVec2(vp.x + pad + 18, y), IM_COL32(190, 200, 212, 255), text);
    y -= ImGui::GetTextLineHeightWithSpacing();
  };
  if (state.showActivation) {
    legend(IM_COL32(255, 220, 46, 255), "Miocárdio despolarizado");
    legend(IM_COL32(26, 51, 140, 255), "Miocárdio em repouso");
  }
  if (state.showParticles) {
    legend(IM_COL32(60, 115, 255, 255), "Sangue desoxigenado");
    legend(IM_COL32(255, 46, 30, 255), "Sangue oxigenado");
  }
  dl->PopClipRect();
}

}  // namespace cardiac::ui
