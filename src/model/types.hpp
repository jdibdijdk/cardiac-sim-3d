// Tipos básicos do modelo fisiológico: ritmos, valvas e parâmetros da simulação.
#pragma once

#include <array>
#include <cstdint>

namespace cardiac {

// Ritmos cardíacos disponíveis como predefinição.
enum class Rhythm : int {
  Sinus,                    // ritmo sinusal normal
  SinusTachycardia,         // taquicardia sinusal
  SinusBradycardia,         // bradicardia sinusal
  AtrialFibrillation,       // fibrilação atrial (FA)
  VentricularTachycardia,   // taquicardia ventricular (TV)
  VentricularFibrillation,  // fibrilação ventricular (FV)
  AvBlock1,                 // bloqueio atrioventricular de 1º grau
  AvBlock2Type1,            // BAV de 2º grau tipo I (Wenckebach / Mobitz I)
  AvBlock2Type2,            // BAV de 2º grau tipo II (Mobitz II)
  AvBlock3,                 // BAV de 3º grau (total)
  Count
};

// Valvas cardíacas (ordem usada nos vetores de gravidade).
enum class Valve : int { Mitral, Aortic, Tricuspid, Pulmonary, Count };

// Doenças valvares disponíveis como predefinição.
enum class ValveCondition : int {
  Normal,
  AorticStenosis,          // estenose aórtica
  AorticRegurgitation,     // insuficiência aórtica
  MitralStenosis,          // estenose mitral
  MitralRegurgitation,     // insuficiência mitral
  TricuspidRegurgitation,  // insuficiência tricúspide
  PulmonaryStenosis,       // estenose pulmonar
  Count
};

constexpr int kValveCount = static_cast<int>(Valve::Count);

// Gravidade (0 = normal, 1 = crítica) de estenose e regurgitação em cada valva.
struct ValveDisease {
  std::array<double, kValveCount> stenosis{};
  std::array<double, kValveCount> regurgitation{};
};

// Parâmetros ajustáveis pelo usuário.
struct SimParams {
  Rhythm rhythm = Rhythm::Sinus;
  // Frequência (bpm). Nos ritmos sinusais e BAV é a frequência atrial; na FA e na TV
  // é a frequência ventricular média.
  double rate = 75.0;
  double contractility = 1.0;  // multiplicador da elastância ventricular (0,3 a 2,0)
  double preload = 1.0;        // volemia efetiva, multiplicador (0,5 a 1,5)
  double afterload = 1.0;      // resistência vascular sistêmica, multiplicador (0,5 a 2,5)
  ValveCondition valve = ValveCondition::Normal;
  double valveSeverity = 0.7;  // 0 a 1
};

// Informações descritivas (em português) sobre cada ritmo.
struct RhythmInfo {
  Rhythm id;
  const char* name;
  const char* description;
  double defaultRate;
  double minRate;
  double maxRate;
};

struct ValveConditionInfo {
  ValveCondition id;
  const char* name;
  const char* description;
};

const RhythmInfo& rhythmInfo(Rhythm r);
const ValveConditionInfo& valveConditionInfo(ValveCondition c);
const char* valveName(Valve v);

// Converte a doença valvar escolhida e sua gravidade em vetores por valva.
ValveDisease makeValveDisease(ValveCondition condition, double severity);

}  // namespace cardiac
