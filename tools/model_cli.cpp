// Ferramenta de linha de comando: executa o modelo fisiológico sem interface gráfica
// e imprime os indicadores clínicos (ou as curvas em CSV).
//
// Uso: model_cli [--rhythm N] [--rate bpm] [--valve N] [--severity 0..1]
//                [--contractility x] [--preload x] [--afterload x]
//                [--seconds s] [--csv arquivo]
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "model/simulation.hpp"

using namespace cardiac;

int main(int argc, char** argv) {
  SimParams p;
  double seconds = 10.0;
  std::string csv;
  bool rateGiven = false;
  std::vector<std::string> overrides;
  for (int i = 1; i < argc; ++i) {
    auto next = [&](const char* name) -> const char* {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "Faltou o valor de %s\n", name);
        std::exit(2);
      }
      return argv[++i];
    };
    if (!std::strcmp(argv[i], "--rhythm"))
      p.rhythm = static_cast<Rhythm>(std::atoi(next("--rhythm")));
    else if (!std::strcmp(argv[i], "--rate")) {
      p.rate = std::atof(next("--rate"));
      rateGiven = true;
    } else if (!std::strcmp(argv[i], "--valve"))
      p.valve = static_cast<ValveCondition>(std::atoi(next("--valve")));
    else if (!std::strcmp(argv[i], "--severity"))
      p.valveSeverity = std::atof(next("--severity"));
    else if (!std::strcmp(argv[i], "--contractility"))
      p.contractility = std::atof(next("--contractility"));
    else if (!std::strcmp(argv[i], "--preload"))
      p.preload = std::atof(next("--preload"));
    else if (!std::strcmp(argv[i], "--afterload"))
      p.afterload = std::atof(next("--afterload"));
    else if (!std::strcmp(argv[i], "--seconds"))
      seconds = std::atof(next("--seconds"));
    else if (!std::strcmp(argv[i], "--csv"))
      csv = next("--csv");
    else if (!std::strcmp(argv[i], "--set"))
      overrides.emplace_back(next("--set"));
    else {
      std::fprintf(stderr, "Argumento desconhecido: %s\n", argv[i]);
      return 2;
    }
  }
  if (!rateGiven) p.rate = rhythmInfo(p.rhythm).defaultRate;

  Simulation sim;
  // Ajuste fino de parâmetros hemodinâmicos: --set lv.ees=2.0 --set rsys=1.1 ...
  HemoParams hp = sim.model().params();
  for (const auto& kv : overrides) {
    const auto eq = kv.find('=');
    if (eq == std::string::npos) continue;
    const std::string k = kv.substr(0, eq);
    const double val = std::atof(kv.c_str() + eq + 1);
    struct Entry {
      const char* name;
      double* ref;
    };
    const Entry table[] = {
        {"lv.ees", &hp.lv.Ees}, {"lv.v0", &hp.lv.V0}, {"lv.p0", &hp.lv.P0},   {"lv.lambda", &hp.lv.lambda},
        {"rv.ees", &hp.rv.Ees}, {"rv.v0", &hp.rv.V0}, {"rv.p0", &hp.rv.P0},   {"rv.lambda", &hp.rv.lambda},
        {"la.ees", &hp.la.Ees}, {"la.p0", &hp.la.P0}, {"ra.ees", &hp.ra.Ees}, {"ra.p0", &hp.ra.P0},
        {"cao", &hp.Cao},       {"csv", &hp.Csv},     {"cpa", &hp.Cpa},       {"cpv", &hp.Cpv},
        {"vusv", &hp.Vu_sv},    {"rsys", &hp.Rsys},   {"rsv", &hp.Rsv},       {"rpul", &hp.Rpul},
        {"rpv", &hp.Rpv},       {"rmv", &hp.Rmv},     {"rtv", &hp.Rtv},       {"vstress", &hp.venousStressed},
        {"zao", &hp.Zao},       {"zpa", &hp.Zpa},     {"lav", &hp.Lav},       {"lpv", &hp.Lpv}};
    bool found = false;
    for (const auto& e : table)
      if (k == e.name) {
        *e.ref = val;
        found = true;
      }
    if (!found) {
      std::fprintf(stderr, "Parametro desconhecido: %s\n", k.c_str());
      return 2;
    }
  }
  sim.modelMutable().setParams(hp);
  sim.modelMutable().reset();
  sim.setParams(p);
  sim.setRecordEvents(true);
  sim.settle(12.0);  // regime permanente
  sim.advance(seconds);

  const Vitals& v = sim.vitals();
  std::printf("Ritmo: %s | Valva: %s (gravidade %.2f)\n", rhythmInfo(p.rhythm).name, valveConditionInfo(p.valve).name,
              p.valveSeverity);
  std::printf("FC %.0f bpm | PA %.0f/%.0f (PAM %.0f) mmHg | DC %.2f L/min | VS %.0f mL | FE %.0f%%\n", v.heartRate,
              v.systolic, v.diastolic, v.meanArterial, v.cardiacOutput, v.strokeVolume, v.ejectionFraction);
  std::printf("VDF %.0f mL | VSF %.0f mL | PVC %.1f | PAP media %.1f | PAE media %.1f mmHg\n", v.edv, v.esv, v.cvp,
              v.meanPap, v.meanLap);

  double maxLv = 0, maxLa = 0, maxRv = 0, minLv = 1e9;
  for (std::size_t i = 0; i < sim.history().size(); ++i) {
    const Sample& s = sim.history().at(i);
    maxLv = std::max<double>(maxLv, s.Plv);
    minLv = std::min<double>(minLv, s.Plv);
    maxLa = std::max<double>(maxLa, s.Pla);
    maxRv = std::max<double>(maxRv, s.Prv);
  }
  std::printf("Pico PVE %.0f | PVE min %.1f | Pico PAE %.1f | Pico PVD %.0f mmHg\n", maxLv, minLv, maxLa, maxRv);

  if (!csv.empty()) {
    std::FILE* f = std::fopen(csv.c_str(), "w");
    if (!f) return 1;
    std::fprintf(f, "t,I,II,III,aVR,aVL,aVF,V1,V2,V3,V4,V5,V6,Pao,Plv,Pla,Prv,Ppa,Pra,Vlv,Vrv,Vla,Vra,Qao,Qmv\n");
    for (std::size_t i = 0; i < sim.history().size(); ++i) {
      const Sample& s = sim.history().at(i);
      std::fprintf(f, "%.4f", static_cast<double>(s.t));
      for (float e : s.ecg) std::fprintf(f, ",%.4f", static_cast<double>(e));
      std::fprintf(f, ",%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f\n", static_cast<double>(s.Pao),
                   static_cast<double>(s.Plv), static_cast<double>(s.Pla), static_cast<double>(s.Prv),
                   static_cast<double>(s.Ppa), static_cast<double>(s.Pra), static_cast<double>(s.Vlv),
                   static_cast<double>(s.Vrv), static_cast<double>(s.Vla), static_cast<double>(s.Vra),
                   static_cast<double>(s.Qao), static_cast<double>(s.Qmv));
    }
    std::fclose(f);
  }
  return 0;
}
