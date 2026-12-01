#include "geometry/anatomy.hpp"

#include <algorithm>
#include <cmath>

namespace cardiac {

using glm::vec3;
using sdf::Ellipsoid;
using sdf::Tube;

namespace {

Tube makeTube(std::initializer_list<vec3> pts, std::initializer_list<float> radii) {
  Tube t;
  t.pts.assign(pts.begin(), pts.end());
  t.radius.assign(radii.begin(), radii.end());
  return t;
}

float minTubes(const std::vector<Tube>& tubes, const vec3& p) {
  float d = 1e9f;
  for (const auto& t : tubes) d = std::min(d, t.dist(p));
  return d;
}

constexpr float kBlend = 0.55f;  // suavização (cm) na união das estruturas externas

}  // namespace

const char* structureName(Structure s) {
  static constexpr const char* kNames[] = {
      "Ventrículo esquerdo", "Ventrículo direito", "Átrio esquerdo",     "Átrio direito",   "Aorta",
      "Tronco pulmonar",     "Veia cava superior", "Veia cava inferior", "Veias pulmonares"};
  return kNames[static_cast<int>(s)];
}

const char* structureDescription(Structure s) {
  static constexpr const char* kText[] = {
      "Câmara de maior espessura: bombeia sangue oxigenado para a aorta e para o corpo contra a pressão arterial "
      "sistêmica (~120 mmHg).",
      "Câmara de parede mais fina em forma de crescente: ejeta sangue desoxigenado para o tronco pulmonar contra "
      "pressões baixas (~25 mmHg).",
      "Recebe o sangue oxigenado das veias pulmonares e o conduz ao ventrículo esquerdo pela valva mitral (contração "
      "atrial = 'chute atrial').",
      "Recebe o sangue venoso das veias cavas; abriga o nó sinoatrial, marca-passo natural do coração, e envia o "
      "sangue ao VD pela valva tricúspide.",
      "Maior artéria do corpo: distribui o sangue oxigenado ejetado pelo ventrículo esquerdo. Sua complacência "
      "amortece a pulsatilidade.",
      "Conduz o sangue desoxigenado do ventrículo direito aos pulmões, onde ocorre a troca gasosa.",
      "Traz o sangue desoxigenado da cabeça, pescoço e membros superiores para o átrio direito.",
      "Traz o sangue desoxigenado do abdome e dos membros inferiores para o átrio direito.",
      "Quatro veias que levam o sangue oxigenado dos pulmões ao átrio esquerdo (únicas veias que transportam sangue "
      "arterial)."};
  return kText[static_cast<int>(s)];
}

Anatomy::Anatomy() {
  auto ellipsoid = [](vec3 c, vec3 axisY, vec3 r, vec3 hint = vec3(0, 0, 1)) {
    Ellipsoid e;
    e.center = c;
    e.rot = sdf::basisFromAxisY(axisY, hint);
    e.radii = r;
    return e;
  };

  // --- Ventrículo esquerdo (eixo maior aponta do ápice para a base) -----------
  const vec3 lvAxis = glm::normalize(vec3(-0.55f, 0.78f, -0.30f));
  lvCav_ = ellipsoid({1.9f, -1.2f, -0.5f}, lvAxis, {2.45f, 4.35f, 2.45f});
  lvOuter_ = lvCav_.scaled({0.95f, 0.95f, 0.95f});
  lvOuter_.radii = {3.40f, 5.15f, 3.40f};

  // --- Ventrículo direito (parede fina, cresce em volta do septo) ------------
  const vec3 rvAxis = glm::normalize(vec3(-0.30f, 0.90f, -0.15f));
  rvCav_ = ellipsoid({-1.55f, -0.7f, 1.9f}, rvAxis, {2.55f, 4.55f, 2.45f});
  rvOuter_ = rvCav_.grown(0.40f);

  // --- Átrios ---------------------------------------------------------------
  laCav_ = ellipsoid({0.7f, 3.1f, -3.2f}, vec3(0.2f, 0.1f, 0.0f), {2.4f, 2.2f, 2.5f});
  laCav_.rot = sdf::basisFromAxisY(vec3(1.0f, 0.15f, 0.0f), vec3(0, 1, 0));  // maior eixo transversal
  laCav_.radii = {2.3f, 2.2f, 2.3f};
  laOuter_ = laCav_.grown(0.38f);

  raCav_ = ellipsoid({-3.8f, 1.7f, -0.1f}, vec3(0.05f, 1.0f, 0.0f), {2.05f, 2.9f, 2.15f});
  raOuter_ = raCav_.grown(0.32f);

  // --- Grandes vasos ---------------------------------------------------------
  const float wall = 0.30f;
  aortaOuter_.push_back(
      makeTube({vec3(0.2f, 1.6f, -0.3f), vec3(-0.2f, 3.3f, -0.2f), vec3(-0.5f, 5.5f, -0.5f), vec3(0.2f, 7.0f, -1.3f),
                vec3(2.2f, 7.6f, -2.3f), vec3(4.0f, 6.5f, -3.1f), vec3(4.5f, 4.2f, -3.7f), vec3(4.6f, 1.2f, -4.2f)},
               {1.50f, 1.40f, 1.30f, 1.25f, 1.20f, 1.15f, 1.10f, 1.10f}));
  // ramos do arco aórtico (tronco braquiocefálico, carótida comum e subclávia esquerdas)
  aortaOuter_.push_back(
      makeTube({vec3(0.0f, 6.9f, -1.1f), vec3(-0.6f, 8.6f, -1.2f), vec3(-0.9f, 10.0f, -1.2f)}, {0.60f, 0.52f, 0.50f}));
  aortaOuter_.push_back(
      makeTube({vec3(1.0f, 7.3f, -1.8f), vec3(1.3f, 8.9f, -1.9f), vec3(1.4f, 10.2f, -1.9f)}, {0.45f, 0.42f, 0.40f}));
  aortaOuter_.push_back(
      makeTube({vec3(2.4f, 7.5f, -2.4f), vec3(3.6f, 8.7f, -2.7f), vec3(4.6f, 9.4f, -2.9f)}, {0.52f, 0.48f, 0.46f}));

  paOuter_.push_back(
      makeTube({vec3(0.7f, 1.7f, 2.3f), vec3(1.0f, 3.5f, 2.35f), vec3(1.2f, 5.3f, 1.5f), vec3(1.2f, 6.0f, 0.4f)},
               {1.30f, 1.20f, 1.15f, 1.10f}));
  paOuter_.push_back(
      makeTube({vec3(1.2f, 6.0f, 0.4f), vec3(-1.5f, 6.4f, -0.3f), vec3(-4.0f, 6.3f, -1.1f), vec3(-6.2f, 6.0f, -1.8f)},
               {0.95f, 0.90f, 0.85f, 0.80f}));
  paOuter_.push_back(
      makeTube({vec3(1.2f, 6.0f, 0.4f), vec3(3.4f, 6.2f, -0.5f), vec3(5.4f, 5.6f, -1.8f), vec3(6.8f, 5.0f, -2.6f)},
               {0.95f, 0.90f, 0.85f, 0.80f}));

  svcOuter_.push_back(
      makeTube({vec3(-3.6f, 2.6f, -0.3f), vec3(-3.6f, 5.2f, -0.5f), vec3(-3.6f, 8.2f, -0.8f)}, {1.15f, 1.0f, 0.95f}));
  ivcOuter_.push_back(makeTube({vec3(-3.3f, 0.2f, -0.7f), vec3(-3.3f, -2.0f, -1.0f), vec3(-3.3f, -4.2f, -1.2f)},
                               {1.20f, 1.10f, 1.05f}));

  pvOuter_.push_back(
      makeTube({vec3(-0.9f, 3.6f, -3.3f), vec3(-3.5f, 4.3f, -3.9f), vec3(-5.8f, 4.6f, -4.2f)}, {0.62f, 0.58f, 0.55f}));
  pvOuter_.push_back(
      makeTube({vec3(-1.0f, 2.4f, -3.5f), vec3(-3.5f, 2.5f, -4.2f), vec3(-5.8f, 2.7f, -4.6f)}, {0.62f, 0.58f, 0.55f}));
  pvOuter_.push_back(
      makeTube({vec3(2.4f, 3.7f, -3.4f), vec3(4.2f, 4.2f, -3.8f), vec3(6.0f, 4.6f, -4.1f)}, {0.62f, 0.58f, 0.55f}));
  pvOuter_.push_back(
      makeTube({vec3(2.4f, 2.5f, -3.6f), vec3(4.2f, 2.5f, -4.1f), vec3(6.0f, 2.6f, -4.5f)}, {0.62f, 0.58f, 0.55f}));

  auto lumens = [&](const std::vector<Tube>& src, std::vector<Tube>& dst) {
    for (const auto& t : src) dst.push_back(t.lumen(wall, 0.0f, 1.5f));
  };
  lumens(aortaOuter_, aortaLumen_);
  lumens(paOuter_, paLumen_);
  lumens(svcOuter_, svcLumen_);
  lumens(pvOuter_, pvLumen_);
  // A VCI e o tronco aórtico/pulmonar também precisam abrir-se na câmara de origem.
  for (const auto& t : ivcOuter_) ivcLumen_.push_back(t.lumen(wall, 0.0f, 1.5f));
  // No tronco pulmonar e na aorta (primeiro tubo), o lúmen começa dentro da câmara.
  // Ramos laterais do arco: prolonga a base para dentro da aorta.
  for (std::size_t i = 1; i < aortaOuter_.size(); ++i) aortaLumen_[i] = aortaOuter_[i].lumen(wall, 0.4f, 1.5f);
  for (std::size_t i = 1; i < paOuter_.size(); ++i) paLumen_[i] = paOuter_[i].lumen(wall, 0.2f, 1.5f);

  landmarks_.sinoatrialNode = {-3.9f, 3.1f, 0.5f};
  landmarks_.atrioventricularNode = {-1.4f, 1.2f, -0.9f};
  landmarks_.bachmannBundle = {-0.8f, 4.3f, -1.0f};
  landmarks_.purkinjeSources = {{0.9f, -1.3f, 0.2f}, {2.8f, -3.6f, 0.5f}, {-0.6f, -2.0f, 1.6f}, {0.4f, -4.2f, 1.6f}};

  buildValves();
  buildCoronaries();
}

float Anatomy::outer(const vec3& p) const {
  float d = lvOuter_.dist(p);
  d = sdf::smoothMin(d, rvOuter_.dist(p), kBlend);
  d = sdf::smoothMin(d, laOuter_.dist(p), kBlend);
  d = sdf::smoothMin(d, raOuter_.dist(p), kBlend);
  d = sdf::smoothMin(d, minTubes(aortaOuter_, p), kBlend);
  d = sdf::smoothMin(d, minTubes(paOuter_, p), kBlend);
  d = sdf::smoothMin(d, minTubes(svcOuter_, p), kBlend);
  d = sdf::smoothMin(d, minTubes(ivcOuter_, p), kBlend);
  d = sdf::smoothMin(d, minTubes(pvOuter_, p), kBlend);
  return d;
}

float Anatomy::cavity(const vec3& p) const {
  const float lvO = lvOuter_.dist(p);
  const float laO = laOuter_.dist(p);
  const float aoO = minTubes(aortaOuter_, p);
  const float paO = minTubes(paOuter_, p);

  float c = lvCav_.dist(p);
  // Ventrículo direito: exclui a parede do VE (septo), a aorta e o átrio esquerdo.
  c = std::min(c, std::max({rvCav_.dist(p), -lvO, -aoO, -laO}));
  // Átrio esquerdo: separado do átrio direito, da aorta e do tronco pulmonar.
  c = std::min(c, std::max({laCav_.dist(p), -raOuter_.dist(p), -aoO, -paO}));
  // Átrio direito: separado do esquerdo, do VE, da aorta e do tronco pulmonar.
  c = std::min(c, std::max({raCav_.dist(p), -laO, -lvO, -aoO, -paO}));
  // Lúmen dos vasos.
  c = std::min(c, std::max(minTubes(aortaLumen_, p), -paO));
  c = std::min(c, std::max(minTubes(paLumen_, p), -aoO));
  c = std::min(c, minTubes(svcLumen_, p));
  c = std::min(c, minTubes(ivcLumen_, p));
  c = std::min(c, minTubes(pvLumen_, p));
  return c;
}

float Anatomy::tissue(const vec3& p) const {
  const float o = outer(p);
  if (o > 0.0f) return o;
  return std::max(o, -cavity(p));
}

vec3 Anatomy::tissueNormal(const vec3& p, float e) const {
  const vec3 g(tissue({p.x + e, p.y, p.z}) - tissue({p.x - e, p.y, p.z}),
               tissue({p.x, p.y + e, p.z}) - tissue({p.x, p.y - e, p.z}),
               tissue({p.x, p.y, p.z + e}) - tissue({p.x, p.y, p.z - e}));
  const float n = glm::length(g);
  return n > 1e-8f ? g / n : vec3(0, 1, 0);
}

std::array<float, kStructureCount> Anatomy::structureDistances(const vec3& p) const {
  return {lvOuter_.dist(p),       rvOuter_.dist(p),         laOuter_.dist(p),
          raOuter_.dist(p),       minTubes(aortaOuter_, p), minTubes(paOuter_, p),
          minTubes(svcOuter_, p), minTubes(ivcOuter_, p),   minTubes(pvOuter_, p)};
}

std::array<float, kStructureCount> Anatomy::cavityDistances(const vec3& p) const {
  return {lvCav_.dist(p),         rvCav_.dist(p),           laCav_.dist(p),
          raCav_.dist(p),         minTubes(aortaLumen_, p), minTubes(paLumen_, p),
          minTubes(svcLumen_, p), minTubes(ivcLumen_, p),   minTubes(pvLumen_, p)};
}

Structure Anatomy::nearestStructure(const vec3& p) const {
  const auto d = structureDistances(p);
  return static_cast<Structure>(std::min_element(d.begin(), d.end()) - d.begin());
}

Structure Anatomy::nearestCavity(const vec3& p) const {
  const auto d = cavityDistances(p);
  return static_cast<Structure>(std::min_element(d.begin(), d.end()) - d.begin());
}

vec3 Anatomy::chamberCenter(Structure s) const {
  switch (s) {
    case Structure::LeftVentricle:
      return lvCav_.center;
    case Structure::RightVentricle:
      return rvCav_.center;
    case Structure::LeftAtrium:
      return laCav_.center;
    case Structure::RightAtrium:
      return raCav_.center;
    default:
      return center();
  }
}

// Procura o ponto de menor "raio interno" ao longo do segmento a-b: é o anel valvar.
vec3 Anatomy::findNeck(const vec3& a, const vec3& b, float& radius) const {
  constexpr int kSamples = 240;
  float best = 1e9f;
  vec3 bestPoint = 0.5f * (a + b);
  for (int i = 20; i <= kSamples - 20; ++i) {
    const vec3 p = a + (b - a) * (static_cast<float>(i) / kSamples);
    const float inside = -cavity(p);
    if (inside > 0.15f && inside < best) {
      best = inside;
      bestPoint = p;
    }
  }
  radius = best < 1e8f ? best : 0.9f;
  return bestPoint;
}

void Anatomy::buildValves() {
  auto make = [&](Valve v, const vec3& from, const vec3& to, int leaflets) {
    float r = 1.0f;
    ValveAnchor& a = valves_[static_cast<std::size_t>(v)];
    a.center = findNeck(from, to, r);
    a.normal = glm::normalize(to - from);
    a.radius = std::clamp(r * 0.98f, 0.6f, 1.7f);
    a.leaflets = leaflets;
  };
  make(Valve::Mitral, laCav_.center, lvCav_.center, 2);
  make(Valve::Aortic, lvCav_.center, aortaOuter_[0].pts[1], 3);
  make(Valve::Tricuspid, raCav_.center, rvCav_.center, 3);
  make(Valve::Pulmonary, rvCav_.center, paOuter_[0].pts[1], 3);
}

Anatomy::VesselPaths Anatomy::vesselPaths() const {
  VesselPaths v;
  v.aorta = aortaOuter_[0].pts;
  v.paTrunk = paOuter_[0].pts;
  v.paRight = paOuter_[1].pts;
  v.paLeft = paOuter_[2].pts;
  v.svc = svcOuter_[0].pts;
  v.ivc = ivcOuter_[0].pts;
  for (const auto& t : pvOuter_) {
    // As veias foram definidas do AE para o pulmão; inverte o sentido.
    std::vector<glm::vec3> pts(t.pts.rbegin(), t.pts.rend());
    v.pulmonaryVeins.push_back(std::move(pts));
  }
  return v;
}

void Anatomy::buildCoronaries() {
  // Pontos-guia aproximados; a malha projeta cada ponto sobre a superfície epicárdica.
  coronaryPaths_ = {
      // Descendente anterior (sulco interventricular anterior)
      {{0.9f, 3.0f, 1.6f},
       {1.1f, 1.8f, 3.4f},
       {1.8f, 0.0f, 3.9f},
       {2.8f, -2.0f, 3.2f},
       {3.7f, -3.8f, 2.2f},
       {4.3f, -5.0f, 1.2f}},
      // Circunflexa (sulco AV esquerdo)
      {{1.4f, 3.0f, 0.9f}, {3.2f, 2.5f, 0.6f}, {4.5f, 1.2f, -0.6f}, {4.8f, -0.4f, -2.1f}, {3.8f, -1.8f, -3.2f}},
      // Coronária direita (sulco AV direito)
      {{-0.9f, 3.2f, 1.4f},
       {-2.6f, 2.4f, 2.5f},
       {-4.4f, 0.6f, 1.9f},
       {-5.3f, -0.8f, 0.1f},
       {-4.7f, -2.2f, -1.6f},
       {-3.0f, -3.4f, -2.6f}},
  };
}

}  // namespace cardiac
