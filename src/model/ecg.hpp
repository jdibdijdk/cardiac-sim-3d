// Síntese de ECG de 12 derivações a partir de um dipolo cardíaco equivalente.
//
// A atividade elétrica é representada por um vetor tridimensional p(t) (ondas P, QRS e T).
// Cada derivação mede a projeção desse vetor em seu eixo, o que mantém as 12 derivações
// coerentes entre si (I + III = II, aVR + aVL + aVF = 0, ...).
//
// Eixos: +x = esquerda do paciente, +y = superior, +z = anterior.
#pragma once

#include <array>
#include <cstdint>
#include <deque>
#include <random>

#include "model/rhythm.hpp"
#include "model/types.hpp"

namespace cardiac {

constexpr int kLeadCount = 12;
enum Lead : int { LeadI, LeadII, LeadIII, LeadAVR, LeadAVL, LeadAVF, LeadV1, LeadV2, LeadV3, LeadV4, LeadV5, LeadV6 };

using EcgFrame = std::array<float, kLeadCount>;  // mV

const char* leadName(int lead);

class EcgSynthesizer {
 public:
  explicit EcgSynthesizer(std::uint64_t seed = 7);

  void reset(Rhythm rhythm);
  void addAtrialEvent(const AtrialEvent& e);
  void addVentricularEvent(const VentricularEvent& e);

  // Amostra o ECG no instante t (chame com t crescente).
  EcgFrame sample(double t);

 private:
  struct Vec3 {
    double x = 0, y = 0, z = 0;
  };
  Vec3 dipole(double t);

  Rhythm rhythm_ = Rhythm::Sinus;
  std::deque<AtrialEvent> atrial_;
  std::deque<VentricularEvent> ventricular_;
  std::mt19937_64 rng_;
  std::array<double, 6> phase_{};
  double noise_ = 0.0;
};

}  // namespace cardiac
