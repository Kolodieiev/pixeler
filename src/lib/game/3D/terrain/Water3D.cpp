#include "Water3D.h"

#include <cmath>

namespace pixeler
{
  static constexpr uint16_t DEFAULT_WATER_COLOR{0x1D5F};
  static constexpr uint16_t DEFAULT_WATERFALL_COLOR{0x5F3F};
  static constexpr float DEG_TO_RAD_F{0.0174532925f};
  static constexpr float WAVE_Z_FREQ_RATIO{1.15f};
  static constexpr float WAVE_Z_TIME_RATIO{0.82f};
  static constexpr float WAVE_Z_AMP_RATIO{0.7f};
  static constexpr float WAVE_NORMAL_STRENGTH{2.2f};
  static constexpr float WATERFALL_LIP_ARC{0.45f};
  static constexpr float WATERFALL_FLOW_SPEED{5.5f};
  static constexpr float WATERFALL_RIPPLE_AMP{0.10f};
  static constexpr float WATERFALL_RIPPLE_FREQ{1.8f};
  static constexpr float WATER_FAR_LOD_DIST{34.0f};

  bool Water3D::create(float center_x,
                       float center_z,
                       float width,
                       float depth,
                       float water_level,
                       uint16_t cells_x,
                       uint16_t cells_z)
  {
    if (cells_x == 0 || cells_z == 0 || width <= 0.0f || depth <= 0.0f)
      return false;

    const uint16_t vx = static_cast<uint16_t>(cells_x + 1);
    const uint16_t vz = static_cast<uint16_t>(cells_z + 1);
    const uint32_t vert_count = static_cast<uint32_t>(vx) * vz;
    const uint32_t ind_count = static_cast<uint32_t>(cells_x) * cells_z * 6u;

    if (vert_count > 65535u || ind_count > 65535u)
      return false;

    if (!_mesh.allocate(static_cast<uint16_t>(vert_count), static_cast<uint16_t>(ind_count)))
      return false;

    _verts_x = vx;
    _verts_z = vz;
    _is_waterfall = false;
    _water_level = water_level;
    _min_x = center_x - width * 0.5f;
    _max_x = center_x + width * 0.5f;
    _min_z = center_z - depth * 0.5f;
    _max_z = center_z + depth * 0.5f;
    _time = 0.0f;
    _wave_amp = 0.14f;
    _wave_freq = 0.45f;
    _wave_speed = 2.6f;
    _flow_velocity = {};
    _uv_scroll_u = 0.0f;
    _uv_scroll_v = 0.0f;
    _uv_offset_u = 0.0f;
    _uv_offset_v = 0.0f;

    const float step_x = width / static_cast<float>(cells_x);
    const float step_z = depth / static_cast<float>(cells_z);

    Vertex3D* verts = _mesh.getMutableVertices();
    uint16_t* inds = _mesh.getMutableIndices();

    uint16_t v_idx = 0;
    for (uint16_t iz = 0; iz < vz; ++iz)
    {
      const float wz = _min_z + static_cast<float>(iz) * step_z;
      for (uint16_t ix = 0; ix < vx; ++ix)
      {
        const float wx = _min_x + static_cast<float>(ix) * step_x;
        verts[v_idx].pos = {wx, water_level, wz};
        verts[v_idx].normal = {0.0f, 1.0f, 0.0f};
        verts[v_idx].uv = {static_cast<float>(ix), static_cast<float>(iz)};
        ++v_idx;
      }
    }

    uint16_t i_idx = 0;
    for (uint16_t iz = 0; iz < cells_z; ++iz)
    {
      for (uint16_t ix = 0; ix < cells_x; ++ix)
      {
        const uint16_t tl = static_cast<uint16_t>(iz * vx + ix);
        const uint16_t tr = static_cast<uint16_t>(tl + 1);
        const uint16_t bl = static_cast<uint16_t>(tl + vx);
        const uint16_t br = static_cast<uint16_t>(bl + 1);

        inds[i_idx++] = tl;
        inds[i_idx++] = bl;
        inds[i_idx++] = br;

        inds[i_idx++] = tl;
        inds[i_idx++] = br;
        inds[i_idx++] = tr;
      }
    }

    _material = {};
    _material.color = DEFAULT_WATER_COLOR;
    _material.mode = RENDER_GOURAUD_SHADED;
    _material.double_sided = true;
    _material.is_translucent = true;

    _mesh.recalculateBounds();

    // Спрощений 2-трикутний LOD-меш для дальньої відстані (> 28 м)
    if (_lod_mesh.allocate(4, 6))
    {
      Vertex3D* lv = _lod_mesh.getMutableVertices();
      uint16_t* li = _lod_mesh.getMutableIndices();
      lv[0] = {{_min_x, water_level, _min_z}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}};
      lv[1] = {{_max_x, water_level, _min_z}, {0.0f, 1.0f, 0.0f}, {static_cast<float>(cells_x), 0.0f}};
      lv[2] = {{_min_x, water_level, _max_z}, {0.0f, 1.0f, 0.0f}, {0.0f, static_cast<float>(cells_z)}};
      lv[3] = {{_max_x, water_level, _max_z}, {0.0f, 1.0f, 0.0f}, {static_cast<float>(cells_x), static_cast<float>(cells_z)}};
      li[0] = 0;
      li[1] = 2;
      li[2] = 3;
      li[3] = 0;
      li[4] = 3;
      li[5] = 1;
      _lod_mesh.recalculateBounds();
    }

    _use_lod = false;
    return true;
  }

  bool Water3D::createWaterfall(const Vec3& top_center,
                                float width,
                                float height,
                                float yaw_deg,
                                uint16_t cells_x,
                                uint16_t cells_y)
  {
    if (cells_x == 0 || cells_y == 0 || width <= 0.0f || height <= 0.0f)
      return false;

    const uint16_t vx = static_cast<uint16_t>(cells_x + 1);
    const uint16_t vy = static_cast<uint16_t>(cells_y + 1);
    const uint32_t vert_count = static_cast<uint32_t>(vx) * vy;
    const uint32_t ind_count = static_cast<uint32_t>(cells_x) * cells_y * 6u;

    if (vert_count > 65535u || ind_count > 65535u)
      return false;

    if (!_mesh.allocate(static_cast<uint16_t>(vert_count), static_cast<uint16_t>(ind_count)))
      return false;

    const float rad = yaw_deg * DEG_TO_RAD_F;
    const float cs = cosf(rad);
    const float sn = sinf(rad);

    _verts_x = vx;
    _verts_z = vy;
    _is_waterfall = true;
    _wf_top_center = top_center;
    _wf_right = {cs, 0.0f, -sn};
    _wf_forward = {sn, 0.0f, cs};
    _wf_width = width;
    _wf_height = height;
    _water_level = top_center.y;
    _wave_amp = WATERFALL_RIPPLE_AMP;
    _wave_freq = WATERFALL_RIPPLE_FREQ;
    _wave_speed = WATERFALL_FLOW_SPEED;
    _uv_scroll_u = 0.0f;
    _uv_scroll_v = -1.6f;
    _flow_velocity = {};
    _time = 0.0f;
    _uv_offset_u = 0.0f;
    _uv_offset_v = 0.0f;

    Vertex3D* verts = _mesh.getMutableVertices();
    uint16_t* inds = _mesh.getMutableIndices();

    uint16_t v_idx = 0;
    for (uint16_t iy = 0; iy < vy; ++iy)
    {
      const float v_norm = static_cast<float>(iy) / static_cast<float>(cells_y);
      const float y_pos = top_center.y - v_norm * height;
      // Плавний дугоподібний вигин зверху, наче вода зривається з уступу
      const float arc_fwd = sinf(fminf(1.0f, v_norm * 2.5f) * 1.5707963f) * WATERFALL_LIP_ARC;

      for (uint16_t ix = 0; ix < vx; ++ix)
      {
        const float u_norm = (static_cast<float>(ix) / static_cast<float>(cells_x)) - 0.5f;
        const Vec3 base = top_center + _wf_right * (u_norm * width) + _wf_forward * arc_fwd;
        verts[v_idx].pos = {base.x, y_pos, base.z};
        verts[v_idx].normal = _wf_forward;
        verts[v_idx].uv = {static_cast<float>(ix), static_cast<float>(iy)};
        ++v_idx;
      }
    }

    uint16_t i_idx = 0;
    for (uint16_t iy = 0; iy < cells_y; ++iy)
    {
      for (uint16_t ix = 0; ix < cells_x; ++ix)
      {
        const uint16_t tl = static_cast<uint16_t>(iy * vx + ix);
        const uint16_t tr = static_cast<uint16_t>(tl + 1);
        const uint16_t bl = static_cast<uint16_t>(tl + vx);
        const uint16_t br = static_cast<uint16_t>(bl + 1);

        inds[i_idx++] = tl;
        inds[i_idx++] = bl;
        inds[i_idx++] = br;

        inds[i_idx++] = tl;
        inds[i_idx++] = br;
        inds[i_idx++] = tr;
      }
    }

    _material = {};
    _material.color = DEFAULT_WATERFALL_COLOR;
    _material.mode = RENDER_GOURAUD_SHADED;
    _material.double_sided = true;
    _material.is_translucent = true;

    _mesh.recalculateBounds();

    // Спрощений 2-трикутний LOD-меш водоспаду для дальньої відстані (> 28 м)
    if (_lod_mesh.allocate(4, 6))
    {
      const Vec3 half_r = _wf_right * (width * 0.5f);
      const Vec3 bot_off = _wf_forward * WATERFALL_LIP_ARC;
      const Vec3 tl = top_center - half_r;
      const Vec3 tr = top_center + half_r;
      const Vec3 bl = tl + bot_off;
      const Vec3 br = tr + bot_off;
      const float bot_y = top_center.y - height;

      Vertex3D* lv = _lod_mesh.getMutableVertices();
      uint16_t* li = _lod_mesh.getMutableIndices();
      lv[0] = {{tl.x, top_center.y, tl.z}, _wf_forward, {0.0f, 0.0f}};
      lv[1] = {{tr.x, top_center.y, tr.z}, _wf_forward, {static_cast<float>(cells_x), 0.0f}};
      lv[2] = {{bl.x, bot_y, bl.z}, _wf_forward, {0.0f, static_cast<float>(cells_y)}};
      lv[3] = {{br.x, bot_y, br.z}, _wf_forward, {static_cast<float>(cells_x), static_cast<float>(cells_y)}};
      li[0] = 0;
      li[1] = 2;
      li[2] = 3;
      li[3] = 0;
      li[4] = 3;
      li[5] = 1;
      _lod_mesh.recalculateBounds();
    }

    _use_lod = false;
    return true;
  }

  void Water3D::setFlowVelocity(const Vec3& flow)
  {
    _flow_velocity = flow;
  }

  Vec3 Water3D::getFlowAt(const Vec3& pos) const
  {
    if (!isUnderwater(pos))
      return {};

    return _flow_velocity;
  }

  void Water3D::setWaveParams(float amplitude, float frequency, float speed)
  {
    _wave_amp = amplitude;
    _wave_freq = frequency;
    _wave_speed = speed;
  }

  void Water3D::setMaterial(const Material3D& material)
  {
    _material = material;
  }

  Material3D& Water3D::getMaterial()
  {
    return _material;
  }

  void Water3D::setUvScroll(float scroll_u, float scroll_v)
  {
    _uv_scroll_u = scroll_u;
    _uv_scroll_v = scroll_v;
  }

#if ENGINE3D_DIAGNOSTICS_ENABLED
  void Water3D::update(float dt, Diagnostics3D* diag, const Camera3D* camera)
#else
  void Water3D::update(float dt, const Camera3D* camera)
#endif
  {
    if (!_mesh.isValid())
      return;

#if ENGINE3D_DIAGNOSTICS_ENABLED
    const uint32_t t_start = diag ? diagnostic3DMicros() : 0;
#endif

    _time += dt * _wave_speed;
    const bool scroll_uv = (_uv_scroll_u != 0.0f || _uv_scroll_v != 0.0f);
    if (scroll_uv)
    {
      _uv_offset_u += dt * _uv_scroll_u;
      _uv_offset_v += dt * _uv_scroll_v;
      if (_uv_offset_u > 64.0f)
        _uv_offset_u -= 64.0f;
      else if (_uv_offset_u < -64.0f)
        _uv_offset_u += 64.0f;

      if (_uv_offset_v > 64.0f)
        _uv_offset_v -= 64.0f;
      else if (_uv_offset_v < -64.0f)
        _uv_offset_v += 64.0f;
    }

    // Пропускаємо перерахунок вершин, якщо вода поза камерою або далі за WATER_FAR_LOD_DIST від її найближчого краю
    if (camera)
    {
      const Vec3 center = _mesh.getLocalBounds().getCenter();
      const float radius = _mesh.getBoundingRadius();
      const float lod_dist = WATER_FAR_LOD_DIST + radius;
      _use_lod = (center.distSq(camera->getPosition()) > lod_dist * lod_dist);

      if (_use_lod || !camera->isSphereInFrustum(center, radius))
      {
#if ENGINE3D_DIAGNOSTICS_ENABLED
        if (diag)
          diag->timings.water_us += diagnostic3DMicros() - t_start;
#endif
        return;
      }
    }
    else
    {
      _use_lod = false;
    }

    Vertex3D* verts = _mesh.getMutableVertices();

    if (_is_waterfall)
    {
      const float inv_cells_x = 1.0f / static_cast<float>(_verts_x - 1);
      const float inv_cells_y = 1.0f / static_cast<float>(_verts_z - 1);
      const float phase_step_x = 3.14f * inv_cells_x;
      const float cos_step_x = cosf(phase_step_x);
      const float sin_step_x = sinf(phase_step_x);
      uint16_t v_idx = 0;

      for (uint16_t iy = 0; iy < _verts_z; ++iy)
      {
        const float v_norm = static_cast<float>(iy) * inv_cells_y;
        const float y_pos = _wf_top_center.y - v_norm * _wf_height;
        const float arc_fwd = sinf(fminf(1.0f, v_norm * 2.5f) * 1.5707963f) * WATERFALL_LIP_ARC;
        const float row_phase = v_norm * _wf_height * _wave_freq - _time - 1.57f;
        float sp = sinf(row_phase);
        float cp = cosf(row_phase);
        const float uv_v = static_cast<float>(iy) + _uv_offset_v;

        for (uint16_t ix = 0; ix < _verts_x; ++ix)
        {
          const float u_norm = static_cast<float>(ix) * inv_cells_x - 0.5f;
          const float ripple = sp * _wave_amp;
          const Vec3 base = _wf_top_center + _wf_right * (u_norm * _wf_width) + _wf_forward * (arc_fwd + ripple);

          Vertex3D& v = verts[v_idx++];
          v.pos = {base.x, y_pos, base.z};

          const float ny = cp * 0.65f;
          const float inv_nlen = 1.0f / sqrtf(1.0f + ny * ny);
          v.normal = {_wf_forward.x * inv_nlen, ny * inv_nlen, _wf_forward.z * inv_nlen};

          if (scroll_uv)
            v.uv = {static_cast<float>(ix) + _uv_offset_u, uv_v};

          const float next_sp = sp * cos_step_x + cp * sin_step_x;
          cp = cp * cos_step_x - sp * sin_step_x;
          sp = next_sp;
        }
      }

#if ENGINE3D_DIAGNOSTICS_ENABLED
      if (diag)
        diag->timings.water_us += diagnostic3DMicros() - t_start;
#endif
      return;
    }

    const float freq_x = _wave_freq;
    const float freq_z = _wave_freq * WAVE_Z_FREQ_RATIO;
    const float amp_x = _wave_amp;
    const float amp_z = _wave_amp * WAVE_Z_AMP_RATIO;
    const float flow_phase_x = (_flow_velocity.x != 0.0f) ? (-_flow_velocity.x * 0.45f) : 1.0f;
    const float flow_phase_z = (_flow_velocity.z != 0.0f) ? (-_flow_velocity.z * 0.45f) : -WAVE_Z_TIME_RATIO;
    const float t_x = _time * flow_phase_x;
    const float t_z = _time * flow_phase_z;

    const float nx_scale = -freq_x * amp_x * WAVE_NORMAL_STRENGTH;
    const float nz_scale = freq_z * amp_z * WAVE_NORMAL_STRENGTH;

    const float px0 = verts[0].pos.x * freq_x + t_x;
    const float step_px = (_verts_x > 1) ? ((verts[1].pos.x - verts[0].pos.x) * freq_x) : 0.0f;
    const float s_x0 = sinf(px0);
    const float c_x0 = cosf(px0);
    const float cos_step = cosf(step_px);
    const float sin_step = sinf(step_px);

    uint16_t v_idx = 0;
    if (!scroll_uv)
    {
      for (uint16_t iz = 0; iz < _verts_z; ++iz)
      {
        const float pz = verts[v_idx].pos.z * freq_z + t_z;
        const float row_y_base = _water_level + cosf(pz) * amp_z;
        const float nz = sinf(pz) * nz_scale;
        const float row_len_base = 1.0f + nz * nz;

        float sx = s_x0;
        float cx = c_x0;
        for (uint16_t ix = 0; ix < _verts_x; ++ix)
        {
          Vertex3D& v = verts[v_idx++];
          v.pos.y = row_y_base + sx * amp_x;

          const float nx = cx * nx_scale;
          const float inv_len = 1.0f / sqrtf(nx * nx + row_len_base);
          v.normal = {nx * inv_len, inv_len, nz * inv_len};

          const float next_sx = sx * cos_step + cx * sin_step;
          cx = cx * cos_step - sx * sin_step;
          sx = next_sx;
        }
      }
    }
    else
    {
      for (uint16_t iz = 0; iz < _verts_z; ++iz)
      {
        const float pz = verts[v_idx].pos.z * freq_z + t_z;
        const float row_y_base = _water_level + cosf(pz) * amp_z;
        const float nz = sinf(pz) * nz_scale;
        const float row_len_base = 1.0f + nz * nz;
        const float uv_v = static_cast<float>(iz) + _uv_offset_v;

        float sx = s_x0;
        float cx = c_x0;
        for (uint16_t ix = 0; ix < _verts_x; ++ix)
        {
          Vertex3D& v = verts[v_idx++];
          v.pos.y = row_y_base + sx * amp_x;

          const float nx = cx * nx_scale;
          const float inv_len = 1.0f / sqrtf(nx * nx + row_len_base);
          v.normal = {nx * inv_len, inv_len, nz * inv_len};
          v.uv = {static_cast<float>(ix) + _uv_offset_u, uv_v};

          const float next_sx = sx * cos_step + cx * sin_step;
          cx = cx * cos_step - sx * sin_step;
          sx = next_sx;
        }
      }
    }

#if ENGINE3D_DIAGNOSTICS_ENABLED
    if (diag)
      diag->timings.water_us += diagnostic3DMicros() - t_start;
#endif
  }

  void Water3D::render(Renderer3D& renderer) const
  {
    const Mesh3D& active = (_use_lod && _lod_mesh.isValid()) ? _lod_mesh : _mesh;
    if (active.isValid())
      renderer.submitMesh(active, _material, _identity_mat);
  }

  float Water3D::getWaveHeightAt(float world_x, float world_z) const
  {
    const float flow_phase_x = (_flow_velocity.x != 0.0f) ? (-_flow_velocity.x * 0.45f) : 1.0f;
    const float flow_phase_z = (_flow_velocity.z != 0.0f) ? (-_flow_velocity.z * 0.45f) : -WAVE_Z_TIME_RATIO;
    const float px = world_x * _wave_freq + _time * flow_phase_x;
    const float pz = world_z * _wave_freq * WAVE_Z_FREQ_RATIO + _time * flow_phase_z;
    return _water_level + sinf(px) * _wave_amp + cosf(pz) * _wave_amp * WAVE_Z_AMP_RATIO;
  }

  bool Water3D::isUnderwater(const Vec3& pos) const
  {
    if (!_mesh.isValid())
      return false;

    if (_is_waterfall)
    {
      if (pos.y > _wf_top_center.y || pos.y < _wf_top_center.y - _wf_height)
        return false;

      const Vec3 rel = pos - _wf_top_center;
      const float along_w = fabsf(rel.dot(_wf_right));
      const float along_f = fabsf(rel.dot(_wf_forward) - WATERFALL_LIP_ARC);
      return (along_w <= _wf_width * 0.5f) && (along_f <= 0.75f);
    }

    if (pos.x < _min_x || pos.x > _max_x || pos.z < _min_z || pos.z > _max_z)
      return false;

    return pos.y < getWaveHeightAt(pos.x, pos.z);
  }

  float Water3D::getWaterLevel() const
  {
    return _water_level;
  }

  bool Water3D::isValid() const
  {
    return _mesh.isValid();
  }
}  // namespace pixeler
