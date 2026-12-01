#include "geometry/surface_nets.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <thread>

namespace cardiac {

using glm::ivec3;
using glm::vec3;

namespace {

constexpr int kBlock = 8;

// Executa fn(i) para i em [0, n) usando várias threads.
template <class Fn>
void parallelFor(int n, int threads, Fn fn) {
  if (threads <= 0) threads = static_cast<int>(std::max(1u, std::thread::hardware_concurrency()));
  threads = std::min(threads, std::max(n, 1));
  std::atomic<int> next{0};
  auto worker = [&]() {
    for (int i = next.fetch_add(1); i < n; i = next.fetch_add(1)) fn(i);
  };
  std::vector<std::thread> pool;
  for (int t = 1; t < threads; ++t) pool.emplace_back(worker);
  worker();
  for (auto& th : pool) th.join();
}

}  // namespace

RawMesh extractSurfaceNets(const ScalarField& field, const vec3& minCorner, const vec3& maxCorner,
                           const SurfaceNetsOptions& opt) {
  const float h = opt.cell;
  const ivec3 n = ivec3(glm::ceil((maxCorner - minCorner) / h)) + ivec3(1);  // número de cantos
  const auto idx = [&](int i, int j, int k) {
    return (static_cast<std::size_t>(k) * static_cast<std::size_t>(n.y) + static_cast<std::size_t>(j)) *
               static_cast<std::size_t>(n.x) +
           static_cast<std::size_t>(i);
  };
  const auto pos = [&](int i, int j, int k) {
    return minCorner + h * vec3(static_cast<float>(i), static_cast<float>(j), static_cast<float>(k));
  };

  std::vector<float> val(static_cast<std::size_t>(n.x) * static_cast<std::size_t>(n.y) * static_cast<std::size_t>(n.z));

  // 1) Avaliação do campo, por blocos, descartando blocos longe da superfície.
  const ivec3 nb = (n + ivec3(kBlock - 1)) / kBlock;
  const int blocks = nb.x * nb.y * nb.z;
  parallelFor(blocks, opt.threads, [&](int b) {
    const int bx = b % nb.x;
    const int by = (b / nb.x) % nb.y;
    const int bz = b / (nb.x * nb.y);
    const ivec3 lo(bx * kBlock, by * kBlock, bz * kBlock);
    // Cada bloco "possui" os cantos [lo, lo+kBlock); o último bloco inclui o canto de borda.
    const ivec3 hi(bx == nb.x - 1 ? n.x : lo.x + kBlock, by == nb.y - 1 ? n.y : lo.y + kBlock,
                   bz == nb.z - 1 ? n.z : lo.z + kBlock);
    const vec3 c = pos(lo.x, lo.y, lo.z) + h * 0.5f * static_cast<float>(kBlock);
    const float fc = field(c);
    const float halfDiag = 1.7320508f * h * (0.5f * kBlock + 1.0f);
    if (std::abs(fc) > 1.6f * halfDiag + 0.3f) {
      for (int k = lo.z; k < hi.z; ++k)
        for (int j = lo.y; j < hi.y; ++j)
          for (int i = lo.x; i < hi.x; ++i) val[idx(i, j, k)] = fc;
      return;
    }
    for (int k = lo.z; k < hi.z; ++k)
      for (int j = lo.y; j < hi.y; ++j)
        for (int i = lo.x; i < hi.x; ++i) val[idx(i, j, k)] = field(pos(i, j, k));
  });

  // 2) Um vértice por célula que cruza a superfície.
  const ivec3 cells = n - ivec3(1);
  std::vector<std::int32_t> cellVertex(
      static_cast<std::size_t>(cells.x) * static_cast<std::size_t>(cells.y) * static_cast<std::size_t>(cells.z), -1);
  const auto cidx = [&](int i, int j, int k) {
    return (static_cast<std::size_t>(k) * static_cast<std::size_t>(cells.y) + static_cast<std::size_t>(j)) *
               static_cast<std::size_t>(cells.x) +
           static_cast<std::size_t>(i);
  };

  static constexpr int kCorner[8][3] = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0},
                                        {0, 0, 1}, {1, 0, 1}, {0, 1, 1}, {1, 1, 1}};
  static constexpr int kEdge[12][2] = {{0, 1}, {2, 3}, {4, 5}, {6, 7}, {0, 2}, {1, 3},
                                       {4, 6}, {5, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};

  RawMesh mesh;
  for (int k = 0; k < cells.z; ++k) {
    for (int j = 0; j < cells.y; ++j) {
      for (int i = 0; i < cells.x; ++i) {
        float f[8];
        int mask = 0;
        for (int c = 0; c < 8; ++c) {
          f[c] = val[idx(i + kCorner[c][0], j + kCorner[c][1], k + kCorner[c][2])];
          if (f[c] < 0.0f) mask |= 1 << c;
        }
        if (mask == 0 || mask == 255) continue;
        vec3 sum(0.0f);
        int count = 0;
        for (const auto& e : kEdge) {
          const float fa = f[e[0]], fb = f[e[1]];
          if ((fa < 0.0f) == (fb < 0.0f)) continue;
          const float t = fa / (fa - fb);
          const vec3 pa(static_cast<float>(kCorner[e[0]][0]), static_cast<float>(kCorner[e[0]][1]),
                        static_cast<float>(kCorner[e[0]][2]));
          const vec3 pb(static_cast<float>(kCorner[e[1]][0]), static_cast<float>(kCorner[e[1]][1]),
                        static_cast<float>(kCorner[e[1]][2]));
          sum += pa + t * (pb - pa);
          ++count;
        }
        const vec3 local = sum / static_cast<float>(count);
        cellVertex[cidx(i, j, k)] = static_cast<std::int32_t>(mesh.positions.size());
        mesh.positions.push_back(pos(i, j, k) + h * local);
      }
    }
  }

  // 3) Uma face (quad) para cada aresta da grade que cruza a superfície.
  auto quad = [&](int a, int b, int c, int d, bool flip) {
    if (a < 0 || b < 0 || c < 0 || d < 0) return;
    const auto A = static_cast<std::uint32_t>(a), B = static_cast<std::uint32_t>(b), C = static_cast<std::uint32_t>(c),
               D = static_cast<std::uint32_t>(d);
    if (!flip) {
      mesh.indices.insert(mesh.indices.end(), {A, B, C, A, C, D});
    } else {
      mesh.indices.insert(mesh.indices.end(), {A, D, C, A, C, B});
    }
  };
  for (int k = 1; k < n.z - 1; ++k) {
    for (int j = 1; j < n.y - 1; ++j) {
      for (int i = 1; i < n.x - 1; ++i) {
        const float v0 = val[idx(i, j, k)];
        const bool in0 = v0 < 0.0f;
        // aresta ao longo de +x
        if (i + 1 < n.x) {
          const bool in1 = val[idx(i + 1, j, k)] < 0.0f;
          if (in0 != in1) {
            quad(cellVertex[cidx(i, j - 1, k - 1)], cellVertex[cidx(i, j, k - 1)], cellVertex[cidx(i, j, k)],
                 cellVertex[cidx(i, j - 1, k)], !in0);
          }
        }
        // aresta ao longo de +y
        if (j + 1 < n.y) {
          const bool in1 = val[idx(i, j + 1, k)] < 0.0f;
          if (in0 != in1) {
            quad(cellVertex[cidx(i - 1, j, k - 1)], cellVertex[cidx(i - 1, j, k)], cellVertex[cidx(i, j, k)],
                 cellVertex[cidx(i, j, k - 1)], !in0);
          }
        }
        // aresta ao longo de +z
        if (k + 1 < n.z) {
          const bool in1 = val[idx(i, j, k + 1)] < 0.0f;
          if (in0 != in1) {
            quad(cellVertex[cidx(i - 1, j - 1, k)], cellVertex[cidx(i, j - 1, k)], cellVertex[cidx(i, j, k)],
                 cellVertex[cidx(i - 1, j, k)], !in0);
          }
        }
      }
    }
  }

  // 4) Refinamento: projeta cada vértice sobre a superfície exata (passos de Newton).
  if (opt.refineIterations > 0) {
    const float e = h * 0.35f;
    const int count = static_cast<int>(mesh.positions.size());
    parallelFor((count + 255) / 256, opt.threads, [&](int chunk) {
      const int begin = chunk * 256;
      const int end = std::min(count, begin + 256);
      for (int v = begin; v < end; ++v) {
        vec3 p = mesh.positions[static_cast<std::size_t>(v)];
        for (int it = 0; it < opt.refineIterations; ++it) {
          const float f0 = field(p);
          const vec3 g(field({p.x + e, p.y, p.z}) - field({p.x - e, p.y, p.z}),
                       field({p.x, p.y + e, p.z}) - field({p.x, p.y - e, p.z}),
                       field({p.x, p.y, p.z + e}) - field({p.x, p.y, p.z - e}));
          const float gl = glm::dot(g, g) / (4.0f * e * e);
          if (gl < 1e-6f) break;
          vec3 step = (g / (2.0f * e)) * (f0 / gl);
          const float len = glm::length(step);
          if (len > 0.6f * h) step *= 0.6f * h / len;  // nunca sai da vizinhança da célula
          p -= step;
        }
        mesh.positions[static_cast<std::size_t>(v)] = p;
      }
    });
  }
  return mesh;
}

}  // namespace cardiac
