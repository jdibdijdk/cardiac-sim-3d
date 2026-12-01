// Extração de superfície (Naive Surface Nets) de um campo escalar implícito.
#pragma once

#include <cstdint>
#include <functional>
#include <vector>

#include <glm/glm.hpp>

namespace cardiac {

struct RawMesh {
  std::vector<glm::vec3> positions;
  std::vector<std::uint32_t> indices;  // triângulos; normais voltadas para valores positivos do campo
};

using ScalarField = std::function<float(const glm::vec3&)>;

struct SurfaceNetsOptions {
  float cell = 0.1f;         // tamanho da célula (mesma unidade do campo)
  int threads = 0;           // 0 = todos os núcleos disponíveis
  int refineIterations = 2;  // projeções de Newton para aproximar a superfície exata
};

// Extrai a isosuperfície f = 0 no volume [minCorner, maxCorner]. O campo deve se comportar
// aproximadamente como uma distância assinada (usada para descartar regiões distantes).
RawMesh extractSurfaceNets(const ScalarField& field, const glm::vec3& minCorner, const glm::vec3& maxCorner,
                           const SurfaceNetsOptions& options);

}  // namespace cardiac
