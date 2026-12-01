# Modelo fisiológico e técnico

Este documento descreve como o simulador representa o coração. O objetivo é **didático**: os modelos são
simplificados, calibrados para reproduzir valores de um adulto saudável em repouso e as tendências qualitativas de
cada doença. **Não é um dispositivo médico e não deve ser usado para diagnóstico ou decisão clínica.**

O código fica em três bibliotecas independentes:

| Biblioteca | Pasta | Dependências | Conteúdo |
|------------|-------|--------------|----------|
| `cardiac_model` | `src/model` | nenhuma | ritmos, ECG, hemodinâmica, sinais vitais |
| `cardiac_geometry` | `src/geometry` | GLM | anatomia procedural, malha 3D |
| aplicativo | `src/render`, `src/ui`, `src/app` | SDL2, OpenGL, ImGui, ImPlot | renderização e interface |

## 1. Sistema de condução e ritmos (`model/rhythm`)

O `RhythmGenerator` produz dois fluxos de eventos no tempo de simulação:

* **atriais** (despolarização atrial organizada, onda P);
* **ventriculares** (complexo QRS), com duração, intervalo RR e indicador de origem ventricular (QRS largo).

| Ritmo | Como é gerado |
|-------|---------------|
| Sinusal / taquicardia / bradicardia | nó sinusal regular com variabilidade respiratória de 2,5 %; condução pelo nó AV com PR ≈ 160 ms |
| FA | sem eventos atriais; resposta ventricular log-normal (σ = 0,28), "irregularmente irregular" |
| TV | foco ventricular regular de 130–250 bpm, QRS largo (150 ms); átrios independentes a 75 bpm |
| FV | sem eventos organizados; ECG caótico; contração ventricular desorganizada |
| BAV 1º grau | PR fixo de 320 ms |
| BAV 2º grau tipo I | Wenckebach 4:3 — PR de 180, 260 e 330 ms e depois uma onda P bloqueada |
| BAV 2º grau tipo II | Mobitz 3:2 — PR fixo de 200 ms com uma onda P bloqueada em cada três |
| BAV 3º grau | átrios a 75 bpm; escape ventricular a ~38 bpm com QRS largo (dissociação AV) |

Há um período refratário ventricular de 250 ms: ativações mais próximas que isso são descartadas.

## 2. ECG de 12 derivações (`model/ecg`)

A atividade elétrica é um **dipolo cardíaco equivalente** `p(t)` (vetor 3D, referencial x = esquerda, y = superior,
z = anterior) formado por somas de gaussianas:

* onda P: componente do átrio direito (anterior) seguida do esquerdo (posterior) — gera P bifásica em V1;
* QRS: ativação septal, parede livre do VE e região basal posterior (r em V1 / q em V6, S profunda em V1);
* onda T concordante com o QRS (QT por Bazett, `QT = 0,40·√RR`);
* batimentos de origem ventricular: complexo largo e T discordante;
* FA: ondas *f* de 6–10 Hz; FV: soma de osciladores caóticos.

Cada derivação é a projeção do dipolo no seu eixo (I, II, III com os eixos de Einthoven; aVR, aVL e aVF pelas
fórmulas de Goldberger; V1–V6 por vetores de posição no tórax, com ganho 2,4). Por construção valem a **lei de
Einthoven** (I + III = II) e aVR + aVL + aVF = 0, o que é verificado nos testes.

## 3. Hemodinâmica (`model/hemodynamics`)

Modelo de **parâmetros concentrados em circuito fechado**, integrado por Runge-Kutta de 4ª ordem com passo de 0,5 ms:

```
veias sistêmicas -> AD -> VD -> a. pulmonar -> veias pulmonares -> AE -> VE -> aorta -> arteríolas -> veias
```

**Câmaras** (elastância variável no tempo, Suga/Sagawa):

```
P(V, t) = e(t) · Ees · (V − V0) + (1 − e(t)) · P0 · (exp(λ·(V − V0)) − 1)
```

`e(t)` sobe como cosseno elevado (pico em ~170 ms no VE, escalado por √RR) e relaxa em ~110 ms; nos átrios sobe e
cai em 90 ms. A ativação é disparada pelos eventos elétricos da seção 1 (atraso eletromecânico de 15 ms nos
ventrículos e 40 ms nos átrios), de modo que **bloqueios, FA e TV afetam a mecânica de forma emergente** — por
exemplo, a FA elimina o "chute atrial" e a TV, com contração dissincrônica (eficiência de 62 %), derruba o débito.

**Vasos:** compartimentos lineares `P = (V − Vu)/C` para a circulação arterial sistêmica, venosa sistêmica, artéria
pulmonar e veias pulmonares, com resistências `Rsys`, `Rsv`, `Rpul` e `Rpv`.

**Valvas:** as valvas atrioventriculares são diodos resistivos. As semilunares têm **inertância**
(`L·dQ/dt = ΔP − (R + Zc)·Q − K·Q²`), o que produz a incisura dicrótica; `Zc` é a impedância característica da raiz
da aorta. Doenças valvares:

* **estenose**: aumenta `R` (mitral, tricúspide) ou o coeficiente quadrático `K` (aórtica, pulmonar), gerando
  gradientes de pressão realistas (estenose aórtica grave: gradiente de ~50 mmHg);
* **insuficiência**: adiciona um caminho regurgitante com condutância proporcional à gravidade.

**Controles do usuário:** contratilidade (multiplica `Ees` dos ventrículos), volemia/pré-carga (desloca o volume não
estressado venoso) e pós-carga (multiplica `Rsys`). O volume total de sangue é conservado (teste automatizado).

### Calibração e valores de referência

Os parâmetros (`HemoParams`) foram ajustados por busca local contra valores de adulto saudável em repouso
(PA 120/80, DC ≈ 5 L/min, FE ≈ 60 %, VDF ≈ 120 mL, PVC ≈ 4, PAP média ≈ 15, PAE média ≈ 8 mmHg). Saída atual do
modelo (`model_cli --seconds 10`, valores após estabilização):

| Cenário | FC | PA (PAM) | DC (L/min) | VS (mL) | FE | VDF (mL) | PVC | PAP média | PAE média |
|---|---|---|---|---|---|---|---|---|---|
| Ritmo sinusal normal (75 bpm) | 75 | 121/79 (92) | 5,09 | 68 | 58% | 118 | 4,3 | 15,2 | 7,6 |
| Taquicardia sinusal (130 bpm) | 130 | 137/102 (112) | 6,32 | 49 | 43% | 113 | 2,8 | 15,4 | 6,6 |
| Bradicardia sinusal (45 bpm) | 45 | 99/55 (69) | 3,63 | 80 | 67% | 120 | 6,2 | 14,7 | 8,9 |
| Fibrilação atrial (110 bpm) | 105 | 126/81 (98) | 5,97 | 57 | 51% | 110 | 3,7 | 15,6 | 7,5 |
| Taquicardia ventricular (180 bpm) | 180 | 101/78 (84) | 4,63 | 26 | 22% | 114 | 4,2 | 15,5 | 8,8 |
| Fibrilação ventricular | – | 12/12 (12) | 0 | – | – | – | 11,4 | 11,5 | 11,5 |
| BAV de 3º grau | 38 | 72/40 (51) | 2,49 | 65 | 55% | 119 | 7,8 | 12,2 | 8,4 |
| Estenose aórtica (0,8) | 75 | 95/67 (78) | 4,30 | 57 | 46% | 125 | 3,9 | 17,8 | 11,4 |
| Insuficiência aórtica (0,8) | 75 | 118/52 (73) | 3,82 | 51 | 74% | 161 | 3,6 | 19,3 | 13,5 |
| Estenose mitral (0,8) | 75 | 97/63 (73) | 4,02 | 54 | 56% | 91 | 4,2 | 20,5 | 14,6 |
| Insuficiência mitral (0,8) | 75 | 105/68 (79) | 4,35 | 58 | 72% | 125 | 4,0 | 17,9 | 11,5 |
| Insuficiência tricúspide (0,9) | 75 | 118/77 (90) | 4,90 | 65 | 57% | 114 | 5,4 | 13,7 | 6,4 |
| Estenose pulmonar (0,8) | 75 | 105/70 (80) | 4,22 | 56 | 56% | 100 | 7,8 | 9,7 | 3,5 |

Tendências verificadas pelos testes (`tests/model_test.cpp`): Frank-Starling, efeito do inotropismo, gradiente
VE-aorta na estenose aórtica, onda *v* e FE alta na insuficiência mitral, pressão de pulso ampla na insuficiência
aórtica, AE e pressão pulmonar elevados na estenose mitral, equalização de pressões na FV, padrões de condução dos BAV.

## 4. Geometria procedural (`geometry/`)

O coração não usa malha externa: é gerado por **campos de distância assinada (SDF)**.

* **Câmaras:** elipsoides orientados (VE com parede espessa; VD fino em forma de crescente; átrios finos).
* **Vasos:** tubos de raio variável ao longo de polilinhas (aorta e arco com três ramos, tronco pulmonar e ramos,
  veias cavas, quatro veias pulmonares).
* **Tecido** = `max(externo, −cavidade)`, com união suave nas junções. O septo e as separações entre câmaras
  vêm de subtrações entre as paredes; os lúmens dos vasos se abrem nas câmaras.
* **Malha:** *surface nets* em blocos paralelos (descarta regiões distantes da superfície) com refinamento de
  Newton; uma única malha fechada com epicárdio e endocárdio (~430 mil triângulos na resolução padrão).
* **Atributos por vértice:** pesos de proximidade a 9 estruturas, ordem de ativação atrial (nó sinusal → AD →
  feixe de Bachmann → AE) e ventricular (fontes de Purkinje → epicárdio) e marcador interno/externo.
* **Valvas:** os anéis são detectados automaticamente como o "gargalo" mínimo da cavidade entre as câmaras.

## 5. Visualização (`render/`)

* **Contração:** cada vértice é deslocado radialmente em torno do centro das câmaras próximas pela razão
  `(V/Vref)^(1/3)` — a cavidade usa o volume da câmara; a parede externa usa cavidade + volume de parede
  (o miocárdio é incompressível, então o epicárdio varia menos que o endocárdio).
* **Mapa de ativação:** o shader calcula o potencial de ação de cada ponto a partir do tempo desde o último evento
  elétrico e da ordem de ativação do vértice; FA e FV usam um padrão caótico de ondas.
* **Corte transversal:** plano de clipping com **tampa por *stencil*** (paridade de superfícies), que mostra a
  secção da parede do miocárdio.
* **Partículas de sangue:** o circuito é um grafo de segmentos; em cada um a velocidade interpola entre o fluxo de
  entrada e o de saída do modelo hemodinâmico, então o **refluxo valvar aparece nas partículas**. Vermelho =
  oxigenado, azul = desoxigenado (a troca ocorre nos trechos invisíveis dos pulmões e do corpo).
* **Folhetos valvares:** abrem e fecham conforme o fluxo de cada valva; as valvas acompanham o movimento das câmaras.
* **Seleção:** *sphere tracing* do SDF + interseção com os discos valvares.

## 6. Limitações

* Modelo de parâmetros concentrados (0D): não há propagação de ondas de pressão nem geometria real das valvas.
* Sem reflexos (barorreflexo, Bainbridge): na TV e na FV a pressão não é compensada.
* Sem infarto, isquemia, dissincronia de ramo (BRE/BRD) ou marca-passo artificial.
* A anatomia é estilizada (não é derivada de imagens de pacientes) e o mapa de ativação é qualitativo.
