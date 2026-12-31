#include "MeshPrimitives.h"

#include <cmath>

namespace pixeler
{
  static constexpr float PI_F{3.14159265358979323846f};

  Mesh3D MeshPrimitives::createCube(float size)
  {
    return createBox(size, size, size);
  }

  Mesh3D MeshPrimitives::createBox(float width, float height, float depth)
  {
    const float hx = width * 0.5f;
    const float hy = height * 0.5f;
    const float hz = depth * 0.5f;

    // 24 вершини (по 4 на кожну грань) для чітких нормалей та UV на ребрах
    const Vertex3D vertices[24] = {
        // Передня грань (+Z)
        {{-hx, -hy, hz}, {0.0f, 0.0f, 1.0f}, {0.0f, 1.0f}},
        {{hx, -hy, hz}, {0.0f, 0.0f, 1.0f}, {1.0f, 1.0f}},
        {{hx, hy, hz}, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f}},
        {{-hx, hy, hz}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f}},

        // Задня грань (-Z)
        {{hx, -hy, -hz}, {0.0f, 0.0f, -1.0f}, {0.0f, 1.0f}},
        {{-hx, -hy, -hz}, {0.0f, 0.0f, -1.0f}, {1.0f, 1.0f}},
        {{-hx, hy, -hz}, {0.0f, 0.0f, -1.0f}, {1.0f, 0.0f}},
        {{hx, hy, -hz}, {0.0f, 0.0f, -1.0f}, {0.0f, 0.0f}},

        // Ліва грань (-X)
        {{-hx, -hy, -hz}, {-1.0f, 0.0f, 0.0f}, {0.0f, 1.0f}},
        {{-hx, -hy, hz}, {-1.0f, 0.0f, 0.0f}, {1.0f, 1.0f}},
        {{-hx, hy, hz}, {-1.0f, 0.0f, 0.0f}, {1.0f, 0.0f}},
        {{-hx, hy, -hz}, {-1.0f, 0.0f, 0.0f}, {0.0f, 0.0f}},

        // Права грань (+X)
        {{hx, -hy, hz}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f}},
        {{hx, -hy, -hz}, {1.0f, 0.0f, 0.0f}, {1.0f, 1.0f}},
        {{hx, hy, -hz}, {1.0f, 0.0f, 0.0f}, {1.0f, 0.0f}},
        {{hx, hy, hz}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f}},

        // Верхня грань (+Y)
        {{-hx, hy, hz}, {0.0f, 1.0f, 0.0f}, {0.0f, 1.0f}},
        {{hx, hy, hz}, {0.0f, 1.0f, 0.0f}, {1.0f, 1.0f}},
        {{hx, hy, -hz}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f}},
        {{-hx, hy, -hz}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}},

        // Нижня грань (-Y)
        {{-hx, -hy, -hz}, {0.0f, -1.0f, 0.0f}, {0.0f, 1.0f}},
        {{hx, -hy, -hz}, {0.0f, -1.0f, 0.0f}, {1.0f, 1.0f}},
        {{hx, -hy, hz}, {0.0f, -1.0f, 0.0f}, {1.0f, 0.0f}},
        {{-hx, -hy, hz}, {0.0f, -1.0f, 0.0f}, {0.0f, 0.0f}}};

    const uint16_t indices[36] = {
        0, 1, 2, 0, 2, 3,
        4, 5, 6, 4, 6, 7,
        8, 9, 10, 8, 10, 11,
        12, 13, 14, 12, 14, 15,
        16, 17, 18, 16, 18, 19,
        20, 21, 22, 20, 22, 23};

    Mesh3D mesh;
    mesh.copyFrom(vertices, 24, indices, 36);
    return mesh;
  }

  Mesh3D MeshPrimitives::createPlane(float width, float depth, uint16_t seg_x, uint16_t seg_z)
  {
    if (seg_x == 0)
      seg_x = 1;

    if (seg_z == 0)
      seg_z = 1;

    Mesh3D mesh;
    if (seg_x >= 65535u || seg_z >= 65535u)
      return mesh;

    const uint32_t vx_count = static_cast<uint32_t>(seg_x) + 1u;
    const uint32_t vz_count = static_cast<uint32_t>(seg_z) + 1u;
    if (vx_count > 65535u / vz_count || static_cast<uint32_t>(seg_x) > (65535u / 6u) / static_cast<uint32_t>(seg_z))
      return mesh;

    const uint32_t total_verts = vx_count * vz_count;
    const uint32_t total_indices = static_cast<uint32_t>(seg_x) * static_cast<uint32_t>(seg_z) * 6u;

    if (!mesh.allocate(static_cast<uint16_t>(total_verts), static_cast<uint16_t>(total_indices)))
      return mesh;

    Vertex3D* verts = mesh.getMutableVertices();
    uint16_t* inds = mesh.getMutableIndices();

    const float half_w = width * 0.5f;
    const float half_d = depth * 0.5f;
    const float inv_sx = 1.0f / static_cast<float>(seg_x);
    const float inv_sz = 1.0f / static_cast<float>(seg_z);

    uint16_t v_idx = 0;
    for (uint16_t z = 0; z < vz_count; ++z)
    {
      const float vz = static_cast<float>(z) * inv_sz;
      const float pz = -half_d + vz * depth;

      for (uint16_t x = 0; x < vx_count; ++x)
      {
        const float ux = static_cast<float>(x) * inv_sx;
        const float px = -half_w + ux * width;

        verts[v_idx].pos = {px, 0.0f, pz};
        verts[v_idx].normal = {0.0f, 1.0f, 0.0f};
        verts[v_idx].uv = {ux, vz};
        ++v_idx;
      }
    }

    uint16_t i_idx = 0;
    for (uint16_t z = 0; z < seg_z; ++z)
    {
      for (uint16_t x = 0; x < seg_x; ++x)
      {
        const uint16_t top_left = z * vx_count + x;
        const uint16_t top_right = top_left + 1;
        const uint16_t bot_left = top_left + vx_count;
        const uint16_t bot_right = bot_left + 1;

        inds[i_idx++] = top_left;
        inds[i_idx++] = bot_left;
        inds[i_idx++] = bot_right;

        inds[i_idx++] = top_left;
        inds[i_idx++] = bot_right;
        inds[i_idx++] = top_right;
      }
    }

    mesh.recalculateBounds();
    return mesh;
  }

  Mesh3D MeshPrimitives::createPyramid(float base_size, float height)
  {
    const float h = base_size * 0.5f;
    const Vec3 apex{0.0f, height, 0.0f};

    const Vertex3D vertices[16] = {
        // Основа (-Y)
        {{-h, 0.0f, -h}, {0.0f, -1.0f, 0.0f}, {0.0f, 0.0f}},
        {{h, 0.0f, -h}, {0.0f, -1.0f, 0.0f}, {1.0f, 0.0f}},
        {{h, 0.0f, h}, {0.0f, -1.0f, 0.0f}, {1.0f, 1.0f}},
        {{-h, 0.0f, h}, {0.0f, -1.0f, 0.0f}, {0.0f, 1.0f}},

        // Передня грань (+Z)
        {{-h, 0.0f, h}, {0.0f, 0.0f, 1.0f}, {0.0f, 1.0f}},
        {{h, 0.0f, h}, {0.0f, 0.0f, 1.0f}, {1.0f, 1.0f}},
        {apex, {0.0f, 0.0f, 1.0f}, {0.5f, 0.0f}},

        // Права грань (+X)
        {{h, 0.0f, h}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f}},
        {{h, 0.0f, -h}, {1.0f, 0.0f, 0.0f}, {1.0f, 1.0f}},
        {apex, {1.0f, 0.0f, 0.0f}, {0.5f, 0.0f}},

        // Задня грань (-Z)
        {{h, 0.0f, -h}, {0.0f, 0.0f, -1.0f}, {0.0f, 1.0f}},
        {{-h, 0.0f, -h}, {0.0f, 0.0f, -1.0f}, {1.0f, 1.0f}},
        {apex, {0.0f, 0.0f, -1.0f}, {0.5f, 0.0f}},

        // Ліва грань (-X)
        {{-h, 0.0f, -h}, {-1.0f, 0.0f, 0.0f}, {0.0f, 1.0f}},
        {{-h, 0.0f, h}, {-1.0f, 0.0f, 0.0f}, {1.0f, 1.0f}},
        {apex, {-1.0f, 0.0f, 0.0f}, {0.5f, 0.0f}}};

    const uint16_t indices[18] = {
        0, 1, 2, 0, 2, 3,
        4, 5, 6,
        7, 8, 9,
        10, 11, 12,
        13, 14, 15};

    Mesh3D mesh;
    if (mesh.copyFrom(vertices, 16, indices, 18))
      mesh.recalculateNormals();

    return mesh;
  }

  Mesh3D MeshPrimitives::createSphere(float radius, uint8_t rings, uint8_t sectors)
  {
    if (rings < 3)
      rings = 3;

    if (sectors < 3)
      sectors = 3;

    const uint32_t total_verts = static_cast<uint32_t>(rings + 1u) * static_cast<uint32_t>(sectors + 1u);
    const uint32_t total_indices = static_cast<uint32_t>(rings) * static_cast<uint32_t>(sectors) * 6u;

    Mesh3D mesh;
    if (total_verts > 65535u || total_indices > 65535u)
      return mesh;

    if (!mesh.allocate(static_cast<uint16_t>(total_verts), static_cast<uint16_t>(total_indices)))
      return mesh;

    Vertex3D* verts = mesh.getMutableVertices();
    uint16_t* inds = mesh.getMutableIndices();

    const float inv_r = 1.0f / static_cast<float>(rings);
    const float inv_s = 1.0f / static_cast<float>(sectors);

    uint16_t v_idx = 0;
    for (uint16_t r = 0; r <= rings; ++r)
    {
      const float v = static_cast<float>(r) * inv_r;
      const float phi = v * PI_F;
      const float sin_phi = sinf(phi);
      const float cos_phi = cosf(phi);

      for (uint16_t s = 0; s <= sectors; ++s)
      {
        const float u = static_cast<float>(s) * inv_s;
        const float theta = u * 2.0f * PI_F;

        const float nx = sin_phi * cosf(theta);
        const float ny = cos_phi;
        const float nz = sin_phi * sinf(theta);

        verts[v_idx].pos = {nx * radius, ny * radius, nz * radius};
        verts[v_idx].normal = {nx, ny, nz};
        verts[v_idx].uv = {u, v};
        ++v_idx;
      }
    }

    const uint16_t stride = sectors + 1;
    uint16_t i_idx = 0;
    for (uint8_t r = 0; r < rings; ++r)
    {
      for (uint8_t s = 0; s < sectors; ++s)
      {
        const uint16_t cur = r * stride + s;
        const uint16_t next = cur + stride;

        inds[i_idx++] = cur;
        inds[i_idx++] = cur + 1;
        inds[i_idx++] = next + 1;

        inds[i_idx++] = cur;
        inds[i_idx++] = next + 1;
        inds[i_idx++] = next;
      }
    }

    mesh.recalculateBounds();
    return mesh;
  }
}  // namespace pixeler
