#include "model/simulation.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace cardiac {

namespace {
// Gerador pseudoaleatório leve (xorshift) para pequenas flutuações da FV.
double xorshift01(std::uint64_t& s) {
  s ^= s << 13;
  s ^= s >> 7;
  s ^= s << 17;
  return static_cast<double>(s >> 11) / 9007199254740992.0;
}
}  // namespace

Simulation::Simulation(std::uint64_t seed)
    : rhythm_(seed), ecg_(seed + 6), history_(6000), noiseState_(seed * 2654435761ULL + 88172645463325252ULL) {
  setParams(SimParams{});
  settle(25.0);
}

void Simulation::setParams(const SimParams& p) {
  const bool rhythmChanged = (p.rhythm != params_.rhythm) || !rhythm_started_;
  params_ = p;
  rhythm_started_ = true;
  model_.setValveDisease(makeValveDisease(p.valve, p.valveSeverity));
  model_.setContractility(p.contractility);
  model_.setAfterload(p.afterload);
  model_.setPreload(p.preload);
  if (rhythmChanged) {
    rhythm_.reset(p.rhythm, p.rate, t_);
    ecg_.reset(p.rhythm);
    atrialAct_ = {};
    ventAct_ = {};
    beat_.active = false;
  } else {
    rhythm_.setRate(p.rate);
  }
}

ChamberDrive Simulation::computeDrive(double t) const {
  ChamberDrive d;
  const Rhythm r = params_.rhythm;
  // Átrios: contração organizada (exceto FA/FV).
  if (r == Rhythm::AtrialFibrillation || r == Rhythm::VentricularFibrillation) {
    d.la = d.ra = 0.03;
  } else {
    double e = 0.0;
    for (const auto& a : atrialAct_) e = std::max(e, activationShape(t - a.time - 0.04, a.rise, a.fall));
    d.la = d.ra = e;
  }
  // Ventrículos.
  if (r == Rhythm::VentricularFibrillation) {
    d.lv = d.rv = 0.04;
  } else {
    double e = 0.0;
    for (const auto& a : ventAct_) e = std::max(e, a.gain * activationShape(t - a.time - 0.015, a.rise, a.fall));
    d.lv = d.rv = e;
  }
  return d;
}

void Simulation::onVentricularEvent(const VentricularEvent& e) {
  // Fecha o ciclo anterior.
  if (beat_.active) {
    const double rr = e.time - beat_.startTime;
    recentBeats_.push_back({beat_.netVolume, rr, beat_.edv, beat_.esv});
    if (recentBeats_.size() > 8) recentBeats_.erase(recentBeats_.begin());
  }
  beat_ = Beat{};
  beat_.active = true;
  beat_.startTime = e.time;
  beat_.edv = model_.state().Vlv;
  beat_.esv = model_.state().Vlv;

  ventAct_[1] = ventAct_[0];
  const double scale = std::sqrt(std::clamp(e.rr, 0.3, 1.6) / 0.8);
  ventAct_[0].time = e.time;
  ventAct_[0].rise = 0.17 * scale * (e.wide ? 1.1 : 1.0);
  ventAct_[0].fall = 0.11 * scale;
  ventAct_[0].gain = e.wide ? 0.62 : 1.0;
  lastQrsDuration_ = e.qrsDuration;
  lastWide_ = e.wide;
  if (lastAtrialTime_ > -1e8 && e.time - lastAtrialTime_ < 0.6 && !e.wide) lastPr_ = e.time - lastAtrialTime_;
  if (e.wide) lastPr_ = 0.0;
}

void Simulation::stepOnce(bool record) {
  // 1) Eventos elétricos.
  tmpA_.clear();
  tmpV_.clear();
  rhythm_.advance(t_ + kStepDt, tmpA_, tmpV_);
  for (const auto& a : tmpA_) {
    atrialAct_[1] = atrialAct_[0];
    atrialAct_[0].time = a.time;
    atrialAct_[0].rise = 0.09;
    atrialAct_[0].fall = 0.09;
    lastAtrialTime_ = a.time;
    ecg_.addAtrialEvent(a);
    if (recordEvents_) allAtrial_.push_back(a);
  }
  for (const auto& v : tmpV_) {
    onVentricularEvent(v);
    ecg_.addVentricularEvent(v);
    if (recordEvents_) allVentricular_.push_back(v);
  }

  // 2) Mecânica.
  drive_ = computeDrive(t_);
  if (params_.rhythm == Rhythm::VentricularFibrillation) {
    drive_.lv += 0.004 * xorshift01(noiseState_);
    drive_.rv = drive_.lv;
  }
  model_.step(kStepDt, drive_);
  t_ += kStepDt;
  ++stepCounter_;

  // 3) Amostragem e estatísticas.
  snap_ = model_.snapshot(drive_);
  if (beat_.active) {
    beat_.esv = std::min(beat_.esv, snap_.Vlv);
    beat_.netVolume += snap_.Qav * kStepDt;
  }
  // Valvas: abertura suavizada a partir do fluxo.
  const double k = 1.0 - std::exp(-kStepDt / 0.012);
  const double target[kValveCount] = {snap_.Qmv > 8.0 ? 1.0 : 0.0, snap_.Qav > 8.0 ? 1.0 : 0.0,
                                      snap_.Qtv > 8.0 ? 1.0 : 0.0, snap_.Qpv > 8.0 ? 1.0 : 0.0};
  for (int i = 0; i < kValveCount; ++i)
    valveOpen_[static_cast<std::size_t>(i)] += k * (target[i] - valveOpen_[static_cast<std::size_t>(i)]);

  const double lp = kStepDt / 2.0;  // filtro passa-baixa (τ = 2 s) para pressões médias
  meanPao_ += lp * (snap_.Pao - meanPao_);
  meanPpa_ += lp * (snap_.Ppa - meanPpa_);
  meanPla_ += lp * (snap_.Pla - meanPla_);
  meanPra_ += lp * (snap_.Pra - meanPra_);

  if (record && stepCounter_ % kSampleEvery == 0) {
    Sample s;
    s.t = static_cast<float>(t_);
    s.ecg = ecg_.sample(t_);
    s.Pao = static_cast<float>(snap_.Pao);
    s.Plv = static_cast<float>(snap_.Plv);
    s.Pla = static_cast<float>(snap_.Pla);
    s.Prv = static_cast<float>(snap_.Prv);
    s.Ppa = static_cast<float>(snap_.Ppa);
    s.Pra = static_cast<float>(snap_.Pra);
    s.Vlv = static_cast<float>(snap_.Vlv);
    s.Vrv = static_cast<float>(snap_.Vrv);
    s.Vla = static_cast<float>(snap_.Vla);
    s.Vra = static_cast<float>(snap_.Vra);
    s.Qao = static_cast<float>(snap_.Qav);
    s.Qmv = static_cast<float>(snap_.Qmv);
    history_.push(s);
  }
}

void Simulation::advance(double seconds) {
  accumulator_ += seconds;
  while (accumulator_ >= kStepDt) {
    stepOnce(true);
    accumulator_ -= kStepDt;
  }
  updateVitals();
}

void Simulation::settle(double seconds) {
  const long n = static_cast<long>(seconds / kStepDt);
  for (long i = 0; i < n; ++i) stepOnce(false);
  updateVitals();
}

void Simulation::updateVitals() {
  Vitals v;
  // Pressão arterial: extremos nos últimos ~2,5 s do histórico (ou do estado atual).
  const std::size_t n = history_.size();
  const std::size_t window = std::min<std::size_t>(n, static_cast<std::size_t>(2.5 / kSampleDt));
  if (window > 10) {
    float mx = -1e9f, mn = 1e9f;
    for (std::size_t i = n - window; i < n; ++i) {
      const float p = history_.at(i).Pao;
      mx = std::max(mx, p);
      mn = std::min(mn, p);
    }
    v.systolic = mx;
    v.diastolic = mn;
  } else {
    v.systolic = v.diastolic = snap_.Pao;
  }
  v.meanArterial = meanPao_;
  v.cvp = meanPra_;
  v.meanPap = meanPpa_;
  v.meanLap = meanPla_;
  v.qrsDuration = lastQrsDuration_;
  v.prInterval = (params_.rhythm == Rhythm::Sinus || params_.rhythm == Rhythm::SinusTachycardia ||
                  params_.rhythm == Rhythm::SinusBradycardia || params_.rhythm == Rhythm::AvBlock1 ||
                  params_.rhythm == Rhythm::AvBlock2Type1 || params_.rhythm == Rhythm::AvBlock2Type2)
                     ? lastPr_
                     : 0.0;

  if (!recentBeats_.empty() && t_ - beat_.startTime < 3.0 && params_.rhythm != Rhythm::VentricularFibrillation) {
    const std::size_t m = std::min<std::size_t>(recentBeats_.size(), 6);
    double sumSv = 0, sumRr = 0, sumEdv = 0, sumEsv = 0;
    for (std::size_t i = recentBeats_.size() - m; i < recentBeats_.size(); ++i) {
      sumSv += recentBeats_[i].sv;
      sumRr += recentBeats_[i].rr;
      sumEdv += recentBeats_[i].edv;
      sumEsv += recentBeats_[i].esv;
    }
    const double dm = static_cast<double>(m);
    v.strokeVolume = sumSv / dm;
    v.heartRate = 60.0 * dm / std::max(sumRr, 1e-3);
    v.cardiacOutput = (sumSv / std::max(sumRr, 1e-3)) * 60.0 / 1000.0;
    v.edv = sumEdv / dm;
    v.esv = sumEsv / dm;
    v.ejectionFraction = v.edv > 1.0 ? 100.0 * (v.edv - v.esv) / v.edv : 0.0;
  }
  v.circulatoryArrest = v.cardiacOutput < 0.5 || params_.rhythm == Rhythm::VentricularFibrillation;
  if (params_.rhythm == Rhythm::VentricularFibrillation) {
    v.heartRate = 0;
    v.cardiacOutput = 0;
    v.strokeVolume = 0;
    v.ejectionFraction = 0;
  }
  vitals_ = v;
}

const ElectricalState& Simulation::electrical() const {
  ElectricalState& e = electrical_;
  e.atrialT = t_ - atrialAct_[0].time;
  e.ventT = t_ - ventAct_[0].time;
  e.atrialSpread = 0.10;
  e.ventSpread = lastQrsDuration_;
  e.ventWide = lastWide_;
  e.atrialApd = 0.26;
  e.ventApd = 0.20 + 0.45 * ventAct_[0].fall;
  e.atrialChaos =
      params_.rhythm == Rhythm::AtrialFibrillation || params_.rhythm == Rhythm::VentricularFibrillation ? 1.0 : 0.0;
  e.ventChaos = params_.rhythm == Rhythm::VentricularFibrillation ? 1.0 : 0.0;
  return e;
}

}  // namespace cardiac
