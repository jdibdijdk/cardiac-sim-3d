// Gerador de eventos elétricos: quando os átrios e os ventrículos são ativados.
#pragma once

#include <cstdint>
#include <deque>
#include <random>
#include <vector>

#include "model/types.hpp"

namespace cardiac {

// Despolarização atrial organizada (onda P).
struct AtrialEvent {
  double time = 0.0;
};

// Despolarização ventricular (complexo QRS).
struct VentricularEvent {
  double time = 0.0;
  bool wide = false;          // origem ventricular (QRS largo, T discordante)
  double qrsDuration = 0.09;  // s
  double rr = 0.8;            // intervalo desde o evento ventricular anterior (s)
};

// Produz a sequência de eventos de ativação para o ritmo escolhido. O gerador
// mantém o relógio do nó sinusal, a condução pelo nó AV e marca-passos ectópicos
// ou de escape.
class RhythmGenerator {
 public:
  explicit RhythmGenerator(std::uint64_t seed = 1);

  // (Re)inicia o gerador no instante `now`.
  void reset(Rhythm rhythm, double rate, double now);

  // Altera a frequência sem reiniciar a fase do ritmo.
  void setRate(double rate) { rate_ = rate; }

  // Avança até `now`, anexando os eventos ocorridos (em ordem temporal).
  void advance(double now, std::vector<AtrialEvent>& atrial, std::vector<VentricularEvent>& ventricular);

  Rhythm rhythm() const { return rhythm_; }

 private:
  struct Pending {
    double time;
    bool wide;
    double qrs;
  };

  void conduct(double atrialTime);
  double atrialInterval(double t);
  double autonomousInterval();
  void emitVentricular(double t, bool wide, double qrs, std::vector<VentricularEvent>& out);

  std::mt19937_64 rng_;
  Rhythm rhythm_ = Rhythm::Sinus;
  double rate_ = 75.0;
  bool atrialActive_ = true;
  double nextAtrial_ = 0.0;
  double nextAutonomous_ = 1e18;
  double lastVentricular_ = -10.0;
  int wenckebachCounter_ = 0;
  int mobitzCounter_ = 0;
  std::deque<Pending> pending_;
};

}  // namespace cardiac
