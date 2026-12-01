#include "model/types.hpp"

#include <algorithm>

namespace cardiac {

namespace {

const std::array<RhythmInfo, static_cast<std::size_t>(Rhythm::Count)> kRhythms{{
    {Rhythm::Sinus, "Ritmo sinusal normal",
     "O nó sinoatrial dispara regularmente; o impulso passa pelo nó AV (PR ~160 ms) e ativa os ventrículos pelo "
     "sistema His-Purkinje (QRS estreito).",
     75, 50, 100},
    {Rhythm::SinusTachycardia, "Taquicardia sinusal",
     "Ritmo sinusal acima de 100 bpm. O enchimento ventricular encurta e o volume sistólico tende a cair.", 130, 101,
     200},
    {Rhythm::SinusBradycardia, "Bradicardia sinusal",
     "Ritmo sinusal abaixo de 60 bpm. Diástole longa e enchimento ventricular amplo.", 45, 30, 59},
    {Rhythm::AtrialFibrillation, "Fibrilação atrial (FA)",
     "Atividade atrial caótica: sem onda P e sem contração atrial efetiva. O nó AV conduz de forma irregularmente "
     "irregular.",
     110, 60, 180},
    {Rhythm::VentricularTachycardia, "Taquicardia ventricular (TV)",
     "Foco ventricular rápido e regular com QRS largo. Os átrios seguem independentes (dissociação AV) e o débito cai.",
     180, 130, 250},
    {Rhythm::VentricularFibrillation, "Fibrilação ventricular (FV)",
     "Ativação ventricular caótica sem contração coordenada: parada circulatória, pressões se equalizam.", 0, 0, 0},
    {Rhythm::AvBlock1, "BAV de 1º grau",
     "Todos os impulsos atriais conduzem, mas com intervalo PR prolongado (> 200 ms).", 70, 40, 110},
    {Rhythm::AvBlock2Type1, "BAV de 2º grau tipo I (Wenckebach)",
     "O PR aumenta progressivamente até que uma onda P não conduza (QRS ausente). Ciclos 4:3.", 75, 50, 110},
    {Rhythm::AvBlock2Type2, "BAV de 2º grau tipo II (Mobitz II)",
     "PR constante com falha súbita e intermitente de condução (3:2). Risco de progredir para BAV total.", 75, 50, 110},
    {Rhythm::AvBlock3, "BAV de 3º grau (total)",
     "Nenhum impulso atrial conduz. Os átrios seguem o nó sinusal e um marca-passo de escape ventricular (~38 bpm, QRS "
     "largo) comanda os ventrículos.",
     75, 50, 110},
}};

const std::array<ValveConditionInfo, static_cast<std::size_t>(ValveCondition::Count)> kValveConditions{{
    {ValveCondition::Normal, "Valvas normais", "Abertura plena e fechamento hermético."},
    {ValveCondition::AorticStenosis, "Estenose aórtica",
     "A valva aórtica abre mal: gradiente sistólico entre o ventrículo esquerdo e a aorta, sobrecarga de pressão no "
     "VE."},
    {ValveCondition::AorticRegurgitation, "Insuficiência aórtica",
     "A valva aórtica não veda: o sangue reflui da aorta para o VE na diástole (pressão de pulso ampla)."},
    {ValveCondition::MitralStenosis, "Estenose mitral",
     "O enchimento do VE é dificultado: o átrio esquerdo e a pressão pulmonar sobem, o VE enche pouco."},
    {ValveCondition::MitralRegurgitation, "Insuficiência mitral",
     "Parte do volume do VE reflui para o átrio esquerdo na sístole (onda v alta, sobrecarga de volume)."},
    {ValveCondition::TricuspidRegurgitation, "Insuficiência tricúspide",
     "Refluxo do ventrículo direito para o átrio direito na sístole (pressão venosa central elevada)."},
    {ValveCondition::PulmonaryStenosis, "Estenose pulmonar",
     "Obstrução da via de saída do ventrículo direito: pressão sistólica do VD elevada."},
}};

}  // namespace

const RhythmInfo& rhythmInfo(Rhythm r) {
  return kRhythms[static_cast<std::size_t>(r)];
}

const ValveConditionInfo& valveConditionInfo(ValveCondition c) {
  return kValveConditions[static_cast<std::size_t>(c)];
}

const char* valveName(Valve v) {
  switch (v) {
    case Valve::Mitral:
      return "Valva mitral";
    case Valve::Aortic:
      return "Valva aórtica";
    case Valve::Tricuspid:
      return "Valva tricúspide";
    case Valve::Pulmonary:
      return "Valva pulmonar";
    default:
      return "";
  }
}

ValveDisease makeValveDisease(ValveCondition condition, double severity) {
  ValveDisease d;
  const double s = std::clamp(severity, 0.0, 1.0);
  auto idx = [](Valve v) { return static_cast<std::size_t>(v); };
  switch (condition) {
    case ValveCondition::AorticStenosis:
      d.stenosis[idx(Valve::Aortic)] = s;
      break;
    case ValveCondition::AorticRegurgitation:
      d.regurgitation[idx(Valve::Aortic)] = s;
      break;
    case ValveCondition::MitralStenosis:
      d.stenosis[idx(Valve::Mitral)] = s;
      break;
    case ValveCondition::MitralRegurgitation:
      d.regurgitation[idx(Valve::Mitral)] = s;
      break;
    case ValveCondition::TricuspidRegurgitation:
      d.regurgitation[idx(Valve::Tricuspid)] = s;
      break;
    case ValveCondition::PulmonaryStenosis:
      d.stenosis[idx(Valve::Pulmonary)] = s;
      break;
    default:
      break;
  }
  return d;
}

}  // namespace cardiac
