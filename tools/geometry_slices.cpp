// Ferramenta de depuração: gera cortes 2D (PNG) do campo de distância da anatomia procedural.
// Uso: geometry_slices <saida.png> <plano: z|y|x> <posição em cm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#include "geometry/anatomy.hpp"

using namespace cardiac;

int main(int argc, char** argv) {
  if (argc < 4) {
    std::fprintf(stderr, "Uso: %s saida.png z|y|x posicao\n", argv[0]);
    return 2;
  }
  const char* plane = argv[2];
  const float pos = static_cast<float>(std::atof(argv[3]));
  Anatomy a;
  const int W = 900, H = 800;
  const float scale = 60.0f;  // pixels por cm
  std::vector<unsigned char> img(static_cast<std::size_t>(W * H * 3), 255);
  static const unsigned char colors[kStructureCount][3] = {{200, 60, 60},   {70, 100, 200}, {230, 130, 130},
                                                           {110, 150, 230}, {220, 40, 40},  {40, 70, 220},
                                                           {90, 120, 210},  {90, 120, 210}, {235, 110, 110}};
  for (int py = 0; py < H; ++py) {
    for (int px = 0; px < W; ++px) {
      const float u = (static_cast<float>(px) - W * 0.5f) / scale;
      const float v = (H * 0.5f - static_cast<float>(py)) / scale;
      glm::vec3 p;
      if (!std::strcmp(plane, "z"))
        p = {u, v + 1.5f, pos};  // corte coronal: x horizontal, y vertical
      else if (!std::strcmp(plane, "y"))
        p = {u, pos, -v - 0.5f};  // corte axial: x horizontal, z vertical (anterior em cima)
      else
        p = {pos, v + 1.5f, -u - 0.5f};  // sagital
      unsigned char* o = &img[static_cast<std::size_t>((py * W + px) * 3)];
      const float t = a.tissue(p);
      if (t > 0.0f) {
        const float edge = std::min(1.0f, t / 3.0f);
        o[0] = o[1] = o[2] = static_cast<unsigned char>(255 - 20 * (1.0f - edge));
        continue;
      }
      const float c = a.cavity(p);
      if (c < 0.0f) {
        const auto s = static_cast<int>(a.nearestCavity(p));
        for (int k = 0; k < 3; ++k) o[k] = static_cast<unsigned char>(colors[s][k] * 0.45f + 140);
      } else {
        const auto s = static_cast<int>(a.nearestStructure(p));
        for (int k = 0; k < 3; ++k) o[k] = static_cast<unsigned char>(colors[s][k] * 0.55f);
      }
      if (std::abs(t) < 0.03f) o[0] = o[1] = o[2] = 0;
    }
  }
  // Marca os anéis valvares.
  for (int vi = 0; vi < kValveCount; ++vi) {
    const auto& va = a.valves()[static_cast<std::size_t>(vi)];
    glm::vec3 q = va.center;
    float u, v;
    if (!std::strcmp(plane, "z")) {
      if (std::abs(q.z - pos) > 1.2f) continue;
      u = q.x;
      v = q.y - 1.5f;
    } else if (!std::strcmp(plane, "y")) {
      if (std::abs(q.y - pos) > 1.2f) continue;
      u = q.x;
      v = -q.z - 0.5f;
    } else {
      if (std::abs(q.x - pos) > 1.2f) continue;
      u = -q.z - 0.5f;
      v = q.y - 1.5f;
    }
    const int cx = static_cast<int>(W * 0.5f + u * scale), cy = static_cast<int>(H * 0.5f - v * scale);
    for (int d = -6; d <= 6; ++d) {
      for (int w = -1; w <= 1; ++w) {
        const int xs[2] = {cx + d, cx + w}, ys[2] = {cy + w, cy + d};
        for (int k = 0; k < 2; ++k)
          if (xs[k] >= 0 && xs[k] < W && ys[k] >= 0 && ys[k] < H) {
            unsigned char* o = &img[static_cast<std::size_t>((ys[k] * W + xs[k]) * 3)];
            o[0] = 255;
            o[1] = 215;
            o[2] = 0;
          }
      }
    }
    std::printf("valva %d: centro (%.2f %.2f %.2f) raio %.2f\n", vi, static_cast<double>(va.center.x),
                static_cast<double>(va.center.y), static_cast<double>(va.center.z), static_cast<double>(va.radius));
  }
  stbi_write_png(argv[1], W, H, 3, img.data(), W * 3);
  return 0;
}
