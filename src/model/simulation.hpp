// Orquestra o modelo elétrico (ritmo + ECG) e o modelo hemodinâmico.
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "model/ecg.hpp"
#include "model/hemodynamics.hpp"
#include "model/rhythm.hpp"
#include "model/types.hpp"

namespace cardiac {

constexpr double kStepDt = 0.0005;  // passo de integração (s)
constexpr int kSampleEvery = 4;     // 1 amostra de histórico a cada 4 passos = 2 ms
constexpr double kSampleDt = kStepDt * kSampleEvery;

// Uma amostra do histórico (para ECG, curvas de pressão e alças P-V).
struct Sample {
  float t = 0;
  std::array<float, kLeadCount> ecg{};
  float Pao = 0, Plv = 0, Pla = 0, Prv = 0, Ppa = 0, Pra = 0;
  float Vlv = 0, Vrv = 0, Vla = 0, Vra = 0;
  float Qao = 0, Qmv = 0;
};

// Buffer circular com as amostras mais recentes.
class History {
 public:
  explicit History(std::size_t capacity = 6000) : data_(capacity) {}
  void push(const Sample& s) {
    data_[head_] = s;
    head_ = (head_ + 1) % data_.size();
    if (count_ < data_.size()) ++count_;
  }
  std::size_t size() const { return count_; }
  std::size_t capacity() const { return data_.size(); }
  // Índice físico da amostra mais antiga (use como `offset` em gráficos circulares).
  std::size_t oldest() const { return count_ < data_.size() ? 0 : head_; }
  const Sample& at(std::size_t i) const { return data_[(oldest() + i) % data_.size()]; }
  const Sample* raw() const { return data_.data(); }
  void clear() {
    head_ = 0;
    count_ = 0;
  }

 private:
  std::vector<Sample> data_;
  std::size_t head_ = 0;
  std::size_t count_ = 0;
};

// Indicadores clínicos derivados.
struct Vitals {
  double heartRate = 0;                                  // bpm (frequência ventricular)
  double systolic = 0, diastolic = 0, meanArterial = 0;  // mmHg
  double cardiacOutput = 0;                              // L/min
  double strokeVolume = 0;                               // mL (volume efetivamente lançado na aorta por batimento)
  double ejectionFraction = 0;                           // %
  double edv = 0, esv = 0;                               // mL
  double cvp = 0;                                        // pressão venosa central, mmHg
  double meanPap = 0;                                    // pressão média da artéria pulmonar, mmHg
  double meanLap = 0;                                    // pressão média do átrio esquerdo, mmHg
  double prInterval = 0;                                 // s (0 se não aplicável)
  double qrsDuration = 0;                                // s
  bool circulatoryArrest = false;
};

// Estado elétrico usado pela visualização 3D (mapa de ativação).
struct ElectricalState {
  double atrialT = 1e9, ventT = 1e9;  // s desde o início da última onda de despolarização
  double atrialSpread = 0.10, ventSpread = 0.09;
  double atrialApd = 0.25, ventApd = 0.30;
  double atrialChaos = 0, ventChaos = 0;  // 0..1 (fibrilação)
  bool ventWide = false;
};

class Simulation {
 public:
  explicit Simulation(std::uint64_t seed = 1);

  void setParams(const SimParams& p);
  const SimParams& params() const { return params_; }

  // Avança a simulação `seconds` segundos (divide em passos internos).
  void advance(double seconds);
  // Avança sem registrar histórico (aquecimento até o regime permanente).
  void settle(double seconds);

  double time() const { return t_; }
  const HemoSnapshot& hemo() const { return snap_; }
  const ChamberDrive& drive() const { return drive_; }
  const HemodynamicModel& model() const { return model_; }
  HemodynamicModel& modelMutable() { return model_; }
  const History& history() const { return history_; }
  const Vitals& vitals() const { return vitals_; }
  const ElectricalState& electrical() const;
  // Abertura (0 a 1) das valvas, na ordem de `Valve`.
  const std::array<double, kValveCount>& valveOpening() const { return valveOpen_; }

  // Eventos já gerados (úteis para testes e anotações no ECG).
  const std::vector<AtrialEvent>& atrialEvents() const { return allAtrial_; }
  const std::vector<VentricularEvent>& ventricularEvents() const { return allVentricular_; }
  void setRecordEvents(bool on) { recordEvents_ = on; }

 private:
  void stepOnce(bool record);
  ChamberDrive computeDrive(double t) const;
  void onVentricularEvent(const VentricularEvent& e);
  void updateVitals();

  SimParams params_;
  HemodynamicModel model_;
  RhythmGenerator rhythm_;
  EcgSynthesizer ecg_;
  History history_;
  Vitals vitals_;
  HemoSnapshot snap_;
  ChamberDrive drive_;
  mutable ElectricalState electrical_;
  std::array<double, kValveCount> valveOpen_{1, 0, 1, 0};

  double t_ = 0.0;
  double accumulator_ = 0.0;
  long stepCounter_ = 0;
  std::uint64_t noiseState_;

  // Última ativação atrial/ventricular (para as curvas de elastância).
  struct Activation {
    double time = -1e9;
    double rise = 0.17, fall = 0.11;
    double gain = 1.0;  // eficiência da contração (batimentos de origem ventricular são dissincrônicos)
  };
  std::array<Activation, 2> atrialAct_{};
  std::array<Activation, 2> ventAct_{};
  double lastQrsDuration_ = 0.09;
  bool lastWide_ = false;
  double lastPr_ = 0.16;

  // Estatísticas por batimento.
  struct Beat {
    bool active = false;
    double startTime = 0, edv = 0, esv = 1e9, netVolume = 0, rr = 0;
  } beat_;
  struct BeatResult {
    double sv, rr, edv, esv;
  };
  std::vector<BeatResult> recentBeats_;
  double meanPao_ = 90, meanPpa_ = 15, meanPla_ = 8, meanPra_ = 4;
  double lastAtrialTime_ = -1e9;
  bool rhythm_started_ = false;

  bool recordEvents_ = false;
  std::vector<AtrialEvent> allAtrial_;
  std::vector<VentricularEvent> allVentricular_;
  std::vector<AtrialEvent> tmpA_;
  std::vector<VentricularEvent> tmpV_;
};

}  // namespace cardiac
