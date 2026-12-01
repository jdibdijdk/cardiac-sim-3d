#include "model/ecg.hpp"

#include <algorithm>
#include <cmath>

namespace cardiac {

namespace {
constexpr double kPi = 3.14159265358979323846;

double gauss(double t, double mu, double sigma) {
  const double u = (t - mu) / sigma;
  return std::exp(-0.5 * u * u);
}

struct Dir {
  double x, y, z;
};

// Vetores das derivações (direção do eixo de cada derivação no tórax).
constexpr Dir kLeadI{1.0, 0.0, 0.0};
constexpr Dir kLeadII{0.5, -0.8660254, 0.0};
constexpr Dir kLeadIII{-0.5, -0.8660254, 0.0};
constexpr Dir kPrecordial[6] = {
    {-0.30, -0.10, 0.95},  // V1
    {0.05, -0.10, 0.99},   // V2
    {0.35, -0.15, 0.92},   // V3
    {0.65, -0.20, 0.73},   // V4
    {0.88, -0.20, 0.43},   // V5
    {0.97, -0.20, 0.12},   // V6
};
constexpr double kPrecordialGain = 2.4;  // eletrodos precordiais estão mais próximos do coração

double dot(const Dir& d, double x, double y, double z) { return d.x * x + d.y * y + d.z * z; }
}  // namespace

const char* leadName(int lead) {
  static constexpr const char* kNames[kLeadCount] = {"I",   "II", "III", "aVR", "aVL", "aVF",
                                                     "V1",  "V2", "V3",  "V4",  "V5",  "V6"};
  return kNames[std::clamp(lead, 0, kLeadCount - 1)];
}

EcgSynthesizer::EcgSynthesizer(std::uint64_t seed) : rng_(seed) { reset(Rhythm::Sinus); }

void EcgSynthesizer::reset(Rhythm rhythm) {
  rhythm_ = rhythm;
  atrial_.clear();
  ventricular_.clear();
  std::uniform_real_distribution<double> uni(0.0, 2.0 * kPi);
  for (double& p : phase_) p = uni(rng_);
}

void EcgSynthesizer::addAtrialEvent(const AtrialEvent& e) { atrial_.push_back(e); }
void EcgSynthesizer::addVentricularEvent(const VentricularEvent& e) { ventricular_.push_back(e); }

EcgSynthesizer::Vec3 EcgSynthesizer::dipole(double t) {
  Vec3 p;
  auto add = [&p](double amp, double dx, double dy, double dz) {
    p.x += amp * dx;
    p.y += amp * dy;
    p.z += amp * dz;
  };

  // Descarta eventos antigos.
  while (!atrial_.empty() && atrial_.front().time < t - 3.0) atrial_.pop_front();
  while (!ventricular_.empty() && ventricular_.front().time < t - 3.0) ventricular_.pop_front();

  // Onda P: componente do átrio direito (anterior) seguida do átrio esquerdo (posterior).
  for (const auto& a : atrial_) {
    const double dt = t - a.time;
    if (dt < -0.05 || dt > 0.3) continue;
    add(0.060 * gauss(dt, 0.035, 0.018), 0.50, -0.50, 0.70);
    add(0.060 * gauss(dt, 0.075, 0.020), 0.60, -0.60, -0.50);
  }

  // Complexos QRS e ondas T.
  for (const auto& v : ventricular_) {
    const double dt = t - v.time;
    if (dt < -0.05 || dt > 0.9) continue;
    if (!v.wide) {
      const double s = v.qrsDuration / 0.09;
      const double q = dt / s;
      add(0.15 * gauss(q, 0.012, 0.007), -0.40, -0.10, 0.60);   // ativação septal (r em V1 / q em V6)
      add(1.30 * gauss(q, 0.036, 0.011), 0.55, -0.65, -0.30);   // parede livre do VE
      add(0.25 * gauss(q, 0.060, 0.010), -0.40, 0.30, -0.50);   // região basal posterior (S)
      const double qt = 0.40 * std::sqrt(std::clamp(v.rr, 0.3, 1.5));
      add(0.45 * gauss(dt, 0.78 * qt, 0.034), 0.45, -0.45, 0.25);  // onda T concordante
    } else {
      // Despolarização de origem ventricular: complexo largo, T discordante.
      const double d = v.qrsDuration;
      add(2.0 * gauss(dt, 0.45 * d, 0.24 * d), 0.65, 0.55, -0.40);
      add(-0.8 * gauss(dt, d + 0.14, 0.055), 0.65, 0.55, -0.40);
    }
  }

  const double chaosFreq[6] = {3.4, 4.7, 5.9, 7.3, 8.6, 6.4};
  if (rhythm_ == Rhythm::AtrialFibrillation) {
    // Ondas f: oscilação atrial rápida (350-600/min) de baixa amplitude.
    double f = 0.0;
    for (int i = 0; i < 3; ++i) {
      const double hz = 6.2 + 1.7 * i;
      f += std::sin(2.0 * kPi * hz * t + phase_[static_cast<std::size_t>(i)]) *
           (0.6 + 0.4 * std::sin(2.0 * kPi * 0.31 * t + phase_[static_cast<std::size_t>(i) + 3]));
    }
    add(0.022 * f, 0.5, -0.5, 0.6);
  } else if (rhythm_ == Rhythm::VentricularFibrillation) {
    // FV: oscilação caótica com amplitude e frequência moduladas.
    for (std::size_t i = 0; i < 6; ++i) {
      const double hz = chaosFreq[i] * (1.0 + 0.12 * std::sin(0.7 * t + phase_[i]));
      const double amp = (0.55 + 0.45 * std::sin(0.9 * t + 2.0 * phase_[i])) * 0.55;
      const double w = std::sin(2.0 * kPi * hz * t + phase_[i]);
      add(amp * w, std::cos(phase_[i]), std::sin(phase_[i] * 1.7), std::sin(phase_[i] * 0.6));
    }
  }

  // Ruído de linha de base muito discreto (variação lenta).
  noise_ = 0.985 * noise_ + 0.0006 * (std::generate_canonical<double, 16>(rng_) - 0.5);
  p.x += noise_;
  p.y += 0.6 * noise_;
  return p;
}

EcgFrame EcgSynthesizer::sample(double t) {
  const Vec3 p = dipole(t);
  EcgFrame f{};
  const double i = dot(kLeadI, p.x, p.y, p.z);
  const double ii = dot(kLeadII, p.x, p.y, p.z);
  const double iii = dot(kLeadIII, p.x, p.y, p.z);
  f[LeadI] = static_cast<float>(i);
  f[LeadII] = static_cast<float>(ii);
  f[LeadIII] = static_cast<float>(iii);
  f[LeadAVR] = static_cast<float>(-(i + ii) / 2.0);
  f[LeadAVL] = static_cast<float>((i - iii) / 2.0);
  f[LeadAVF] = static_cast<float>((ii + iii) / 2.0);
  for (int k = 0; k < 6; ++k) {
    f[static_cast<std::size_t>(LeadV1 + k)] =
        static_cast<float>(kPrecordialGain * dot(kPrecordial[k], p.x, p.y, p.z));
  }
  return f;
}

}  // namespace cardiac
