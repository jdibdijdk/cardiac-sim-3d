#include "model/hemodynamics.hpp"

#include <algorithm>
#include <cmath>

namespace cardiac {

namespace {
constexpr double kPi = 3.14159265358979323846;

// Pressão de uma câmara com elastância variável no tempo.
double chamberPressure(const Chamber& c, double V, double e, double eesScale) {
  const double x = V - c.V0;
  double passive;
  if (x <= 0.0) {
    passive = c.P0 * c.lambda * x;  // continuação linear abaixo de V0
  } else {
    const double a = c.lambda * x;
    // Acima de a = 6 a curva continua linear: evita overflow e representa o pericárdio.
    passive = (a < 6.0) ? c.P0 * (std::exp(a) - 1.0) : c.P0 * (std::exp(6.0) - 1.0 + std::exp(6.0) * (a - 6.0));
  }
  return e * c.Ees * eesScale * x + (1.0 - e) * passive;
}

}  // namespace

double activationShape(double tau, double rise, double fall) {
  if (tau <= 0.0) return 0.0;
  if (tau < rise) return 0.5 * (1.0 - std::cos(kPi * tau / rise));
  if (tau < rise + fall) return 0.5 * (1.0 + std::cos(kPi * (tau - rise) / fall));
  return 0.0;
}

HemodynamicModel::HemodynamicModel() {
  reset();
}

void HemodynamicModel::reset() {
  const auto& p = p_;
  s_.Vla = 62.0;
  s_.Vlv = 125.0;
  s_.Vra = 60.0;
  s_.Vrv = 135.0;
  s_.Vao = p.Vu_ao + 85.0 * p.Cao;
  s_.Vsv = p.Vu_sv + p.venousStressed;
  s_.Vpa = p.Vu_pa + 14.0 * p.Cpa;
  s_.Vpv = p.Vu_pv + 8.0 * p.Cpv;
  s_.Qav = 0.0;
  s_.Qpv = 0.0;
}

double HemodynamicModel::vuSv() const {
  // Mais volemia efetiva = menos volume "não estressado" na circulação venosa.
  return p_.Vu_sv - (preload_ - 1.0) * 700.0;
}

double HemodynamicModel::totalVolume() const {
  return s_.Vla + s_.Vlv + s_.Vao + s_.Vsv + s_.Vra + s_.Vrv + s_.Vpa + s_.Vpv;
}

HemoState HemodynamicModel::derivative(const HemoState& s, const ChamberDrive& d, HemoSnapshot* out) const {
  const auto& p = p_;
  const auto idx = [](Valve v) { return static_cast<std::size_t>(v); };
  const double stMv = disease_.stenosis[idx(Valve::Mitral)];
  const double stAv = disease_.stenosis[idx(Valve::Aortic)];
  const double stPv = disease_.stenosis[idx(Valve::Pulmonary)];
  const double stTv = disease_.stenosis[idx(Valve::Tricuspid)];
  const double rgMv = disease_.regurgitation[idx(Valve::Mitral)];
  const double rgAv = disease_.regurgitation[idx(Valve::Aortic)];
  const double rgTv = disease_.regurgitation[idx(Valve::Tricuspid)];
  const double rgPv = disease_.regurgitation[idx(Valve::Pulmonary)];

  // Pressões
  const double Pla = chamberPressure(p.la, s.Vla, d.la, 1.0);
  const double Plv = chamberPressure(p.lv, s.Vlv, d.lv, contractility_);
  const double Pra = chamberPressure(p.ra, s.Vra, d.ra, 1.0);
  const double Prv = chamberPressure(p.rv, s.Vrv, d.rv, contractility_);
  const double Pao = (s.Vao - p.Vu_ao) / p.Cao;
  const double Psv = (s.Vsv - vuSv()) / p.Csv;
  const double Ppa = (s.Vpa - p.Vu_pa) / p.Cpa;
  const double Ppv = (s.Vpv - p.Vu_pv) / p.Cpv;

  // Valvas atrioventriculares (diodo resistivo + vazamento regurgitante).
  const double Rmv = p.Rmv * (1.0 + 40.0 * stMv * stMv);
  const double Rtv = p.Rtv * (1.0 + 40.0 * stTv * stTv);
  const double dPm = Pla - Plv;
  const double dPt = Pra - Prv;
  const double Qmv = dPm > 0.0 ? dPm / Rmv : dPm * 3.2 * rgMv;
  const double Qtv = dPt > 0.0 ? dPt / Rtv : dPt * 8.0 * rgTv;

  // Valvas semilunares com inertância.
  const double Kav = p.Kav + 3.0e-4 * stAv * stAv;
  const double Kpv = p.Kpvv + 4.5e-4 * stPv * stPv;
  const double dPa = Plv - Pao;
  const double dPp = Prv - Ppa;
  double dQav = 0.0, dQpv = 0.0;
  if (s.Qav > 0.0 || dPa > 0.0) dQav = (dPa - (p.Rav + p.Zao) * s.Qav - Kav * s.Qav * s.Qav) / p.Lav;
  if (s.Qpv > 0.0 || dPp > 0.0) dQpv = (dPp - (p.Rpvv + p.Zpa) * s.Qpv - Kpv * s.Qpv * s.Qpv) / p.Lpv;
  const double leakAo = (Pao > Plv) ? (Pao - Plv) * 3.5 * rgAv : 0.0;  // Ao -> VE
  const double leakPa = (Ppa > Prv) ? (Ppa - Prv) * 3.5 * rgPv : 0.0;  // AP -> VD
  const double Qao = s.Qav - leakAo;                                   // fluxo líquido VE -> aorta
  const double Qpa = s.Qpv - leakPa;                                   // fluxo líquido VD -> artéria pulmonar

  // Circulações
  const double Qsys = (Pao - Psv) / (p.Rsys * afterload_);
  const double Qvr = (Psv - Pra) / p.Rsv;
  const double Qpul = (Ppa - Ppv) / p.Rpul;
  const double Qpvr = (Ppv - Pla) / p.Rpv;

  HemoState ds{};
  ds.Vla = Qpvr - Qmv;
  ds.Vlv = Qmv - Qao;
  ds.Vao = Qao - Qsys;
  ds.Vsv = Qsys - Qvr;
  ds.Vra = Qvr - Qtv;
  ds.Vrv = Qtv - Qpa;
  ds.Vpa = Qpa - Qpul;
  ds.Vpv = Qpul - Qpvr;
  ds.Qav = dQav;
  ds.Qpv = dQpv;

  if (out) {
    out->Pla = Pla;
    out->Plv = Plv;
    out->Pao = Pao + p.Zao * s.Qav;
    out->Psv = Psv;
    out->Pra = Pra;
    out->Prv = Prv;
    out->Ppa = Ppa + p.Zpa * s.Qpv;
    out->Ppv = Ppv;
    out->Vla = s.Vla;
    out->Vlv = s.Vlv;
    out->Vra = s.Vra;
    out->Vrv = s.Vrv;
    out->Qmv = Qmv;
    out->Qav = Qao;
    out->Qtv = Qtv;
    out->Qpv = Qpa;
    out->Qsys = Qsys;
    out->Qpul = Qpul;
    out->Qvr = Qvr;
    out->Qpvr = Qpvr;
  }
  return ds;
}

HemoSnapshot HemodynamicModel::snapshot(const ChamberDrive& drive) const {
  HemoSnapshot snap;
  derivative(s_, drive, &snap);
  return snap;
}

void HemodynamicModel::step(double dt, const ChamberDrive& drive) {
  auto axpy = [](const HemoState& a, const HemoState& k, double h) {
    HemoState r{};
    r.Vla = a.Vla + h * k.Vla;
    r.Vlv = a.Vlv + h * k.Vlv;
    r.Vao = a.Vao + h * k.Vao;
    r.Vsv = a.Vsv + h * k.Vsv;
    r.Vra = a.Vra + h * k.Vra;
    r.Vrv = a.Vrv + h * k.Vrv;
    r.Vpa = a.Vpa + h * k.Vpa;
    r.Vpv = a.Vpv + h * k.Vpv;
    r.Qav = std::max(0.0, a.Qav + h * k.Qav);
    r.Qpv = std::max(0.0, a.Qpv + h * k.Qpv);
    return r;
  };
  const HemoState k1 = derivative(s_, drive);
  const HemoState k2 = derivative(axpy(s_, k1, dt / 2), drive);
  const HemoState k3 = derivative(axpy(s_, k2, dt / 2), drive);
  const HemoState k4 = derivative(axpy(s_, k3, dt), drive);
  auto comb = [&](double a, double b, double c, double e) { return dt / 6.0 * (a + 2 * b + 2 * c + e); };
  s_.Vla += comb(k1.Vla, k2.Vla, k3.Vla, k4.Vla);
  s_.Vlv += comb(k1.Vlv, k2.Vlv, k3.Vlv, k4.Vlv);
  s_.Vao += comb(k1.Vao, k2.Vao, k3.Vao, k4.Vao);
  s_.Vsv += comb(k1.Vsv, k2.Vsv, k3.Vsv, k4.Vsv);
  s_.Vra += comb(k1.Vra, k2.Vra, k3.Vra, k4.Vra);
  s_.Vrv += comb(k1.Vrv, k2.Vrv, k3.Vrv, k4.Vrv);
  s_.Vpa += comb(k1.Vpa, k2.Vpa, k3.Vpa, k4.Vpa);
  s_.Vpv += comb(k1.Vpv, k2.Vpv, k3.Vpv, k4.Vpv);
  s_.Qav = std::max(0.0, s_.Qav + comb(k1.Qav, k2.Qav, k3.Qav, k4.Qav));
  s_.Qpv = std::max(0.0, s_.Qpv + comb(k1.Qpv, k2.Qpv, k3.Qpv, k4.Qpv));
}

}  // namespace cardiac
