#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "app/app.hpp"

namespace {

void printHelp(const char* exe) {
  std::printf(
      "Simulador Cardíaco 3D\n\n"
      "Uso: %s [opções]\n\n"
      "Janela:\n"
      "  --width N --height N     tamanho da janela (padrão 1600x950)\n"
      "  --no-vsync               desativa a sincronização vertical\n"
      "  --mesh-cell cm           resolução da malha do coração (padrão 0.09; menor = mais detalhe)\n\n"
      "Estado inicial:\n"
      "  --preset N               predefinição clínica 0..8 (0 normal, 1 estenose aórtica, ...)\n"
      "  --rhythm N --rate bpm    ritmo (0..9) e frequência\n"
      "  --valve N --severity x   doença valvar (0..6) e gravidade (0..1)\n"
      "  --clip [--clip-pos cm --clip-az graus --clip-el graus]   plano de corte\n"
      "  --activation             mapa de ativação elétrica\n"
      "  --no-particles --no-labels --opacity x\n"
      "  --tab N                  aba de gráficos (0 ECG, 1 Wiggers, 2 alça P-V)\n"
      "  --select N               seleciona a estrutura N (0..8)  --select-valve N (0..3)\n"
      "  --yaw rad --pitch rad --distance cm\n\n"
      "Captura de tela (sem interação):\n"
      "  --screenshot arquivo.png [--seconds s]   renderiza um quadro e salva em PNG\n"
      "  --wait-qrs | --wait-systole | --wait-p   na captura, avança até o meio do QRS, o pico da sístole ou o meio da "
      "onda P\n",
      exe);
}

}  // namespace

int main(int argc, char** argv) {
  cardiac::AppOptions o;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    auto next = [&]() -> const char* {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "Faltou o valor de %s\n", a.c_str());
        std::exit(2);
      }
      return argv[++i];
    };
    if (a == "--help" || a == "-h") {
      printHelp(argv[0]);
      return 0;
    } else if (a == "--width")
      o.width = std::atoi(next());
    else if (a == "--height")
      o.height = std::atoi(next());
    else if (a == "--no-vsync")
      o.vsync = false;
    else if (a == "--mesh-cell")
      o.meshCell = static_cast<float>(std::atof(next()));
    else if (a == "--screenshot")
      o.screenshotPath = next();
    else if (a == "--seconds")
      o.simSeconds = std::atof(next());
    else if (a == "--preset")
      o.preset = std::atoi(next());
    else if (a == "--rhythm")
      o.rhythm = std::atoi(next());
    else if (a == "--rate")
      o.rate = std::atof(next());
    else if (a == "--valve")
      o.valve = std::atoi(next());
    else if (a == "--severity")
      o.severity = std::atof(next());
    else if (a == "--clip")
      o.clip = true;
    else if (a == "--clip-pos")
      o.clipPos = static_cast<float>(std::atof(next()));
    else if (a == "--clip-az")
      o.clipAzimuth = static_cast<float>(std::atof(next()));
    else if (a == "--clip-el")
      o.clipElevation = static_cast<float>(std::atof(next()));
    else if (a == "--activation")
      o.activation = true;
    else if (a == "--wait-qrs")
      o.waitVentSec = 0.056;
    else if (a == "--wait-systole")
      o.waitVentSec = 0.19;
    else if (a == "--wait-p")
      o.waitAtrialSec = 0.050;
    else if (a == "--no-particles")
      o.noParticles = true;
    else if (a == "--no-labels")
      o.noLabels = true;
    else if (a == "--opacity")
      o.opacity = static_cast<float>(std::atof(next()));
    else if (a == "--tab")
      o.tab = std::atoi(next());
    else if (a == "--select")
      o.selectStructure = std::atoi(next());
    else if (a == "--select-valve")
      o.selectValve = std::atoi(next());
    else if (a == "--click") {
      o.clickX = static_cast<float>(std::atof(next()));
      o.clickY = static_cast<float>(std::atof(next()));
    } else if (a == "--yaw")
      o.yaw = static_cast<float>(std::atof(next()));
    else if (a == "--pitch")
      o.pitch = static_cast<float>(std::atof(next()));
    else if (a == "--distance")
      o.distance = static_cast<float>(std::atof(next()));
    else {
      std::fprintf(stderr, "Argumento desconhecido: %s (use --help)\n", a.c_str());
      return 2;
    }
  }
  cardiac::App app(o);
  return app.run();
}
