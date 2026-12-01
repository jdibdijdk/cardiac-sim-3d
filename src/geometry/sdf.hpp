// Primitivas de campos de distância assinada (SDF) usadas para modelar o coração.
// Unidades: centímetros. Valores negativos estão dentro do sólido.
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include <glm/glm.hpp>

namespace cardiac::sdf {

using glm::mat3;
using glm::vec3;

// União suave (polinomial) de dois campos.
inline float smoothMin(float a, float b, float k) {
  const float h = std::max(k - std::abs(a - b), 0.0f) / k;
  return std::min(a, b) - h * h * k * 0.25f;
}

// Monta uma base ortonormal cuja coluna Y aponta para `axisY` (x e z escolhidos de forma estável).
inline mat3 basisFromAxisY(vec3 axisY, vec3 hint = vec3(0, 0, 1)) {
  const vec3 y = glm::normalize(axisY);
  vec3 x = glm::cross(y, hint);
  if (glm::length(x) < 1e-3f) x = glm::cross(y, vec3(1, 0, 0));
  x = glm::normalize(x);
  const vec3 z = glm::cross(x, y);
  return mat3(x, y, z);
}

// Elipsoide orientado. `r` são os semieixos no referencial local.
struct Ellipsoid {
  vec3 center{0};
  mat3 rot{1.0f};
  vec3 radii{1.0f};

  float dist(const vec3& p) const {
    const vec3 q = glm::transpose(rot) * (p - center);
    const vec3 a = q / radii;
    const vec3 b = q / (radii * radii);
    const float k0 = glm::length(a);
    const float k1 = glm::length(b);
    if (k1 < 1e-6f) return -std::min({radii.x, radii.y, radii.z});
    return k0 * (k0 - 1.0f) / k1;
  }
  Ellipsoid grown(float t) const { return Ellipsoid{center, rot, radii + vec3(t)}; }
  Ellipsoid scaled(const vec3& t) const { return Ellipsoid{center, rot, radii + t}; }
};

// Tubo com raio variável ao longo de uma polilinha (extremidades arredondadas).
struct Tube {
  std::vector<vec3> pts;
  std::vector<float> radius;

  float dist(const vec3& p) const {
    float best = 1e9f;
    for (std::size_t i = 0; i + 1 < pts.size(); ++i) {
      const vec3 a = pts[i];
      const vec3 ab = pts[i + 1] - a;
      const float t = std::clamp(glm::dot(p - a, ab) / std::max(glm::dot(ab, ab), 1e-8f), 0.0f, 1.0f);
      const float r = radius[i] + (radius[i + 1] - radius[i]) * t;
      best = std::min(best, glm::length(p - (a + ab * t)) - r);
    }
    return best;
  }
  // Mesma polilinha com os raios reduzidos (parede) e prolongada além das pontas (lúmen aberto).
  Tube lumen(float wall, float extendStart, float extendEnd) const {
    Tube t = *this;
    for (float& r : t.radius) r = std::max(r - wall, 0.05f);
    if (extendEnd > 0 && pts.size() >= 2) {
      const vec3 d = glm::normalize(pts.back() - pts[pts.size() - 2]);
      t.pts.push_back(pts.back() + d * extendEnd);
      t.radius.push_back(t.radius.back());
    }
    if (extendStart > 0 && pts.size() >= 2) {
      const vec3 d = glm::normalize(pts[0] - pts[1]);
      t.pts.insert(t.pts.begin(), pts[0] + d * extendStart);
      t.radius.insert(t.radius.begin(), t.radius.front());
    }
    return t;
  }
};

}  // namespace cardiac::sdf
