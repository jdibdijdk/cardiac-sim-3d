// Malha 3D do coração gerada a partir da anatomia procedural.
#pragma once

#include <cstdint>
#include <vector>

#include "geometry/anatomy.hpp"

namespace cardiac {

// Vértice do tecido cardíaco (epicárdio + endocárdio em uma única malha fechada).
// Layout idêntico ao usado pelo shader (18 floats).
struct HeartVertex {
  float pos[3];
  float normal[3];
  float w0[4];   // pesos de proximidade: VE, VD, AE, AD
  float w1[4];   // pesos: aorta, tronco pulmonar, VCS, VCI
  float w2;      // peso: veias pulmonares
  float act[2];  // ordem de ativação normalizada (0..1): atrial, ventricular
  float inner;   // 0 = superfície externa, 1 = endocárdio / íntima
};
static_assert(sizeof(HeartVertex) == 18 * sizeof(float), "layout do vértice inesperado");

struct CoronaryVertex {
  float pos[3];
  float normal[3];
  float w0[4];  // pesos das câmaras (para acompanhar a contração do miocárdio)
};

struct HeartMesh {
  std::vector<HeartVertex> vertices;
  std::vector<std::uint32_t> indices;
  std::vector<CoronaryVertex> coronaryVertices;
  std::vector<std::uint32_t> coronaryIndices;
};

struct HeartMeshOptions {
  float cell = 0.09f;  // resolução da grade (cm)
  int threads = 0;
};

HeartMesh buildHeartMesh(const Anatomy& anatomy, const HeartMeshOptions& options = {});

// Volume (cm³ = mL) fechado por uma malha triangular orientada; útil para validação.
double meshVolume(const HeartMesh& mesh);

}  // namespace cardiac
