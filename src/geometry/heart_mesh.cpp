#include "geometry/heart_mesh.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "geometry/surface_nets.hpp"

namespace cardiac {

using glm::vec3;

namespace {

float smoothstep(float a, float b, float x) {
  const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

// Projeta p sobre a superfície epicárdica e afasta `offset` ao longo da normal.
vec3 projectToEpicardium(const Anatomy& a, vec3 p, float offset) {
  for (int i = 0; i < 40; ++i) {
    const float e = 0.05f;
    const vec3 g(a.outer({p.x + e, p.y, p.z}) - a.outer({p.x - e, p.y, p.z}),
                 a.outer({p.x, p.y + e, p.z}) - a.outer({p.x, p.y - e, p.z}),
                 a.outer({p.x, p.y, p.z + e}) - a.outer({p.x, p.y, p.z - e}));
    const float gl = glm::length(g) / (2.0f * e);
    if (gl < 1e-5f) break;
    const vec3 n = g / (2.0f * e) / gl;
    const float d = a.outer(p);
    p -= n * std::clamp(d * 0.8f, -1.0f, 1.0f);
    if (std::abs(d) < 1e-3f) break;
  }
  const float e = 0.05f;
  const vec3 g(a.outer({p.x + e, p.y, p.z}) - a.outer({p.x - e, p.y, p.z}),
               a.outer({p.x, p.y + e, p.z}) - a.outer({p.x, p.y - e, p.z}),
               a.outer({p.x, p.y, p.z + e}) - a.outer({p.x, p.y, p.z - e}));
  const float gl = glm::length(g);
  return gl > 1e-6f ? p + g / gl * offset : p;
}

// Catmull-Rom para curvas suaves pelos pontos de controle.
vec3 catmullRom(const vec3& p0, const vec3& p1, const vec3& p2, const vec3& p3, float t) {
  const float t2 = t * t, t3 = t2 * t;
  return 0.5f * ((2.0f * p1) + (-p0 + p2) * t + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 +
                 (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
}

void buildCoronaries(const Anatomy& anatomy, HeartMesh& mesh) {
  constexpr int kSides = 8;
  constexpr float kRadius = 0.11f;
  for (const auto& guide : anatomy.coronaryPaths()) {
    std::vector<vec3> ctrl;
    for (const auto& g : guide) ctrl.push_back(projectToEpicardium(anatomy, g, 0.0f));
    std::vector<vec3> path;
    for (std::size_t i = 0; i + 1 < ctrl.size(); ++i) {
      const vec3 p0 = ctrl[i == 0 ? 0 : i - 1];
      const vec3 p3 = ctrl[std::min(i + 2, ctrl.size() - 1)];
      for (int s = 0; s < 14; ++s) {
        const vec3 q = catmullRom(p0, ctrl[i], ctrl[i + 1], p3, static_cast<float>(s) / 14.0f);
        path.push_back(projectToEpicardium(anatomy, q, kRadius * 0.55f));
      }
    }
    path.push_back(projectToEpicardium(anatomy, ctrl.back(), kRadius * 0.55f));

    const auto base = static_cast<std::uint32_t>(mesh.coronaryVertices.size());
    for (std::size_t i = 0; i < path.size(); ++i) {
      const vec3 t = glm::normalize(path[std::min(i + 1, path.size() - 1)] - path[i == 0 ? 0 : i - 1]);
      vec3 up = std::abs(t.y) < 0.9f ? vec3(0, 1, 0) : vec3(1, 0, 0);
      const vec3 u = glm::normalize(glm::cross(t, up));
      const vec3 v = glm::cross(t, u);
      const float taper = 1.0f - 0.55f * static_cast<float>(i) / static_cast<float>(path.size());
      for (int s = 0; s < kSides; ++s) {
        const float ang = 2.0f * std::numbers::pi_v<float> * static_cast<float>(s) / kSides;
        const vec3 n = std::cos(ang) * u + std::sin(ang) * v;
        const vec3 p = path[i] + n * (kRadius * taper);
        const auto d = anatomy.structureDistances(p);
        const float dmin = *std::min_element(d.begin(), d.end());
        float w[4], sum = 0.0f;
        for (int k = 0; k < kStructureCount; ++k) {
          const float e = std::exp(-(d[static_cast<std::size_t>(k)] - dmin) / 0.30f);
          if (k < 4) w[k] = e;
          sum += e;
        }
        mesh.coronaryVertices.push_back(
            {{p.x, p.y, p.z}, {n.x, n.y, n.z}, {w[0] / sum, w[1] / sum, w[2] / sum, w[3] / sum}});
      }
    }
    for (std::size_t i = 0; i + 1 < path.size(); ++i) {
      for (int s = 0; s < kSides; ++s) {
        const auto a = base + static_cast<std::uint32_t>(i * kSides + static_cast<std::size_t>(s));
        const auto b = base + static_cast<std::uint32_t>(i * kSides + static_cast<std::size_t>((s + 1) % kSides));
        const std::uint32_t c = a + kSides, d = b + kSides;
        mesh.coronaryIndices.insert(mesh.coronaryIndices.end(), {a, b, d, a, d, c});
      }
    }
  }
}

}  // namespace

HeartMesh buildHeartMesh(const Anatomy& anatomy, const HeartMeshOptions& options) {
  SurfaceNetsOptions sn;
  sn.cell = options.cell;
  sn.threads = options.threads;
  sn.refineIterations = 2;
  const RawMesh raw = extractSurfaceNets([&](const vec3& p) { return anatomy.tissue(p); }, anatomy.boundsMin(),
                                         anatomy.boundsMax(), sn);

  HeartMesh mesh;
  mesh.indices = raw.indices;
  mesh.vertices.resize(raw.positions.size());

  const auto& lm = anatomy.conduction();
  std::vector<float> atrialRaw(raw.positions.size()), ventRaw(raw.positions.size());
  float atrialMax = 1e-3f;
  std::vector<float> ventValues;

  for (std::size_t i = 0; i < raw.positions.size(); ++i) {
    const vec3 p = raw.positions[i];
    HeartVertex& v = mesh.vertices[i];
    const vec3 n = anatomy.tissueNormal(p);
    v.pos[0] = p.x;
    v.pos[1] = p.y;
    v.pos[2] = p.z;
    v.normal[0] = n.x;
    v.normal[1] = n.y;
    v.normal[2] = n.z;

    // Pesos suaves por proximidade às estruturas.
    const auto d = anatomy.structureDistances(p);
    const float dmin = *std::min_element(d.begin(), d.end());
    float w[kStructureCount];
    float sum = 0.0f;
    for (int s = 0; s < kStructureCount; ++s) {
      w[s] = std::exp(-(d[static_cast<std::size_t>(s)] - dmin) / 0.30f);
      sum += w[s];
    }
    for (float& x : w) x /= sum;
    for (int s = 0; s < 4; ++s) {
      v.w0[s] = w[s];
      v.w1[s] = w[4 + s];
    }
    v.w2 = w[8];

    const float o = anatomy.outer(p), c = anatomy.cavity(p);
    v.inner = smoothstep(-0.12f, 0.12f, std::abs(o) - std::abs(c));

    // Ativação atrial: nó sinoatrial -> AD; feixe de Bachmann -> AE.
    const float dRa = glm::length(p - lm.sinoatrialNode);
    const float dLa = glm::length(lm.bachmannBundle - lm.sinoatrialNode) * 1.15f + glm::length(p - lm.bachmannBundle);
    const float wLa = v.w0[2];
    atrialRaw[i] = (1.0f - wLa) * dRa + wLa * dLa;
    if (v.w0[2] + v.w0[3] > 0.5f) atrialMax = std::max(atrialMax, atrialRaw[i]);

    // Ativação ventricular: fontes de Purkinje (endocárdio) -> epicárdio (atraso transmural).
    float dv = 1e9f;
    for (const auto& s : lm.purkinjeSources) dv = std::min(dv, glm::length(p - s));
    ventRaw[i] = dv;
    if (v.w0[0] + v.w0[1] > 0.5f) ventValues.push_back(ventRaw[i]);
  }
  // A ordem de ativação ventricular é normalizada separadamente para o epicárdio e o endocárdio: em cada
  // superfície a onda começa no ponto mais precoce (rompimento epicárdico) e termina na região mais tardia.
  float lo[2] = {1e9f, 1e9f}, hi[2] = {0.0f, 0.0f};
  std::vector<float> perSurface[2];
  for (std::size_t i = 0; i < mesh.vertices.size(); ++i) {
    const HeartVertex& v = mesh.vertices[i];
    if (v.w0[0] + v.w0[1] <= 0.5f) continue;
    const int k = v.inner > 0.5f ? 1 : 0;
    lo[k] = std::min(lo[k], ventRaw[i]);
    perSurface[k].push_back(ventRaw[i]);
  }
  for (int k = 0; k < 2; ++k) {
    std::sort(perSurface[k].begin(), perSurface[k].end());
    hi[k] = perSurface[k].empty()
                ? 1.0f
                : perSurface[k][static_cast<std::size_t>(0.98 * static_cast<double>(perSurface[k].size() - 1))];
  }
  (void)ventValues;
  for (std::size_t i = 0; i < mesh.vertices.size(); ++i) {
    const int k = mesh.vertices[i].inner > 0.5f ? 1 : 0;
    mesh.vertices[i].act[0] = std::clamp(atrialRaw[i] / atrialMax, 0.0f, 1.0f);
    mesh.vertices[i].act[1] = std::clamp((ventRaw[i] - lo[k]) / std::max(hi[k] - lo[k], 1e-3f), 0.0f, 1.0f);
  }

  buildCoronaries(anatomy, mesh);
  return mesh;
}

double meshVolume(const HeartMesh& mesh) {
  double vol = 0.0;
  for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
    const auto& a = mesh.vertices[mesh.indices[i]].pos;
    const auto& b = mesh.vertices[mesh.indices[i + 1]].pos;
    const auto& c = mesh.vertices[mesh.indices[i + 2]].pos;
    const double cx = static_cast<double>(b[1]) * c[2] - static_cast<double>(b[2]) * c[1];
    const double cy = static_cast<double>(b[2]) * c[0] - static_cast<double>(b[0]) * c[2];
    const double cz = static_cast<double>(b[0]) * c[1] - static_cast<double>(b[1]) * c[0];
    vol += (a[0] * cx + a[1] * cy + a[2] * cz) / 6.0;
  }
  return vol;
}

}  // namespace cardiac
