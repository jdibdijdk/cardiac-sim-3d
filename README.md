# Simulador Cardíaco 3D

Simulador **interativo e funcional** do coração humano em **C++20**, com anatomia 3D gerada proceduralmente,
fisiologia em tempo real (ciclo cardíaco, condução elétrica, ECG de 12 derivações, hemodinâmica de circuito fechado)
e um conjunto de ritmos e doenças valvares para explorar. Interface e documentação em português (PT-BR).

![Vista anterior](docs/images/anterior.png)

> **Aviso:** ferramenta **educacional**. Os modelos são simplificados e não substituem avaliação clínica; o programa
> não é um dispositivo médico.

## Destaques

* **Coração 3D procedural** — 4 câmaras com parede miocárdica, septo, valvas, grandes vasos (aorta com ramos do arco,
  tronco pulmonar, veias cavas e pulmonares) e coronárias. A malha é gerada por campos de distância assinada na
  inicialização (sem arquivos de modelo externos).
* **Contração real** — as câmaras se deformam de acordo com os **volumes calculados pelo modelo hemodinâmico**; os folhetos
  valvares abrem e fecham conforme o fluxo.
* **Corte transversal** com tampa da parede miocárdica para ver o interior das câmaras e das valvas.
* **Sangue circulando** — partículas seguem os fluxos do modelo (vermelho oxigenado, azul desoxigenado); o
  **refluxo** das insuficiências valvares aparece nas partículas.
* **Mapa de ativação elétrica** sincronizado ao ECG: nó sinusal → átrios → nó AV → ventrículos, além de
  padrões caóticos na fibrilação.
* **ECG de 12 derivações**, **diagrama de Wiggers** e **alças pressão-volume** (com ESPVR/EDPVR) ao vivo.
* **Ritmos:** sinusal, taquicardia e bradicardia sinusais, fibrilação atrial, taquicardia ventricular, fibrilação
  ventricular, BAV de 1º grau, 2º grau tipo I (Wenckebach), 2º grau tipo II (Mobitz) e 3º grau.
* **Doenças valvares** (com gravidade ajustável): estenose aórtica, mitral e pulmonar; insuficiência aórtica, mitral e
  tricúspide.
* **Seleção por clique** de câmaras, vasos e valvas, com descrição e valores em tempo real; sinais vitais com faixas
  de referência; controles de contratilidade, volemia (pré-carga) e resistência vascular (pós-carga).

| Corte transversal | Mapa de ativação elétrica |
|---|---|
| ![Corte](docs/images/corte.png) | ![Ativação](docs/images/ativacao.png) |

| Diagrama de Wiggers | Alça pressão-volume (estenose aórtica) |
|---|---|
| ![Wiggers](docs/images/wiggers.png) | ![Alça P-V](docs/images/alca-pv.png) |

![Fibrilação atrial](docs/images/fibrilacao-atrial.png)

## Como compilar

Requisitos: compilador C++20 (MSVC 2022, GCC 11+ ou Clang 14+), **CMake 3.21+**, Git, uma GPU com **OpenGL 3.3**.
As dependências (SDL2, Dear ImGui, ImPlot, GLM, Catch2) são baixadas automaticamente pelo CMake; o SDL2 do sistema é
usado se existir.

### Windows (Visual Studio 2022 ou mais recente)

```powershell
cmake --preset windows-msvc
cmake --build --preset windows-msvc
build\windows-msvc\src\Release\cardiac_sim.exe
```

### Linux

```bash
sudo apt install build-essential cmake ninja-build libsdl2-dev libgl-dev   # Debian/Ubuntu
cmake --preset linux-release
cmake --build --preset linux-release
./build/linux-release/src/cardiac_sim
```

### Somente o modelo e os testes (sem SDL/OpenGL)

```bash
cmake --preset tests-only && cmake --build --preset tests-only && ctest --preset tests-only
```

### Opções do CMake

| Opção | Padrão | Descrição |
|-------|--------|-----------|
| `CARDIAC_BUILD_APP` | `ON` | compila o aplicativo gráfico |
| `CARDIAC_BUILD_TESTS` | `ON` | compila os testes (Catch2) |
| `CARDIAC_ENABLE_CLANG_TIDY` | `OFF` | roda o clang-tidy durante a compilação |
| `CARDIAC_WARNINGS_AS_ERRORS` | `OFF` | trata avisos como erros |

## Como usar

| Ação | Controle |
|------|----------|
| Girar | arrastar com o botão esquerdo |
| Mover | botão direito ou do meio |
| Zoom | roda do mouse |
| Selecionar câmara/vaso/valva | clique (sem arrastar) |
| Pausar / continuar | `Espaço` |
| Corte transversal / mapa elétrico / partículas / rótulos | `C` / `A` / `P` / `L` |
| Reiniciar câmera | `R` |

No painel esquerdo escolha predefinições clínicas, ritmo, doença valvar e condições hemodinâmicas. **Dica:** ative o
corte transversal (`C`) ou reduza a opacidade do miocárdio para ver o sangue circulando e os folhetos das valvas.

### Linha de comando

```text
cardiac_sim --help
cardiac_sim --preset 1                                   # abre já com estenose aórtica
cardiac_sim --rhythm 3 --activation --clip               # FA com mapa elétrico e corte
cardiac_sim --screenshot saida.png --seconds 5 --clip    # modo sem interação: salva um PNG
```

`model_cli` executa só o modelo fisiológico (sem gráficos) e imprime os indicadores — útil para experimentos e testes:

```bash
./build/linux-release/src/model_cli --rhythm 3 --seconds 20
./build/linux-release/src/model_cli --valve 1 --severity 0.8 --csv curvas.csv
```

## Estrutura do projeto

```text
src/model/      ritmos, ECG, hemodinâmica, sinais vitais   (C++ puro, sem dependências)
src/geometry/   anatomia procedural (SDF) e malha 3D       (GLM)
src/render/     OpenGL: shaders, renderizador, partículas, câmera
src/ui/         interface Dear ImGui + ImPlot (em português)
src/app/        janela SDL2, laço principal, seleção por raio, capturas
tests/          testes unitários (Catch2): modelo, geometria e partículas
tools/          model_cli e geometry_slices (cortes 2D do campo de distância)
docs/MODELO.md  descrição detalhada do modelo e valores de validação
```

Detalhes do modelo (equações, parâmetros, calibração e limitações) em [docs/MODELO.md](docs/MODELO.md).

## Testes e qualidade

```bash
ctest --test-dir build --output-on-failure
```

Os testes verificam, entre outros: faixas fisiológicas em ritmo sinusal, conservação do volume de sangue, lei de
Frank-Starling, lei de Einthoven nas derivações do ECG, padrões de condução dos bloqueios AV (Wenckebach 4:3,
Mobitz 3:2, dissociação AV), irregularidade da FA, parada circulatória na FV, gradientes e refluxos de cada doença
valvar, malha 3D fechada e com volume correto e o movimento das partículas. O CI (GitHub Actions) compila e testa no
Windows (MSVC) e no Linux, verifica o formato com `clang-format` e gera uma captura de tela de verificação.
Estilo: `.clang-format`; análise estática opcional: `.clang-tidy`.

## Licença

[MIT](LICENSE). Bibliotecas de terceiros: ver [third_party/README.md](third_party/README.md).
