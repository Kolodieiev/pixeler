#include "Terrain3D.h"

#include <cmath>
#include <cstdlib>
#include <cstring>

#include "defines.h"

namespace pixeler
{
  static constexpr float DEG_TO_RAD_F{0.0174532925f};

  static void* allocTerrainBuf(size_t bytes)
  {
    if (psramInit())
      return ps_malloc(bytes);

    return malloc(bytes);
  }

  Terrain3D::~Terrain3D()
  {
    clear();
  }

  void Terrain3D::clear()
  {
    _chunks.clear();
    free(_heights);
    _heights = nullptr;
    _grid_w = 0;
    _grid_d = 0;
    _inv_cell_size = 1.0f;
    _origin_x = 0.0f;
    _origin_z = 0.0f;
    _max_height = 0.0f;
  }

  bool Terrain3D::allocateGrid(uint16_t grid_w, uint16_t grid_d, float cell_size)
  {
    clear();

    if (grid_w < 2 || grid_d < 2 || cell_size <= 0.0f)
      return false;

    const size_t count = static_cast<size_t>(grid_w) * static_cast<size_t>(grid_d);
    _heights = static_cast<float*>(allocTerrainBuf(count * sizeof(float)));
    if (!_heights)
    {
      log_e("Terrain3D: недостатньо пам'яті для карти висот %ux%u", grid_w, grid_d);
      return false;
    }

    _grid_w = grid_w;
    _grid_d = grid_d;
    _cell_size = cell_size;
    _inv_cell_size = 1.0f / cell_size;
    _origin_x = -static_cast<float>(grid_w - 1) * cell_size * 0.5f;
    _origin_z = -static_cast<float>(grid_d - 1) * cell_size * 0.5f;
    _max_height = 0.0f;
    return true;
  }

  float* Terrain3D::getMutableHeights()
  {
    return _heights;
  }

  bool Terrain3D::rebuildChunks(uint16_t chunk_cells)
  {
    if (!_heights || _grid_w < 2 || _grid_d < 2)
      return false;

    return buildChunks(chunk_cells);
  }

  bool Terrain3D::buildFromFloats(const float* heights,
                                  uint16_t grid_w,
                                  uint16_t grid_d,
                                  float cell_size,
                                  uint16_t chunk_cells)
  {
    if (!heights || !allocateGrid(grid_w, grid_d, cell_size))
      return false;

    const size_t count = static_cast<size_t>(grid_w) * static_cast<size_t>(grid_d);
    memcpy(_heights, heights, count * sizeof(float));
    return buildChunks(chunk_cells);
  }

  bool Terrain3D::buildFromBytes(const uint8_t* heightmap,
                                 uint16_t grid_w,
                                 uint16_t grid_d,
                                 float cell_size,
                                 float max_height,
                                 uint16_t chunk_cells)
  {
    if (!heightmap || !allocateGrid(grid_w, grid_d, cell_size))
      return false;

    const size_t count = static_cast<size_t>(grid_w) * static_cast<size_t>(grid_d);
    const float scale = max_height / 255.0f;
    for (size_t i = 0; i < count; ++i)
      _heights[i] = static_cast<float>(heightmap[i]) * scale;

    return buildChunks(chunk_cells);
  }

  bool Terrain3D::buildChunks(uint16_t chunk_cells)
  {
    if (chunk_cells == 0)
      chunk_cells = 8;

    const size_t total_verts = static_cast<size_t>(_grid_w) * static_cast<size_t>(_grid_d);
    float max_h = _heights[0];
    for (size_t i = 1; i < total_verts; ++i)
      if (_heights[i] > max_h)
        max_h = _heights[i];

    _max_height = max_h;

    const uint16_t cells_x = _grid_w - 1;
    const uint16_t cells_z = _grid_d - 1;
    const uint16_t chunks_x = (cells_x + chunk_cells - 1) / chunk_cells;
    const uint16_t chunks_z = (cells_z + chunk_cells - 1) / chunk_cells;

    _chunks.clear();
    _chunks.reserve(static_cast<size_t>(chunks_x) * chunks_z);

    for (uint16_t cz = 0; cz < chunks_z; ++cz)
    {
      const uint16_t z0 = cz * chunk_cells;
      const uint16_t z1 = (z0 + chunk_cells > cells_z) ? cells_z : (z0 + chunk_cells);
      const uint16_t sub_z = z1 - z0;

      for (uint16_t cx = 0; cx < chunks_x; ++cx)
      {
        const uint16_t x0 = cx * chunk_cells;
        const uint16_t x1 = (x0 + chunk_cells > cells_x) ? cells_x : (x0 + chunk_cells);
        const uint16_t sub_x = x1 - x0;

        const uint32_t vx_cnt = static_cast<uint32_t>(sub_x) + 1u;
        const uint32_t vz_cnt = static_cast<uint32_t>(sub_z) + 1u;
        if (sub_x == 0 || sub_z == 0 || vx_cnt > 65535u / vz_cnt ||
            static_cast<uint32_t>(sub_x) > (65535u / 6u) / static_cast<uint32_t>(sub_z))
        {
          clear();
          return false;
        }

        const uint16_t vert_cnt = static_cast<uint16_t>(vx_cnt * vz_cnt);
        const uint16_t ind_cnt = static_cast<uint16_t>(static_cast<uint32_t>(sub_x) * static_cast<uint32_t>(sub_z) * 6u);

        Mesh3D chunk;
        if (!chunk.allocate(vert_cnt, ind_cnt))
        {
          clear();
          return false;
        }

        Vertex3D* verts = chunk.getMutableVertices();
        uint16_t* inds = chunk.getMutableIndices();

        uint16_t v_idx = 0;
        for (uint16_t lz = 0; lz < vz_cnt; ++lz)
        {
          const uint16_t gz = z0 + lz;
          const float wz = _origin_z + static_cast<float>(gz) * _cell_size;

          for (uint16_t lx = 0; lx < vx_cnt; ++lx)
          {
            const uint16_t gx = x0 + lx;
            const float wx = _origin_x + static_cast<float>(gx) * _cell_size;
            const float wy = getGridHeight(gx, gz);

            // Безшовна нормаль по повній карті висот (без видимих швів на межах чанків при Gouraud-освітленні)
            const uint16_t gx_l = (gx > 0) ? (gx - 1) : gx;
            const uint16_t gx_r = (gx + 1 < _grid_w) ? (gx + 1) : gx;
            const uint16_t gz_d = (gz > 0) ? (gz - 1) : gz;
            const uint16_t gz_u = (gz + 1 < _grid_d) ? (gz + 1) : gz;
            const float dx = static_cast<float>(gx_r - gx_l) * _cell_size;
            const float dz = static_cast<float>(gz_u - gz_d) * _cell_size;
            const float nx = (getGridHeight(gx_l, gz) - getGridHeight(gx_r, gz)) / dx;
            const float nz = (getGridHeight(gx, gz_d) - getGridHeight(gx, gz_u)) / dz;

            verts[v_idx].pos = {wx, wy, wz};
            verts[v_idx].normal = Vec3{nx, 1.0f, nz}.normalized();
            verts[v_idx].uv = {static_cast<float>(gx), static_cast<float>(gz)};
            ++v_idx;
          }
        }

        uint16_t i_idx = 0;
        for (uint16_t lz = 0; lz < sub_z; ++lz)
        {
          for (uint16_t lx = 0; lx < sub_x; ++lx)
          {
            const uint16_t tl = lz * vx_cnt + lx;
            const uint16_t tr = tl + 1;
            const uint16_t bl = tl + vx_cnt;
            const uint16_t br = bl + 1;

            inds[i_idx++] = tl;
            inds[i_idx++] = bl;
            inds[i_idx++] = br;

            inds[i_idx++] = tl;
            inds[i_idx++] = br;
            inds[i_idx++] = tr;
          }
        }

        chunk.recalculateBounds();
        _chunks.push_back(std::move(chunk));
      }
    }

    return true;
  }

  float Terrain3D::getGridHeight(uint16_t gx, uint16_t gz) const
  {
    return _heights[static_cast<size_t>(gz) * _grid_w + gx];
  }

  void Terrain3D::setMaterial(const Material3D& material)
  {
    _material = material;
  }

  Material3D& Terrain3D::getMaterial()
  {
    return _material;
  }

  void Terrain3D::render(Renderer3D& renderer) const
  {
#if ENGINE3D_DIAGNOSTICS_ENABLED
    renderer.setHighlightHeavySuspended(true);
#endif
    for (const Mesh3D& chunk : _chunks)
      renderer.submitMesh(chunk, _material, _identity_mat);
#if ENGINE3D_DIAGNOSTICS_ENABLED
    renderer.setHighlightHeavySuspended(false);
#endif
  }

  float Terrain3D::getHeightAt(float world_x, float world_z) const
  {
    if (!_heights || _grid_w < 2 || _grid_d < 2)
      return 0.0f;

    const float fx = (world_x - _origin_x) * _inv_cell_size;
    const float fz = (world_z - _origin_z) * _inv_cell_size;

    const float max_fx = static_cast<float>(_grid_w - 1);
    const float max_fz = static_cast<float>(_grid_d - 1);
    if (fx < 0.0f || fz < 0.0f || fx > max_fx || fz > max_fz)
      return 0.0f;

    uint16_t gx = static_cast<uint16_t>(fx);
    uint16_t gz = static_cast<uint16_t>(fz);
    if (gx >= _grid_w - 1)
      gx = static_cast<uint16_t>(_grid_w - 2);
    if (gz >= _grid_d - 1)
      gz = static_cast<uint16_t>(_grid_d - 2);

    const float u = fx - static_cast<float>(gx);
    const float v = fz - static_cast<float>(gz);

    const float h_tl = getGridHeight(gx, gz);
    const float h_tr = getGridHeight(gx + 1, gz);
    const float h_bl = getGridHeight(gx, gz + 1);
    const float h_br = getGridHeight(gx + 1, gz + 1);

    // Точна барицентрична інтерполяція відповідно до розбиття клітинки на 2 трикутники (tl-bl-br та tl-br-tr)
    if (u <= v)
      return h_tl + (h_br - h_bl) * u + (h_bl - h_tl) * v;

    return h_tl + (h_tr - h_tl) * u + (h_br - h_tr) * v;
  }

  bool Terrain3D::isRayOccluded(const Vec3& origin, const Vec3& delta, float dist, float height_bias) const
  {
    if (!_heights || _grid_w < 2 || _grid_d < 2 || dist <= 1.2f)
      return false;

    const float end_y = origin.y + delta.y;
    if (origin.y > _max_height && end_y > _max_height)
      return false;

    constexpr float END_MARGIN{0.45f};
    constexpr uint8_t MAX_STEPS{18};

    // Фіксований світовий крок (< половини клітинки сітки), щоб довгі промені не перестрибували вузькі береги й пагорби
    const float t_start = fminf(_cell_size * 0.35f, dist * 0.2f);
    const float t_end = dist - END_MARGIN;
    if (t_end <= t_start)
      return false;

    const float march_len = t_end - t_start;
    const float desired_step = _cell_size * 0.45f;
    const float raw_steps = march_len / desired_step + 1.0f;
    const uint8_t steps = (raw_steps >= static_cast<float>(MAX_STEPS))
        ? MAX_STEPS
        : static_cast<uint8_t>(raw_steps);

    const float inv_dist = 1.0f / dist;
    const float start_frac = t_start * inv_dist;
    const float step_frac = (steps > 1) ? ((march_len * inv_dist) / static_cast<float>(steps - 1)) : 0.0f;

    float fx = (origin.x + delta.x * start_frac - _origin_x) * _inv_cell_size;
    float fz = (origin.z + delta.z * start_frac - _origin_z) * _inv_cell_size;
    float sy = origin.y + delta.y * start_frac;

    const float dfx = delta.x * step_frac * _inv_cell_size;
    const float dfz = delta.z * step_frac * _inv_cell_size;
    const float dsy = delta.y * step_frac;

    const float max_fx = static_cast<float>(_grid_w - 1);
    const float max_fz = static_cast<float>(_grid_d - 1);

    for (uint8_t s = 0; s < steps; ++s)
    {
      if (fx >= 0.0f && fz >= 0.0f && fx < max_fx && fz < max_fz)
      {
        const uint16_t gx = static_cast<uint16_t>(fx);
        const uint16_t gz = static_cast<uint16_t>(fz);
        const float u = fx - static_cast<float>(gx);
        const float v = fz - static_cast<float>(gz);

        const size_t row = static_cast<size_t>(gz) * _grid_w + gx;
        const float h_tl = _heights[row];
        const float h_tr = _heights[row + 1];
        const float h_bl = _heights[row + _grid_w];
        const float h_br = _heights[row + _grid_w + 1];

        const float h = (u <= v)
                            ? (h_tl + (h_br - h_bl) * u + (h_bl - h_tl) * v)
                            : (h_tl + (h_tr - h_tl) * u + (h_br - h_tr) * v);

        if (h > sy + height_bias)
          return true;
      }

      fx += dfx;
      fz += dfz;
      sy += dsy;
    }

    return false;
  }

  Vec3 Terrain3D::getNormalAt(float world_x, float world_z) const
  {
    if (!isInside(world_x, world_z))
      return Vec3::up();

    const float eps = _cell_size * 0.25f;
    const float max_x = _origin_x + static_cast<float>(_grid_w - 1) * _cell_size;
    const float max_z = _origin_z + static_cast<float>(_grid_d - 1) * _cell_size;
    const float cx = fmaxf(_origin_x, fminf(max_x, world_x));
    const float cz = fmaxf(_origin_z, fminf(max_z, world_z));

    const float xl = fmaxf(_origin_x, cx - eps);
    const float xr = fminf(max_x, cx + eps);
    const float zd = fmaxf(_origin_z, cz - eps);
    const float zu = fminf(max_z, cz + eps);

    const float h_l = getHeightAt(xl, cz);
    const float h_r = getHeightAt(xr, cz);
    const float h_d = getHeightAt(cx, zd);
    const float h_u = getHeightAt(cx, zu);

    const float dx = xr - xl;
    const float dz = zu - zd;
    const float nx = (dx > 1e-6f) ? ((h_l - h_r) / dx) : 0.0f;
    const float nz = (dz > 1e-6f) ? ((h_d - h_u) / dz) : 0.0f;
    return Vec3{nx, 1.0f, nz}.normalized();
  }

  bool Terrain3D::isWalkable(float world_x, float world_z, float max_slope_deg) const
  {
    if (max_slope_deg <= 0.0f || max_slope_deg >= 89.5f)
      return true;

    const float min_ny = cosf(max_slope_deg * DEG_TO_RAD_F);
    return getNormalAt(world_x, world_z).y >= min_ny;
  }

  bool Terrain3D::canClimb(const Vec3& from_pos, float to_x, float to_z, float max_slope_deg) const
  {
    if (!_heights || max_slope_deg <= 0.0f || max_slope_deg >= 89.5f)
      return true;

    const float from_h = getHeightAt(from_pos.x, from_pos.z);
    const float to_h = getHeightAt(to_x, to_z);

    // Спуск униз або рівна поверхня дозволені завжди, щоб об'єкт не міг застрягнути
    const float dy = to_h - from_h;
    if (dy <= 0.02f)
      return true;

    const float rad = max_slope_deg * DEG_TO_RAD_F;
    const float dx = to_x - from_pos.x;
    const float dz = to_z - from_pos.z;
    const float horiz = sqrtf(dx * dx + dz * dz);
    if (horiz > 1e-4f && dy > horiz * tanf(rad))
      return false;

    return getNormalAt(to_x, to_z).y >= cosf(rad);
  }

  bool Terrain3D::isInside(float world_x, float world_z) const
  {
    if (!_heights || _grid_w < 2 || _grid_d < 2)
      return false;

    const float max_x = _origin_x + static_cast<float>(_grid_w - 1) * _cell_size;
    const float max_z = _origin_z + static_cast<float>(_grid_d - 1) * _cell_size;
    return world_x >= _origin_x && world_x <= max_x && world_z >= _origin_z && world_z <= max_z;
  }

  void Terrain3D::clampToBounds(Vec3& pos, float margin) const
  {
    if (!_heights || _grid_w < 2 || _grid_d < 2)
      return;

    const float min_x = _origin_x + margin;
    const float max_x = _origin_x + static_cast<float>(_grid_w - 1) * _cell_size - margin;
    const float min_z = _origin_z + margin;
    const float max_z = _origin_z + static_cast<float>(_grid_d - 1) * _cell_size - margin;

    if (pos.x < min_x)
      pos.x = min_x;
    else if (pos.x > max_x)
      pos.x = max_x;

    if (pos.z < min_z)
      pos.z = min_z;
    else if (pos.z > max_z)
      pos.z = max_z;
  }

  float Terrain3D::getWorldWidth() const
  {
    return (_grid_w > 1) ? static_cast<float>(_grid_w - 1) * _cell_size : 0.0f;
  }

  float Terrain3D::getWorldDepth() const
  {
    return (_grid_d > 1) ? static_cast<float>(_grid_d - 1) * _cell_size : 0.0f;
  }
}  // namespace pixeler
