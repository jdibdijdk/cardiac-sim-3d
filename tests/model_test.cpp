#include <algorithm>
#include <cmath>
#include <numeric>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "model/simulation.hpp"

using namespace cardiac;
using Catch::Matchers::WithinAbs;

namespace {

// Cria uma simulação já em regime permanente para os parâmetros dados.
Simulation makeSim(SimParams p, double settle = 15.0, bool record = false) {
  if (p.rate == 75.0) p.rate = rhythmInfo(p.rhythm).defaultRate;
  Simulation sim;
  sim.setParams(p);
  sim.setRecordEvents(record);
  sim.settle(settle);
  return sim;
}

struct PressureStats {
  double lvPeak = 0, laPeak = 0, rvPeak = 0, aoMax = 0, aoMin = 1e9;
};

// Avança e coleta extremos de pressão.
PressureStats observe(Simulation& sim, double seconds) {
  sim.advance(seconds);
  PressureStats s;
  const auto& h = sim.history();
  for (std::size_t i = 0; i < h.size(); ++i) {
    const Sample& x = h.at(i);
    s.lvPeak = std::max<double>(s.lvPeak, x.Plv);
    s.laPeak = std::max<double>(s.laPeak, x.Pla);
    s.rvPeak = std::max<double>(s.rvPeak, x.Prv);
    s.aoMax = std::max<double>(s.aoMax, x.Pao);
    s.aoMin = std::min<double>(s.aoMin, x.Pao);
  }
  return s;
}

double ratePerMinute(const std::vector<double>& times) {
  if (times.size() < 3) return 0.0;
  return 60.0 * static_cast<double>(times.size() - 1) / (times.back() - times.front());
}

std::vector<double> atrialTimes(const Simulation& s) {
  std::vector<double> t;
  for (const auto& e : s.atrialEvents()) t.push_back(e.time);
  return t;
}
std::vector<double> ventricularTimes(const Simulation& s) {
  std::vector<double> t;
  for (const auto& e : s.ventricularEvents()) t.push_back(e.time);
  return t;
}

}  // namespace

TEST_CASE("Catálogo: ritmos e valvas têm informações consistentes", "[catalogo]") {
  for (int i = 0; i < static_cast<int>(Rhythm::Count); ++i) {
    const auto& info = rhythmInfo(static_cast<Rhythm>(i));
    REQUIRE(static_cast<int>(info.id) == i);
    REQUIRE(std::string(info.name).size() > 3);
    REQUIRE(info.minRate <= info.defaultRate);
    REQUIRE(info.defaultRate <= info.maxRate);
  }
  for (int i = 0; i < static_cast<int>(ValveCondition::Count); ++i) {
    REQUIRE(static_cast<int>(valveConditionInfo(static_cast<ValveCondition>(i)).id) == i);
  }
  const auto d = makeValveDisease(ValveCondition::AorticStenosis, 0.6);
  REQUIRE(d.stenosis[static_cast<std::size_t>(Valve::Aortic)] == Catch::Approx(0.6));
  REQUIRE(d.regurgitation[static_cast<std::size_t>(Valve::Aortic)] == 0.0);
}

TEST_CASE("Ritmo sinusal normal produz hemodinâmica fisiológica", "[hemodinamica]") {
  auto sim = makeSim({});
  sim.advance(10.0);
  const Vitals& v = sim.vitals();
  CHECK_THAT(v.heartRate, WithinAbs(75.0, 3.0));
  CHECK(v.systolic > 105.0);
  CHECK(v.systolic < 140.0);
  CHECK(v.diastolic > 60.0);
  CHECK(v.diastolic < 90.0);
  CHECK(v.cardiacOutput > 4.0);
  CHECK(v.cardiacOutput < 6.5);
  CHECK(v.ejectionFraction > 50.0);
  CHECK(v.ejectionFraction < 72.0);
  CHECK(v.edv > 95.0);
  CHECK(v.edv < 150.0);
  CHECK(v.cvp > 1.0);
  CHECK(v.cvp < 9.0);
  CHECK(v.meanPap > 9.0);
  CHECK(v.meanPap < 22.0);
  CHECK_FALSE(v.circulatoryArrest);
}

TEST_CASE("O volume total de sangue é conservado", "[hemodinamica]") {
  auto sim = makeSim({});
  const double before = sim.model().totalVolume();
  sim.advance(8.0);
  REQUIRE_THAT(sim.model().totalVolume(), WithinAbs(before, 1e-6));
}

TEST_CASE("A simulação é determinística para a mesma semente", "[hemodinamica]") {
  SimParams p;
  p.rhythm = Rhythm::AtrialFibrillation;
  auto a = makeSim(p);
  auto b = makeSim(p);
  a.advance(5.0);
  b.advance(5.0);
  REQUIRE(a.hemo().Pao == b.hemo().Pao);
  REQUIRE(a.vitals().cardiacOutput == b.vitals().cardiacOutput);
}

TEST_CASE("Lei de Frank-Starling: mais pré-carga aumenta VDF e volume sistólico", "[hemodinamica]") {
  SimParams low;
  low.preload = 0.8;
  SimParams high;
  high.preload = 1.2;
  auto a = makeSim(low);
  auto b = makeSim(high);
  a.advance(8.0);
  b.advance(8.0);
  CHECK(b.vitals().edv > a.vitals().edv + 5.0);
  CHECK(b.vitals().strokeVolume > a.vitals().strokeVolume);
}

TEST_CASE("Maior contratilidade eleva a fração de ejeção", "[hemodinamica]") {
  SimParams weak;
  weak.contractility = 0.6;
  SimParams strong;
  strong.contractility = 1.4;
  auto a = makeSim(weak);
  auto b = makeSim(strong);
  a.advance(8.0);
  b.advance(8.0);
  CHECK(b.vitals().ejectionFraction > a.vitals().ejectionFraction + 8.0);
}

TEST_CASE("Taquicardia sinusal reduz enchimento e volume sistólico; bradicardia aumenta", "[ritmo]") {
  SimParams t;
  t.rhythm = Rhythm::SinusTachycardia;
  SimParams b;
  b.rhythm = Rhythm::SinusBradycardia;
  auto normal = makeSim({});
  auto tachy = makeSim(t);
  auto brady = makeSim(b);
  normal.advance(8.0);
  tachy.advance(8.0);
  brady.advance(8.0);
  CHECK_THAT(tachy.vitals().heartRate, WithinAbs(130.0, 4.0));
  CHECK_THAT(brady.vitals().heartRate, WithinAbs(45.0, 3.0));
  CHECK(tachy.vitals().strokeVolume < normal.vitals().strokeVolume);
  CHECK(brady.vitals().strokeVolume > normal.vitals().strokeVolume);
}

TEST_CASE("ECG: lei de Einthoven e polaridades esperadas", "[ecg]") {
  auto sim = makeSim({});
  sim.advance(6.0);
  double maxII = -1e9, minII = 1e9, minAvr = 1e9, minV1 = 1e9, maxV5 = -1e9, maxErr = 0.0, maxAvrSum = 0.0;
  const auto& h = sim.history();
  for (std::size_t i = 0; i < h.size(); ++i) {
    const auto& e = h.at(i).ecg;
    maxII = std::max<double>(maxII, e[LeadII]);
    minII = std::min<double>(minII, e[LeadII]);
    minAvr = std::min<double>(minAvr, e[LeadAVR]);
    minV1 = std::min<double>(minV1, e[LeadV1]);
    maxV5 = std::max<double>(maxV5, e[LeadV5]);
    maxErr = std::max<double>(maxErr, std::abs(e[LeadI] + e[LeadIII] - e[LeadII]));
    maxAvrSum = std::max<double>(maxAvrSum, std::abs(e[LeadAVR] + e[LeadAVL] + e[LeadAVF]));
  }
  CHECK(maxErr < 1e-4);      // I + III = II
  CHECK(maxAvrSum < 1e-4);   // aVR + aVL + aVF = 0
  CHECK(maxII > 0.6);        // R positiva em DII
  CHECK(maxII < 2.0);
  CHECK(minAvr < -0.4);      // aVR predominantemente negativa
  CHECK(minV1 < -0.5);       // onda S profunda em V1
  CHECK(maxV5 > 0.8);        // R alta em V5
  CHECK(minII > -0.3);       // sem inversões grandes em DII
}

TEST_CASE("BAV de 1º grau: PR prolongado e todos os P conduzem", "[ritmo]") {
  SimParams p;
  p.rhythm = Rhythm::AvBlock1;
  auto sim = makeSim(p, 5.0, true);
  sim.advance(30.0);
  const auto& a = sim.atrialEvents();
  const auto& v = sim.ventricularEvents();
  REQUIRE(a.size() > 20);
  REQUIRE(std::abs(static_cast<long>(a.size()) - static_cast<long>(v.size())) <= 2);
  for (std::size_t i = 5; i + 5 < v.size(); ++i) {
    const double pr = v[i].time - a[i].time;
    CHECK(pr > 0.30);
    CHECK(pr < 0.34);
  }
}

TEST_CASE("BAV 2º grau tipo I (Wenckebach): PR cresce até uma onda P bloqueada", "[ritmo]") {
  SimParams p;
  p.rhythm = Rhythm::AvBlock2Type1;
  auto sim = makeSim(p, 5.0, true);
  sim.advance(40.0);
  const auto& a = sim.atrialEvents();
  const auto& v = sim.ventricularEvents();
  REQUIRE(a.size() > 30);
  const double ratio = static_cast<double>(v.size()) / static_cast<double>(a.size());
  CHECK_THAT(ratio, WithinAbs(0.75, 0.04));  // ciclos 4:3

  // Para cada QRS, mede o PR do P que o precedeu e verifica o alongamento progressivo.
  std::vector<double> pr;
  std::size_t ia = 0;
  for (const auto& e : v) {
    while (ia + 1 < a.size() && a[ia + 1].time < e.time) ++ia;
    pr.push_back(e.time - a[ia].time);
  }
  int increases = 0, resets = 0;
  for (std::size_t i = 1; i < pr.size(); ++i) {
    if (pr[i] > pr[i - 1] + 0.02) ++increases;
    if (pr[i] < pr[i - 1] - 0.05) ++resets;
  }
  CHECK(increases > 10);
  CHECK(resets > 5);
  CHECK(*std::max_element(pr.begin(), pr.end()) > 0.30);
  CHECK(*std::min_element(pr.begin(), pr.end()) < 0.20);
}

TEST_CASE("BAV 2º grau tipo II (Mobitz II): PR fixo com falhas súbitas", "[ritmo]") {
  SimParams p;
  p.rhythm = Rhythm::AvBlock2Type2;
  auto sim = makeSim(p, 5.0, true);
  sim.advance(40.0);
  const auto& a = sim.atrialEvents();
  const auto& v = sim.ventricularEvents();
  const double ratio = static_cast<double>(v.size()) / static_cast<double>(a.size());
  CHECK_THAT(ratio, WithinAbs(2.0 / 3.0, 0.04));
  std::size_t ia = 0;
  for (const auto& e : v) {
    while (ia + 1 < a.size() && a[ia + 1].time < e.time) ++ia;
    CHECK_THAT(e.time - a[ia].time, WithinAbs(0.20, 0.005));
  }
}

TEST_CASE("BAV total: átrios e ventrículos dissociados com escape ventricular lento", "[ritmo]") {
  SimParams p;
  p.rhythm = Rhythm::AvBlock3;
  auto sim = makeSim(p, 5.0, true);
  sim.advance(40.0);
  CHECK_THAT(ratePerMinute(atrialTimes(sim)), WithinAbs(75.0, 4.0));
  CHECK_THAT(ratePerMinute(ventricularTimes(sim)), WithinAbs(38.0, 3.0));
  for (const auto& e : sim.ventricularEvents()) CHECK(e.wide);
  CHECK(sim.vitals().cardiacOutput < 4.0);
}

TEST_CASE("Fibrilação atrial: sem ondas P, resposta ventricular irregular", "[ritmo]") {
  SimParams p;
  p.rhythm = Rhythm::AtrialFibrillation;
  auto sim = makeSim(p, 5.0, true);
  sim.advance(40.0);
  CHECK(sim.atrialEvents().empty());
  const auto t = ventricularTimes(sim);
  REQUIRE(t.size() > 40);
  std::vector<double> rr;
  for (std::size_t i = 1; i < t.size(); ++i) rr.push_back(t[i] - t[i - 1]);
  const double mean = std::accumulate(rr.begin(), rr.end(), 0.0) / static_cast<double>(rr.size());
  double var = 0;
  for (double x : rr) var += (x - mean) * (x - mean);
  var /= static_cast<double>(rr.size());
  CHECK(std::sqrt(var) / mean > 0.15);  // coeficiente de variação alto
  CHECK_THAT(60.0 / mean, WithinAbs(110.0, 15.0));
  for (const auto& e : sim.ventricularEvents()) CHECK_FALSE(e.wide);
}

TEST_CASE("Taquicardia ventricular: QRS largo rápido e queda do débito", "[ritmo]") {
  SimParams p;
  p.rhythm = Rhythm::VentricularTachycardia;
  auto sim = makeSim(p, 5.0, true);
  sim.advance(20.0);
  CHECK_THAT(ratePerMinute(ventricularTimes(sim)), WithinAbs(180.0, 6.0));
  for (const auto& e : sim.ventricularEvents()) CHECK(e.wide);
  // Átrios seguem independentes (dissociação AV).
  CHECK_THAT(ratePerMinute(atrialTimes(sim)), WithinAbs(75.0, 4.0));
  auto normal = makeSim({});
  normal.advance(8.0);
  CHECK(sim.vitals().strokeVolume < 0.7 * normal.vitals().strokeVolume);
  CHECK(sim.vitals().meanArterial < normal.vitals().meanArterial);
}

TEST_CASE("Fibrilação ventricular: parada circulatória e equalização de pressões", "[ritmo]") {
  SimParams p;
  p.rhythm = Rhythm::VentricularFibrillation;
  auto sim = makeSim(p, 3.0, true);
  sim.advance(25.0);
  CHECK(sim.ventricularEvents().empty());
  CHECK(sim.vitals().circulatoryArrest);
  CHECK(sim.vitals().cardiacOutput == 0.0);
  const auto& h = sim.hemo();
  CHECK(h.Pao < 25.0);
  CHECK(std::abs(h.Pao - h.Pra) < 15.0);  // pressões tendem à pressão média de enchimento
  // O ECG deve oscilar de forma caótica (amplitude apreciável).
  float mx = -1e9f, mn = 1e9f;
  for (std::size_t i = 0; i < sim.history().size(); ++i) {
    mx = std::max(mx, sim.history().at(i).ecg[LeadII]);
    mn = std::min(mn, sim.history().at(i).ecg[LeadII]);
  }
  CHECK(mx - mn > 0.3f);
}

TEST_CASE("Estenose aórtica: gradiente sistólico VE-aorta e pressão de pulso baixa", "[valvas]") {
  SimParams p;
  p.valve = ValveCondition::AorticStenosis;
  p.valveSeverity = 0.8;
  auto sim = makeSim(p);
  const auto s = observe(sim, 8.0);
  CHECK(s.lvPeak - s.aoMax > 25.0);
  auto normal = makeSim({});
  const auto n = observe(normal, 8.0);
  CHECK(n.lvPeak - n.aoMax < 15.0);
  CHECK(s.aoMax - s.aoMin < n.aoMax - n.aoMin);  // pulso "parvus"
}

TEST_CASE("Insuficiência aórtica: pressão de pulso ampla e VE dilatado", "[valvas]") {
  SimParams p;
  p.valve = ValveCondition::AorticRegurgitation;
  p.valveSeverity = 0.8;
  auto sim = makeSim(p);
  auto normal = makeSim({});
  sim.advance(8.0);
  normal.advance(8.0);
  const auto pulse = [](const Simulation& s) { return s.vitals().systolic - s.vitals().diastolic; };
  CHECK(pulse(sim) > pulse(normal) + 20.0);
  CHECK(sim.vitals().edv > normal.vitals().edv + 20.0);
  CHECK(sim.vitals().strokeVolume < normal.vitals().strokeVolume);  // fluxo efetivo menor
}

TEST_CASE("Insuficiência mitral: onda v no átrio esquerdo e fração de ejeção alta", "[valvas]") {
  SimParams p;
  p.valve = ValveCondition::MitralRegurgitation;
  p.valveSeverity = 0.8;
  auto sim = makeSim(p);
  auto normal = makeSim({});
  const auto s = observe(sim, 8.0);
  const auto n = observe(normal, 8.0);
  CHECK(s.laPeak > n.laPeak + 3.0);
  CHECK(sim.vitals().ejectionFraction > normal.vitals().ejectionFraction + 5.0);
  CHECK(sim.vitals().strokeVolume < normal.vitals().strokeVolume);
}

TEST_CASE("Estenose mitral: átrio esquerdo e pressão pulmonar elevados", "[valvas]") {
  SimParams p;
  p.valve = ValveCondition::MitralStenosis;
  p.valveSeverity = 0.8;
  auto sim = makeSim(p);
  auto normal = makeSim({});
  sim.advance(8.0);
  normal.advance(8.0);
  CHECK(sim.vitals().meanLap > normal.vitals().meanLap + 4.0);
  CHECK(sim.vitals().meanPap > normal.vitals().meanPap + 3.0);
  CHECK(sim.vitals().edv < normal.vitals().edv);
}

TEST_CASE("Estenose pulmonar e insuficiência tricúspide afetam o coração direito", "[valvas]") {
  SimParams ps;
  ps.valve = ValveCondition::PulmonaryStenosis;
  ps.valveSeverity = 0.8;
  auto sim = makeSim(ps);
  auto normal = makeSim({});
  const auto s = observe(sim, 8.0);
  const auto n = observe(normal, 8.0);
  CHECK(s.rvPeak > n.rvPeak + 5.0);

  SimParams pt;
  pt.valve = ValveCondition::TricuspidRegurgitation;
  pt.valveSeverity = 0.9;
  auto tr = makeSim(pt);
  tr.advance(8.0);
  normal.advance(1.0);
  CHECK(tr.vitals().cvp > normal.vitals().cvp);
}

TEST_CASE("Mudança de ritmo em tempo de execução não quebra o modelo", "[ritmo]") {
  Simulation sim;
  for (int r = 0; r < static_cast<int>(Rhythm::Count); ++r) {
    SimParams p;
    p.rhythm = static_cast<Rhythm>(r);
    p.rate = rhythmInfo(p.rhythm).defaultRate;
    sim.setParams(p);
    sim.advance(4.0);
    REQUIRE(std::isfinite(sim.hemo().Pao));
    REQUIRE(std::isfinite(sim.hemo().Plv));
    REQUIRE(sim.hemo().Vlv > 0.0);
    REQUIRE(sim.hemo().Vlv < 500.0);
  }
}
