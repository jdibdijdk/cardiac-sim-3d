// Modelo hemodinâmico de parâmetros concentrados em circuito fechado.
//
//   veias sistêmicas -> AD -> VD -> artéria pulmonar -> veias pulmonares -> AE -> VE -> aorta -> ...
//
// As quatro câmaras seguem o modelo de elastância variável no tempo (Suga/Sagawa):
//   P(V,t) = e(t)·Ees·(V - V0) + (1 - e(t))·P0·(exp(λ(V - V0)) - 1)
// As valvas AV são diodos resistivos; as valvas semilunares têm inertância (gera a
// incisura dicrótica). Unidades: mmHg, mL, s.
#pragma once

#include "model/types.hpp"

namespace cardiac {

// Sinais de ativação mecânica (0 = relaxado, 1 = contração máxima) de cada câmara.
struct ChamberDrive {
  double la = 0, lv = 0, ra = 0, rv = 0;
};

struct HemoState {
  double Vla, Vlv, Vao, Vsv, Vra, Vrv, Vpa, Vpv;  // volumes (mL)
  double Qav, Qpv;                                // fluxos pelas valvas semilunares (mL/s)
};

struct HemoSnapshot {
  // Pressões (mmHg)
  double Pla = 0, Plv = 0, Pao = 0, Psv = 0, Pra = 0, Prv = 0, Ppa = 0, Ppv = 0;
  // Volumes (mL)
  double Vla = 0, Vlv = 0, Vra = 0, Vrv = 0;
  // Fluxos (mL/s); positivo segue o sentido normal da circulação.
  double Qmv = 0, Qav = 0, Qtv = 0, Qpv = 0, Qsys = 0, Qpul = 0, Qvr = 0, Qpvr = 0;
};

struct Chamber {
  double Ees, V0, P0, lambda;
};

struct HemoParams {
  Chamber lv{1.62, 0.0, 0.161, 0.035};
  Chamber rv{0.35, 0.0, 0.082, 0.032};
  Chamber la{0.22, 0.0, 0.527, 0.050};
  Chamber ra{0.10, 0.0, 0.728, 0.050};

  double Cao = 2.81, Vu_ao = 500.0;   // complacência arterial sistêmica
  double Csv = 30.0, Vu_sv = 2900.0;  // complacência venosa sistêmica
  double Cpa = 3.5, Vu_pa = 100.0;    // artéria pulmonar
  double Cpv = 10.04, Vu_pv = 300.0;  // veias pulmonares

  double Rsys = 0.958;  // resistência vascular sistêmica
  double Rsv = 0.040;   // resistência de retorno venoso
  double Rpul = 0.060;  // resistência vascular pulmonar
  double Rpv = 0.010;   // resistência das veias pulmonares

  double Rmv = 0.005, Rtv = 0.004;                   // valvas AV (mmHg·s/mL)
  double Rav = 0.004, Lav = 0.0012, Kav = 2.0e-6;    // valva aórtica (R, inertância, coef. quadrático)
  double Rpvv = 0.003, Lpv = 0.0008, Kpvv = 1.0e-6;  // valva pulmonar
  double Zao = 0.03;                                 // impedância característica da raiz da aorta (mmHg·s/mL)
  double Zpa = 0.015;                                // impedância característica do tronco pulmonar
  double venousStressed = 153.3;                     // volume "estressado" inicial das veias sistêmicas (mL)
};

class HemodynamicModel {
 public:
  HemodynamicModel();

  void setParams(const HemoParams& p) { p_ = p; }
  // Reinicia os volumes a partir dos parâmetros atuais.
  void reset();
  HemoParams& mutableParams() { return p_; }
  void setValveDisease(const ValveDisease& d) { disease_ = d; }
  void setContractility(double c) { contractility_ = c; }
  void setAfterload(double a) { afterload_ = a; }
  void setPreload(double p) { preload_ = p; }

  // Avança `dt` segundos (RK4) com o acionamento mecânico `drive`.
  void step(double dt, const ChamberDrive& drive);

  const HemoState& state() const { return s_; }
  const HemoParams& params() const { return p_; }
  HemoSnapshot snapshot(const ChamberDrive& drive) const;
  double totalVolume() const;

  // Volumes de referência (diástole final em repouso), usados na animação 3D.
  static constexpr double kRefLv = 118.0, kRefRv = 127.0, kRefLa = 60.0, kRefRa = 48.0;

 private:
  HemoState derivative(const HemoState& s, const ChamberDrive& d, HemoSnapshot* out = nullptr) const;
  double vuSv() const;

  HemoParams p_;
  HemoState s_{};
  ValveDisease disease_{};
  double contractility_ = 1.0;
  double afterload_ = 1.0;
  double preload_ = 1.0;
};

// Forma temporal da ativação: sobe em `rise` segundos e relaxa em `fall`.
double activationShape(double tau, double rise, double fall);

}  // namespace cardiac
