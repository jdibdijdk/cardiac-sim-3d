#include "render/flow_particles.hpp"

#include <algorithm>
#include <cmath>

namespace cardiac {

using glm::vec3;

namespace {
vec3 lerp3(const vec3& a, const vec3& b, float t) {
  return a + (b - a) * t;
}
}  // namespace

int FlowParticles::addSegment(std::vector<vec3> pts, float volume, float radius, Flow in, Flow out, float oxyIn,
                              float oxyOut, bool visible, int chamber) {
  Segment s;
  s.pts = std::move(pts);
  s.cum.assign(s.pts.size(), 0.0f);
  for (std::size_t i = 1; i < s.pts.size(); ++i) s.cum[i] = s.cum[i - 1] + glm::length(s.pts[i] - s.pts[i - 1]);
  s.length = std::max(s.cum.back(), 0.5f);
  s.volume = volume;
  s.radius = radius;
  s.flowIn = in;
  s.flowOut = out;
  s.oxyIn = oxyIn;
  s.oxyOut = oxyOut;
  s.visible = visible;
  s.chamber = chamber;
  segments_.push_back(std::move(s));
  return static_cast<int>(segments_.size()) - 1;
}

void FlowParticles::link(int a, int b) {
  segments_[static_cast<std::size_t>(a)].next.push_back(b);
  segments_[static_cast<std::size_t>(b)].prev.push_back(a);
}

FlowParticles::FlowParticles(const Anatomy& anatomy, int count, std::uint64_t seed)
    : rng_(static_cast<std::uint32_t>(seed)) {
  const auto vp = anatomy.vesselPaths();
  const auto& valves = anatomy.valves();
  const vec3 mitral = valves[static_cast<std::size_t>(Valve::Mitral)].center;
  const vec3 aortic = valves[static_cast<std::size_t>(Valve::Aortic)].center;
  const vec3 tricuspid = valves[static_cast<std::size_t>(Valve::Tricuspid)].center;
  const vec3 pulmonary = valves[static_cast<std::size_t>(Valve::Pulmonary)].center;
  const vec3 lv = anatomy.chamberCenter(Structure::LeftVentricle),
             rv = anatomy.chamberCenter(Structure::RightVentricle);
  const vec3 la = anatomy.chamberCenter(Structure::LeftAtrium), ra = anatomy.chamberCenter(Structure::RightAtrium);
  chamberCenters_ = {lv, rv, la, ra};

  auto reversed = [](std::vector<vec3> v) {
    std::reverse(v.begin(), v.end());
    return v;
  };

  // Veias cavas -> AD (sangue desoxigenado, oxigenação 0)
  const int svc = addSegment(reversed(vp.svc), 40, 0.75f, Flow::Venous, Flow::Venous, 0, 0);
  const int ivc = addSegment(reversed(vp.ivc), 50, 0.85f, Flow::Venous, Flow::Venous, 0, 0);
  const int atriumR = addSegment({vp.svc.front() + vec3(0, 0.3f, 0), ra, tricuspid}, 48, 1.5f, Flow::Venous,
                                 Flow::Tricuspid, 0, 0, true, 3);
  const int ventR = addSegment({tricuspid, rv, pulmonary}, 127, 1.7f, Flow::Tricuspid, Flow::Pulmonic, 0, 0, true, 1);
  std::vector<vec3> trunk = vp.paTrunk;
  trunk.front() = pulmonary;
  const int paTrunk = addSegment(trunk, 35, 0.85f, Flow::Pulmonic, Flow::Pulmonic, 0, 0);
  const int paR = addSegment(vp.paRight, 40, 0.65f, Flow::Pulmonic, Flow::Pulmonary, 0, 0);
  const int paL = addSegment(vp.paLeft, 40, 0.65f, Flow::Pulmonic, Flow::Pulmonary, 0, 0);
  // Pulmões (invisível): a oxigenação sobe de 0 a 1
  const int lungR =
      addSegment({vp.paRight.back(), vp.paRight.back() + vec3(0.5f, -1.0f, -0.5f), vp.pulmonaryVeins[0].front()}, 60,
                 0.4f, Flow::Pulmonary, Flow::Pulmonary, 0, 1, false);
  const int lungL =
      addSegment({vp.paLeft.back(), vp.paLeft.back() + vec3(-0.5f, -1.0f, -0.5f), vp.pulmonaryVeins[2].front()}, 60,
                 0.4f, Flow::Pulmonary, Flow::Pulmonary, 0, 1, false);
  std::vector<int> pv;
  for (const auto& path : vp.pulmonaryVeins)
    pv.push_back(addSegment(path, 20, 0.4f, Flow::PulmonaryVeins, Flow::PulmonaryVeins, 1, 1));
  const int atriumL =
      addSegment({la + vec3(0, 0.2f, -0.6f), la, mitral}, 60, 1.6f, Flow::PulmonaryVeins, Flow::Mitral, 1, 1, true, 2);
  const int ventL = addSegment({mitral, lv, aortic}, 118, 1.9f, Flow::Mitral, Flow::Aortic, 1, 1, true, 0);
  std::vector<vec3> aorta = vp.aorta;
  aorta.front() = aortic;
  const int aortaSeg = addSegment(aorta, 120, 1.0f, Flow::Aortic, Flow::Systemic, 1, 1);
  const int bodyS = addSegment({vp.aorta.back(), vp.aorta.back() + vec3(0, -3, 3), vp.svc.back() + vec3(0, 1, 0)}, 55,
                               0.4f, Flow::Systemic, Flow::Systemic, 1, 0, false);
  const int bodyI = addSegment({vp.aorta.back(), vp.aorta.back() + vec3(0, -3, 3), vp.ivc.back() + vec3(0, -1, 0)}, 55,
                               0.4f, Flow::Systemic, Flow::Systemic, 1, 0, false);
  // Caminho invisível da aorta para as veias cavas passa por trás do coração.
  link(svc, atriumR);
  link(ivc, atriumR);
  link(atriumR, ventR);
  link(ventR, paTrunk);
  link(paTrunk, paR);
  link(paTrunk, paL);
  link(paR, lungR);
  link(paL, lungL);
  link(lungR, pv[0]);
  link(lungR, pv[1]);
  link(lungL, pv[2]);
  link(lungL, pv[3]);
  for (int v : pv) link(v, atriumL);
  link(atriumL, ventL);
  link(ventL, aortaSeg);
  link(aortaSeg, bodyS);
  link(aortaSeg, bodyI);
  link(bodyS, svc);
  link(bodyI, ivc);

  // Distribuição inicial proporcional ao volume nominal de cada segmento.
  float total = 0.0f;
  for (const auto& s : segments_) total += s.volume;
  std::uniform_real_distribution<float> uni(0.0f, 1.0f);
  for (std::size_t si = 0; si < segments_.size(); ++si) {
    const int n = std::max(2, static_cast<int>(std::round(static_cast<float>(count) * segments_[si].volume / total)));
    for (int i = 0; i < n; ++i) {
      Particle p;
      p.seg = static_cast<int>(si);
      p.s = uni(rng_) * segments_[si].length;
      const float r = std::sqrt(uni(rng_)), a = 6.2831853f * uni(rng_);
      p.lat = {r * std::cos(a), r * std::sin(a)};
      p.spin = (uni(rng_) - 0.5f) * 3.0f;
      p.shade = 0.8f + 0.4f * uni(rng_);
      particles_.push_back(p);
    }
  }
  vertices_.resize(particles_.size());
}

float FlowParticles::flowValue(Flow f, const HemoSnapshot& h) {
  switch (f) {
    case Flow::Venous:
      return static_cast<float>(h.Qvr);
    case Flow::Tricuspid:
      return static_cast<float>(h.Qtv);
    case Flow::Pulmonic:
      return static_cast<float>(h.Qpv);
    case Flow::Pulmonary:
      return static_cast<float>(h.Qpul);
    case Flow::PulmonaryVeins:
      return static_cast<float>(h.Qpvr);
    case Flow::Mitral:
      return static_cast<float>(h.Qmv);
    case Flow::Aortic:
      return static_cast<float>(h.Qav);
    case Flow::Systemic:
      return static_cast<float>(h.Qsys);
  }
  return 0.0f;
}

int FlowParticles::chooseNext(const Segment& s) {
  if (s.next.empty()) return -1;
  std::uniform_int_distribution<std::size_t> d(0, s.next.size() - 1);
  return s.next[d(rng_)];
}

int FlowParticles::choosePrev(const Segment& s) {
  if (s.prev.empty()) return -1;
  std::uniform_int_distribution<std::size_t> d(0, s.prev.size() - 1);
  return s.prev[d(rng_)];
}

void FlowParticles::update(double dtD, const HemoSnapshot& hemo, const SceneState& scene) {
  const auto dt = static_cast<float>(dtD);
  if (dt <= 0.0f) {
    for (std::size_t i = 0; i < particles_.size(); ++i) place(particles_[i], scene, vertices_[i]);
    return;
  }
  for (auto& p : particles_) {
    const Segment* seg = &segments_[static_cast<std::size_t>(p.seg)];
    const float f = std::clamp(p.s / seg->length, 0.0f, 1.0f);
    const float qin = flowValue(seg->flowIn, hemo), qout = flowValue(seg->flowOut, hemo);
    float q = qin * (1.0f - f) + qout * f;
    if (std::abs(q) < 3.0f) q = 0.0f;  // zona morta: fluxos desprezíveis (parada circulatória)
    // velocidade (cm/s) = fluxo (mL/s) * comprimento / volume nominal; leve perfil parabólico
    const float profile = 1.15f - 0.55f * glm::dot(p.lat, p.lat);
    p.s += q * dt * seg->length / seg->volume * profile;
    // rotação lateral lenta nas câmaras
    if (seg->chamber >= 0) {
      const float swirl = std::clamp(std::abs(q) / 150.0f, 0.0f, 1.0f);  // sem fluxo, sem redemoinho
      const float a = p.spin * dt * swirl, c = std::cos(a), s2 = std::sin(a);
      p.lat = {p.lat.x * c - p.lat.y * s2, p.lat.x * s2 + p.lat.y * c};
    }
    // transições entre segmentos
    for (int guard = 0; guard < 3; ++guard) {
      seg = &segments_[static_cast<std::size_t>(p.seg)];
      if (p.s > seg->length) {
        const int n = chooseNext(*seg);
        if (n < 0) {
          p.s = seg->length;
          break;
        }
        const float over = (p.s - seg->length) / seg->length;
        p.seg = n;
        p.s = over * segments_[static_cast<std::size_t>(n)].length;
      } else if (p.s < 0.0f) {
        const int pr = choosePrev(*seg);
        if (pr < 0) {
          p.s = 0.0f;
          break;
        }
        const float under = p.s / seg->length;  // negativo
        p.seg = pr;
        p.s = segments_[static_cast<std::size_t>(pr)].length * (1.0f + under);
      } else {
        break;
      }
    }
  }
  for (std::size_t i = 0; i < particles_.size(); ++i) place(particles_[i], scene, vertices_[i]);
}

void FlowParticles::place(const Particle& p, const SceneState& scene, ParticleVertex& out) const {
  const Segment& seg = segments_[static_cast<std::size_t>(p.seg)];
  // posição e tangente ao longo da polilinha
  const float s = std::clamp(p.s, 0.0f, seg.length);
  std::size_t i = 1;
  while (i + 1 < seg.pts.size() && seg.cum[i] < s) ++i;
  const float segLen = std::max(seg.cum[i] - seg.cum[i - 1], 1e-4f);
  const float t = std::clamp((s - seg.cum[i - 1]) / segLen, 0.0f, 1.0f);
  const vec3 center = lerp3(seg.pts[i - 1], seg.pts[i], t);
  const vec3 tangent = glm::normalize(seg.pts[i] - seg.pts[i - 1] + vec3(1e-5f));
  const vec3 e1 = glm::normalize(glm::cross(tangent, std::abs(tangent.y) < 0.9f ? vec3(0, 1, 0) : vec3(1, 0, 0)));
  const vec3 e2 = glm::cross(tangent, e1);

  // O raio acompanha o afunilamento nas pontas (menor perto dos extremos de câmaras).
  float radius = seg.radius;
  if (seg.chamber >= 0) {
    const float f = s / seg.length;
    radius *= 0.55f + 0.45f * std::sin(3.14159f * std::clamp(f, 0.0f, 1.0f));
  }
  vec3 pos = center + (e1 * p.lat.x + e2 * p.lat.y) * (radius * 0.80f);
  if (seg.chamber >= 0) {
    // acompanha a variação de volume da câmara (mesma escala radial da malha)
    const vec3 c = chamberCenters_[static_cast<std::size_t>(seg.chamber)];
    pos = c + (pos - c) * scene.scaleInner[seg.chamber];
  }
  out.pos[0] = pos.x;
  out.pos[1] = pos.y;
  out.pos[2] = pos.z;

  const float oxy = seg.oxyIn + (seg.oxyOut - seg.oxyIn) * (s / seg.length);
  const vec3 blue(0.22f, 0.45f, 1.0f), red(1.0f, 0.18f, 0.12f);
  const vec3 col = lerp3(blue, red, oxy) * p.shade;
  out.color[0] = col.x;
  out.color[1] = col.y;
  out.color[2] = col.z;
  // partículas de segmentos invisíveis (pulmões/corpo) ficam com tamanho zero
  out.size = seg.visible ? 1.15f : 0.0f;
}

}  // namespace cardiac
