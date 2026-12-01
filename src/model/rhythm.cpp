#include "model/rhythm.hpp"

#include <algorithm>
#include <cmath>

namespace cardiac {

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kRefractory = 0.25;             // período refratário ventricular mínimo (s)
constexpr double kNarrowQrs = 0.09;              // s
constexpr double kWideQrs = 0.15;                // s
constexpr double kEscapeRate = 38.0;             // bpm, escape ventricular no BAV total
constexpr double kDissociatedAtrialRate = 75.0;  // bpm, átrios independentes na TV
}  // namespace

RhythmGenerator::RhythmGenerator(std::uint64_t seed) : rng_(seed) {}

void RhythmGenerator::reset(Rhythm rhythm, double rate, double now) {
  rhythm_ = rhythm;
  rate_ = rate;
  pending_.clear();
  wenckebachCounter_ = 0;
  mobitzCounter_ = 0;
  nextAutonomous_ = 1e18;
  atrialActive_ = true;
  nextAtrial_ = now + 0.05;

  switch (rhythm) {
    case Rhythm::AtrialFibrillation:
      atrialActive_ = false;
      nextAutonomous_ = now + 0.25;
      break;
    case Rhythm::VentricularTachycardia:
      nextAutonomous_ = now + 0.10;
      break;
    case Rhythm::VentricularFibrillation:
      atrialActive_ = false;
      break;
    case Rhythm::AvBlock3:
      nextAutonomous_ = now + 0.60;
      break;
    default:
      break;
  }
}

double RhythmGenerator::atrialInterval(double t) {
  const double rate = (rhythm_ == Rhythm::VentricularTachycardia) ? kDissociatedAtrialRate : rate_;
  // Pequena variabilidade respiratória do ritmo sinusal (arritmia sinusal fisiológica).
  const double rsa = 1.0 + 0.025 * std::sin(2.0 * kPi * t / 4.5);
  return 60.0 / std::max(rate, 20.0) * rsa;
}

double RhythmGenerator::autonomousInterval() {
  std::normal_distribution<double> gauss(0.0, 1.0);
  switch (rhythm_) {
    case Rhythm::AtrialFibrillation: {
      // Resposta ventricular "irregularmente irregular" (distribuição log-normal).
      const double sigma = 0.28;
      const double mean = 60.0 / std::max(rate_, 40.0);
      const double rr = mean * std::exp(sigma * gauss(rng_) - 0.5 * sigma * sigma);
      return std::clamp(rr, 0.28, 2.0);
    }
    case Rhythm::VentricularTachycardia:
      return 60.0 / std::max(rate_, 100.0) * (1.0 + 0.01 * gauss(rng_));
    case Rhythm::AvBlock3:
      return 60.0 / kEscapeRate * (1.0 + 0.02 * gauss(rng_));
    default:
      return 1e18;
  }
}

void RhythmGenerator::conduct(double ta) {
  switch (rhythm_) {
    case Rhythm::Sinus:
    case Rhythm::SinusTachycardia:
    case Rhythm::SinusBradycardia: {
      const double pr = std::clamp(0.16 - 0.0005 * (rate_ - 75.0), 0.12, 0.18);
      pending_.push_back({ta + pr, false, kNarrowQrs});
      break;
    }
    case Rhythm::AvBlock1:
      pending_.push_back({ta + 0.32, false, kNarrowQrs});
      break;
    case Rhythm::AvBlock2Type1: {
      // Wenckebach 4:3: PR alonga a cada batimento até uma onda P bloqueada.
      static constexpr double kPr[3] = {0.18, 0.26, 0.33};
      const int k = wenckebachCounter_ % 4;
      ++wenckebachCounter_;
      if (k < 3) pending_.push_back({ta + kPr[k], false, kNarrowQrs});
      break;
    }
    case Rhythm::AvBlock2Type2: {
      // Mobitz II 3:2 — PR fixo, uma onda P em cada três é bloqueada.
      const int k = mobitzCounter_ % 3;
      ++mobitzCounter_;
      if (k < 2) pending_.push_back({ta + 0.20, false, 0.11});
      break;
    }
    default:
      break;  // BAV total, TV, FA, FV: sem condução atrioventricular.
  }
}

void RhythmGenerator::emitVentricular(double t, bool wide, double qrs, std::vector<VentricularEvent>& out) {
  if (t - lastVentricular_ < kRefractory) return;  // período refratário
  VentricularEvent ev;
  ev.time = t;
  ev.wide = wide;
  ev.qrsDuration = qrs;
  ev.rr = std::clamp(t - lastVentricular_, 0.2, 3.0);
  lastVentricular_ = t;
  out.push_back(ev);
}

void RhythmGenerator::advance(double now, std::vector<AtrialEvent>& atrial,
                              std::vector<VentricularEvent>& ventricular) {
  while (atrialActive_ && nextAtrial_ <= now) {
    const double ta = nextAtrial_;
    atrial.push_back({ta});
    conduct(ta);
    nextAtrial_ += atrialInterval(ta);
  }
  while (!pending_.empty() && pending_.front().time <= now) {
    const Pending p = pending_.front();
    pending_.pop_front();
    emitVentricular(p.time, p.wide, p.qrs, ventricular);
  }
  while (nextAutonomous_ <= now) {
    const double t = nextAutonomous_;
    const bool wide = (rhythm_ == Rhythm::VentricularTachycardia || rhythm_ == Rhythm::AvBlock3);
    emitVentricular(t, wide, wide ? kWideQrs : kNarrowQrs, ventricular);
    nextAutonomous_ += autonomousInterval();
  }
}

}  // namespace cardiac
