#include "Renderer3D.h"

#include <cmath>
#include <cstdlib>
#include <cstring>

#include "../terrain/Terrain3D.h"
#include "defines.h"
#include "driver/graphics/DisplayWrapper.h"
#include "graphics_config.h"

namespace pixeler
{
  static constexpr uint16_t TILE_SIZE{config3d::TILE_SIZE};
  static constexpr uint16_t TILE_PIXELS{TILE_SIZE * TILE_SIZE};
  static constexpr int32_t TEX_SPAN_LEN{1 << config3d::TEX_SPAN_SHIFT};
  static constexpr uint8_t TRI_FLAG_TRANSPARENCY{1u << 0};
  static constexpr uint8_t TRI_FLAG_TRANSLUCENT{1u << 1};
  static constexpr uint8_t TRI_FLAG_USE_FOG{1u << 2};
  static constexpr uint8_t TRI_FLAG_TEXTURED{1u << 3};
  static constexpr uint8_t TRI_FLAG_GOURAUD{1u << 4};
  static constexpr uint8_t TRI_FLAG_POW2_TEX{1u << 5};
  static constexpr uint8_t TRI_FLAG_LONG_LEFT{1u << 6};
  static constexpr float INV_SPAN_LUT[33]{
      0.0f, 1.0f, 0.5f, 1.0f / 3.0f, 0.25f, 0.2f, 1.0f / 6.0f, 1.0f / 7.0f,
      0.125f, 1.0f / 9.0f, 0.1f, 1.0f / 11.0f, 1.0f / 12.0f, 1.0f / 13.0f, 1.0f / 14.0f, 1.0f / 15.0f,
      0.0625f, 1.0f / 17.0f, 1.0f / 18.0f, 1.0f / 19.0f, 0.05f, 1.0f / 21.0f, 1.0f / 22.0f, 1.0f / 23.0f,
      1.0f / 24.0f, 0.04f, 1.0f / 26.0f, 1.0f / 27.0f, 1.0f / 28.0f, 1.0f / 29.0f, 1.0f / 30.0f, 1.0f / 31.0f,
      0.03125f};

  static void* allocInternalSram(size_t bytes)
  {
    void* ptr = heap_caps_malloc(bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (ptr)
      return ptr;

    return malloc(bytes);
  }

  static void* allocPoolBuffer(size_t bytes)
  {
    if (psramInit())
      return ps_malloc(bytes);

    return malloc(bytes);
  }

  static inline uint16_t scaleRGB565(uint16_t color, uint8_t intensity)
  {
    if (intensity >= 252)
      return color;

    const uint32_t r = ((color >> 11) * intensity) >> 8;
    const uint32_t g = (((color >> 5) & 0x3F) * intensity) >> 8;
    const uint32_t b = ((color & 0x1F) * intensity) >> 8;

    return static_cast<uint16_t>((r << 11) | (g << 5) | b);
  }

  static inline uint16_t scaleRGB565Fast(uint16_t color, uint32_t scale5)
  {
    uint32_t c = (static_cast<uint32_t>(color) | (static_cast<uint32_t>(color) << 16)) & 0x07E0F81Fu;
    c = ((c * scale5) >> 5) & 0x07E0F81Fu;
    return static_cast<uint16_t>(c | (c >> 16));
  }

  static inline uint16_t blend50RGB565(uint16_t dst, uint16_t src)
  {
    return static_cast<uint16_t>(((dst & 0xF7DEu) + (src & 0xF7DEu)) >> 1);
  }

  static inline uint16_t blendRGB565(uint16_t c1, uint16_t c2, uint8_t alpha)
  {
    if (alpha == 0)
      return c1;

    if (alpha == 255)
      return c2;

    const uint32_t inv = 255u - alpha;
    const uint32_t r = (((c1 >> 11) * inv) + ((c2 >> 11) * alpha)) >> 8;
    const uint32_t g = ((((c1 >> 5) & 0x3F) * inv) + (((c2 >> 5) & 0x3F) * alpha)) >> 8;
    const uint32_t b = (((c1 & 0x1F) * inv) + ((c2 & 0x1F) * alpha)) >> 8;

    return static_cast<uint16_t>((r << 11) | (g << 5) | b);
  }

  static inline uint16_t applyColoredLightRGB565(uint16_t base,
                                                 float base_int,
                                                 float col_r,
                                                 float col_g,
                                                 float col_b)
  {
    const float br = static_cast<float>((base >> 11) & 0x1Fu);
    const float bg = static_cast<float>((base >> 5) & 0x3Fu);
    const float bb = static_cast<float>(base & 0x1Fu);

    // Кольорове свічення додається лише від кольорових джерел, тому на межі радіусу (col -> 0) немає стрибка яскравості
    float r = br * (base_int + col_r) + col_r * 9.0f;
    float g = bg * (base_int + col_g) + col_g * 18.0f;
    float b = bb * (base_int + col_b) + col_b * 9.0f;

    if (r > 31.0f)
      r = 31.0f;
    if (g > 63.0f)
      g = 63.0f;
    if (b > 31.0f)
      b = 31.0f;

    return static_cast<uint16_t>((static_cast<uint32_t>(r) << 11) |
                                 (static_cast<uint32_t>(g) << 5) |
                                 static_cast<uint32_t>(b));
  }

  static inline int32_t fastFloor(float x)
  {
    const int32_t i = static_cast<int32_t>(x);
    return (x < static_cast<float>(i)) ? (i - 1) : i;
  }

  static inline int32_t fastCeil(float x)
  {
    const int32_t i = static_cast<int32_t>(x);
    return (x > static_cast<float>(i)) ? (i + 1) : i;
  }

  static bool isSphereInLightVolume(const PointLight3D& pl, const Vec3& center, float radius)
  {
    const Vec3 delta = center - pl.position;
    const float dist_sq = delta.lengthSq();
    const float sum = pl.radius + radius;
    if (dist_sq > sum * sum)
      return false;

    if (pl.spot_cos_outer > -0.99f && dist_sq > radius * radius)
    {
      const float proj = delta.dot(pl.direction);
      if (proj < -radius)
        return false;

      const float dist = sqrtf(dist_sq);
      if (proj < dist * pl.spot_cos_outer - radius)
        return false;
    }

    return true;
  }

#ifdef GRAPHICS_ENABLED
  Renderer3D::Renderer3D()
      : _VIEW_W{UI_WIDTH},
        _VIEW_H{UI_HEIGHT},
        _TILES_X{static_cast<uint16_t>((UI_WIDTH + TILE_SIZE - 1) / TILE_SIZE)},
        _TILES_Y{static_cast<uint16_t>((UI_HEIGHT + TILE_SIZE - 1) / TILE_SIZE)},
        _TILE_COUNT{static_cast<uint16_t>(_TILES_X * _TILES_Y)}
  {
  }
#else
  Renderer3D::Renderer3D()
      : _VIEW_W{32},
        _VIEW_H{32},
        _TILES_X{1},
        _TILES_Y{1},
        _TILE_COUNT{1}
  {
  }
#endif

  Renderer3D::~Renderer3D()
  {
    deinit();
  }

  bool Renderer3D::init(uint16_t max_triangles, uint16_t max_bin_entries)
  {
    deinit();

    const bool has_psram = psramInit();
    _max_tris = (max_triangles > 0) ? max_triangles : (has_psram ? config3d::DEFAULT_TRIS_PSRAM : config3d::DEFAULT_TRIS_SRAM);
    _max_bins = (max_bin_entries > 0) ? max_bin_entries : (has_psram ? config3d::DEFAULT_BINS_PSRAM : config3d::DEFAULT_BINS_SRAM);
    if (_max_bins > config3d::MAX_ALLOWED_BINS)
      _max_bins = config3d::MAX_ALLOWED_BINS;

    // Тайлові буфери гарантовано у швидкій внутрішній SRAM (~4 КБ)
    _tile_color_buf = static_cast<uint16_t*>(allocInternalSram(sizeof(uint16_t) * TILE_PIXELS));
    _tile_z_buf = static_cast<uint16_t*>(allocInternalSram(sizeof(uint16_t) * TILE_PIXELS));
    _tile_heads = static_cast<int16_t*>(allocInternalSram(sizeof(int16_t) * _TILE_COUNT));
    _tile_trans_heads = static_cast<int16_t*>(allocInternalSram(sizeof(int16_t) * _TILE_COUNT));

    // Великі пули — у PSRAM з fallback на SRAM
    _tri_pool = static_cast<ScreenTri*>(allocPoolBuffer(sizeof(ScreenTri) * _max_tris));
    _bin_pool = static_cast<BinEntry*>(allocPoolBuffer(sizeof(BinEntry) * _max_bins));
    _line_pool = static_cast<DebugLine*>(allocPoolBuffer(sizeof(DebugLine) * config3d::MAX_DEBUG_LINES));

    if (!_tile_color_buf || !_tile_z_buf || !_tile_heads || !_tile_trans_heads || !_tri_pool || !_bin_pool || !_line_pool)
    {
      log_e("Renderer3D: не вдалося виділити буфери рендерера");
      deinit();
      return false;
    }

    _is_initialized = true;
    return true;
  }

  void Renderer3D::deinit()
  {
    free(_tile_color_buf);
    free(_tile_z_buf);
    free(_tile_heads);
    free(_tile_trans_heads);
    free(_tri_pool);
    free(_bin_pool);
    free(_clip_cache);
    free(_color_cache);
    free(_line_pool);

    _tile_color_buf = nullptr;
    _tile_z_buf = nullptr;
    _tile_heads = nullptr;
    _tile_trans_heads = nullptr;
    _tri_pool = nullptr;
    _bin_pool = nullptr;
    _clip_cache = nullptr;
    _color_cache = nullptr;
    _line_pool = nullptr;

    _max_tris = 0;
    _max_bins = 0;
    _clip_cache_cap = 0;
    _tri_count = 0;
    _bin_count = 0;
    _line_count = 0;
    _is_initialized = false;
  }

  bool Renderer3D::ensureClipCache(uint16_t vertex_count)
  {
    if (vertex_count <= _clip_cache_cap)
      return true;

    Vec4* new_clip = static_cast<Vec4*>(allocPoolBuffer(sizeof(Vec4) * vertex_count));
    Vec3* new_col = static_cast<Vec3*>(allocPoolBuffer(sizeof(Vec3) * vertex_count));
    if (!new_clip || !new_col)
    {
      free(new_clip);
      free(new_col);
      return false;
    }

    free(_clip_cache);
    free(_color_cache);
    _clip_cache = new_clip;
    _color_cache = new_col;
    _clip_cache_cap = vertex_count;
    return true;
  }

  Vec3 Renderer3D::computeVertexLightRGB(const Vec3& local_pos,
                                         const Vec3& local_normal,
                                         const Material3D& mat,
                                         const Vec3& local_light_dir,
                                         const Mat4* model_for_point_lights) const
  {
    float ndotl = local_normal.dot(local_light_dir);
    if (mat.double_sided && ndotl < 0.0f)
      ndotl = -ndotl;
    if (ndotl < 0.0f)
      ndotl = 0.0f;

    float base_int = _light->ambient + _light->diffuse * ndotl;
    float col_add_r = 0.0f;
    float col_add_g = 0.0f;
    float col_add_b = 0.0f;

    if (model_for_point_lights && _mesh_pl_count > 0)
    {
#if ENGINE3D_DIAGNOSTICS_ENABLED
      const uint32_t t_pl = _diag ? diagnostic3DMicros() : 0;
      if (_diag)
        ++_diag->geometry.point_light_tris;
#endif
      if (_mesh_pl_local)
      {
        for (uint8_t k = 0; k < _mesh_pl_count; ++k)
        {
          const LocalPointLight& lpl = _mesh_local_pls[k];
          const Vec3 to_light = lpl.pos - local_pos;
          const float dist_sq = to_light.lengthSq();

          if (dist_sq >= lpl.radius_sq || dist_sq <= 1e-6f)
            continue;

          float raw_ndotl = local_normal.dot(to_light);
          if (mat.double_sided && raw_ndotl < 0.0f)
            raw_ndotl = -raw_ndotl;

          if (raw_ndotl <= 0.0f)
            continue;

          float spot_proj = 0.0f;
          if (lpl.spot_cos_outer > -0.99f)
          {
            spot_proj = -(to_light.dot(lpl.dir));
            if (lpl.spot_cos_outer >= 0.0f && (spot_proj <= 0.0f || spot_proj * spot_proj <= dist_sq * lpl.spot_cos_outer_sq))
              continue;
          }

          const float dist = sqrtf(dist_sq);
          const float inv_dist = 1.0f / dist;
          const float lin_atten = 1.0f - (dist * lpl.inv_radius);
          float atten = lin_atten * lin_atten;

          if (lpl.spot_cos_outer > -0.99f)
          {
            const float spot_dot = spot_proj * inv_dist;
            if (spot_dot <= lpl.spot_cos_outer)
              continue;

            float spot_factor = (spot_dot - lpl.spot_cos_outer) * lpl.spot_inv_range;
            if (spot_factor > 1.0f)
              spot_factor = 1.0f;

            atten *= spot_factor;
          }

          if (lpl.cast_shadows && (_shadow_caster_count > 0 || _shadow_terrain))
          {
            const uint8_t pl_idx = _mesh_pl_indices[k];
            const PointLight3D& pl = _light->point_lights[pl_idx];
            const Vec3 world_pos = model_for_point_lights->transformPoint(local_pos);
            if (isPointOccluded(pl_idx, pl.position, world_pos, _cur_mesh_owner_id, pl.ignore_owner_id))
              continue;
          }

          const float p_ndotl = raw_ndotl * inv_dist;
          const float soft_ndotl = 0.35f + 0.65f * p_ndotl;
          const float contrib = lpl.intensity * soft_ndotl * atten;

          if (lpl.is_white)
          {
            base_int += contrib;
          }
          else
          {
            col_add_r += contrib * lpl.r;
            col_add_g += contrib * lpl.g;
            col_add_b += contrib * lpl.b;
          }
        }
      }
      else
      {
        const Vec3 world_pos = model_for_point_lights->transformPoint(local_pos);
        const float* m = model_for_point_lights->m;
        const float sx_sq = m[0] * m[0] + m[1] * m[1] + m[2] * m[2];
        const float sy_sq = m[4] * m[4] + m[5] * m[5] + m[6] * m[6];
        const float sz_sq = m[8] * m[8] + m[9] * m[9] + m[10] * m[10];
        const Vec3 inv_s_n{
            sx_sq > 1e-8f ? (local_normal.x / sx_sq) : local_normal.x,
            sy_sq > 1e-8f ? (local_normal.y / sy_sq) : local_normal.y,
            sz_sq > 1e-8f ? (local_normal.z / sz_sq) : local_normal.z};
        const Vec3 world_normal = model_for_point_lights->transformDir(inv_s_n).normalized();

        for (uint8_t k = 0; k < _mesh_pl_count; ++k)
        {
          const uint8_t pl_idx = _mesh_pl_indices[k];
          const PointLight3D& pl = _light->point_lights[pl_idx];
          const Vec3 to_light = pl.position - world_pos;
          const float dist_sq = to_light.lengthSq();
          const float r_sq = pl.radius * pl.radius;

          if (dist_sq >= r_sq || dist_sq <= 1e-6f)
            continue;

          float raw_ndotl = world_normal.dot(to_light);
          if (mat.double_sided && raw_ndotl < 0.0f)
            raw_ndotl = -raw_ndotl;

          if (raw_ndotl <= 0.0f)
            continue;

          float spot_proj = 0.0f;
          if (pl.spot_cos_outer > -0.99f)
          {
            spot_proj = -(to_light.dot(pl.direction));
            if (pl.spot_cos_outer >= 0.0f && (spot_proj <= 0.0f || spot_proj * spot_proj <= dist_sq * pl.spot_cos_outer * pl.spot_cos_outer))
              continue;
          }

          const float dist = sqrtf(dist_sq);
          const float inv_dist = 1.0f / dist;
          const float lin_atten = 1.0f - (dist / pl.radius);
          float atten = lin_atten * lin_atten;

          if (pl.spot_cos_outer > -0.99f)
          {
            const float spot_dot = spot_proj * inv_dist;
            if (spot_dot <= pl.spot_cos_outer)
              continue;

            float spot_factor = (spot_dot - pl.spot_cos_outer) * pl.spot_inv_range;
            if (spot_factor > 1.0f)
              spot_factor = 1.0f;

            atten *= spot_factor;
          }

          if (pl.cast_shadows && (_shadow_caster_count > 0 || _shadow_terrain) &&
              isPointOccluded(pl_idx, pl.position, world_pos, _cur_mesh_owner_id, pl.ignore_owner_id))
            continue;

          const float p_ndotl = raw_ndotl * inv_dist;
          const float soft_ndotl = 0.35f + 0.65f * p_ndotl;
          const float contrib = pl.intensity * soft_ndotl * atten;

          if (pl.color != COLOR_WHITE)
          {
            col_add_r += contrib * (static_cast<float>((pl.color >> 11) & 0x1Fu) * (1.0f / 31.0f));
            col_add_g += contrib * (static_cast<float>((pl.color >> 5) & 0x3Fu) * (1.0f / 63.0f));
            col_add_b += contrib * (static_cast<float>(pl.color & 0x1Fu) * (1.0f / 31.0f));
          }
          else
          {
            base_int += contrib;
          }
        }
      }
#if ENGINE3D_DIAGNOSTICS_ENABLED
      if (_diag)
        _diag->timings.point_light_us += diagnostic3DMicros() - t_pl;
#endif
    }

    if (base_int > 1.0f)
      base_int = 1.0f;

    const float br = static_cast<float>((mat.color >> 11) & 0x1Fu);
    const float bg = static_cast<float>((mat.color >> 5) & 0x3Fu);
    const float bb = static_cast<float>(mat.color & 0x1Fu);

    float r = br * (base_int + col_add_r) + col_add_r * 9.0f;
    float g = bg * (base_int + col_add_g) + col_add_g * 18.0f;
    float b = bb * (base_int + col_add_b) + col_add_b * 9.0f;

    if (r > 31.0f)
      r = 31.0f;
    if (g > 63.0f)
      g = 63.0f;
    if (b > 31.0f)
      b = 31.0f;

    return {r, g, b};
  }

  Vec3 Renderer3D::getOrComputeVertColor(uint16_t vert_idx,
                                         const Vertex3D* verts,
                                         bool use_cache,
                                         const Material3D& mat,
                                         const Vec3& local_light_dir,
                                         const Mat4* model_for_point_lights)
  {
    if (use_cache && _color_cache[vert_idx].x >= 0.0f)
      return _color_cache[vert_idx];

    const Vec3 col = computeVertexLightRGB(verts[vert_idx].pos, verts[vert_idx].normal, mat, local_light_dir, model_for_point_lights);
    if (use_cache)
      _color_cache[vert_idx] = col;

    return col;
  }

  void Renderer3D::beginFrame(const Camera3D& camera, const Light3D& light)
  {
    if (!_is_initialized && !init())
      return;

    _camera = &camera;
    _light = &light;

    _near_z = camera.getNearZ();
    _z_scale = _near_z * 65535.0f;
    _light_to_sun = (-light.direction).normalized();

    _active_pl_count = 0;
    _has_shadow_lights = false;
    _shadow_caster_count = 0;
    _shadow_terrain = nullptr;
    for (uint8_t i = 0; i < config3d::MAX_POINT_LIGHTS; ++i)
    {
      const PointLight3D& pl = light.point_lights[i];
      if (pl.enabled && pl.radius > 0.01f && pl.intensity > 0.0f)
      {
        ++_active_pl_count;
        if (pl.cast_shadows)
          _has_shadow_lights = true;
      }
    }
#if ENGINE3D_DIAGNOSTICS_ENABLED
    if (_diag)
      _diag->geometry.point_lights_active += _active_pl_count;
#endif

    // Попередньо обчислюємо параметри туману в цілочисельному просторі Z-буфера (0 float у циклі пікселів)
    if (light.enable_fog && light.fog_end > light.fog_start && light.fog_start > 0.01f)
    {
      const float z_start_f = fminf((1.0f / light.fog_start) * _z_scale, 65535.0f);
      const float z_end_f = fminf((1.0f / light.fog_end) * _z_scale, 65535.0f);
      _fog_z_start_u16 = static_cast<uint16_t>(z_start_f);
      const uint16_t z_end_u16 = static_cast<uint16_t>(z_end_f);

      if (_fog_z_start_u16 > z_end_u16)
        _fog_z_scale_fp = (255u << 16) / static_cast<uint32_t>(_fog_z_start_u16 - z_end_u16);
      else
        _fog_z_scale_fp = 0;
    }
    else
    {
      _fog_z_start_u16 = 0;
      _fog_z_scale_fp = 0;
    }

    _tri_count = 0;
    _bin_count = 0;
    _line_count = 0;

    for (uint16_t i = 0; i < _TILE_COUNT; ++i)
    {
      _tile_heads[i] = -1;
      _tile_trans_heads[i] = -1;
    }
  }

  bool Renderer3D::hasShadowCastingLights() const
  {
    return _has_shadow_lights;
  }

  void Renderer3D::addShadowBox(const AABB& world_box, uint32_t owner_id)
  {
    if (!_has_shadow_lights || !_light || _shadow_caster_count >= config3d::MAX_SHADOW_CASTERS)
      return;

    const Vec3 center = world_box.getCenter();
    const Vec3 half = world_box.getExtents() * 0.5f;
    // Злегка звужуємо тіньове ядро AABB, щоб обертові фігури не кидали надто широку тінь, але стіни й платформи не пропускали світло по краях
    const Vec3 core_half{half.x * 0.88f, half.y * 0.95f, half.z * 0.88f};
    const float rad = core_half.length();

    uint8_t light_mask = 0;
    for (uint8_t i = 0; i < config3d::MAX_POINT_LIGHTS; ++i)
    {
      const PointLight3D& pl = _light->point_lights[i];
      if (!pl.enabled || !pl.cast_shadows || pl.radius <= 0.01f)
        continue;

      if (pl.ignore_owner_id != 0 && pl.ignore_owner_id == owner_id)
        continue;

      if (isSphereInLightVolume(pl, center, rad))
        light_mask |= static_cast<uint8_t>(1u << i);
    }

    if (light_mask == 0)
      return;

    ShadowCaster& sc = _shadow_casters[_shadow_caster_count++];
    sc.box = {center - core_half, center + core_half};
    sc.center = center;
    sc.radius = rad;
    sc.radius_sq = rad * rad;
    sc.owner_id = owner_id;
    sc.light_mask = light_mask;
    sc.is_sphere = false;
  }

  void Renderer3D::addShadowSphere(const Vec3& center, float radius, uint32_t owner_id)
  {
    if (!_has_shadow_lights || !_light || radius <= 0.01f || _shadow_caster_count >= config3d::MAX_SHADOW_CASTERS)
      return;

    // Пріоритет світла на дотичних променях по силуету сфери
    const float core_r = radius * 0.82f;

    uint8_t light_mask = 0;
    for (uint8_t i = 0; i < config3d::MAX_POINT_LIGHTS; ++i)
    {
      const PointLight3D& pl = _light->point_lights[i];
      if (!pl.enabled || !pl.cast_shadows || pl.radius <= 0.01f)
        continue;

      if (pl.ignore_owner_id != 0 && pl.ignore_owner_id == owner_id)
        continue;

      if (isSphereInLightVolume(pl, center, core_r))
        light_mask |= static_cast<uint8_t>(1u << i);
    }

    if (light_mask == 0)
      return;

    ShadowCaster& sc = _shadow_casters[_shadow_caster_count++];
    sc.center = center;
    sc.radius = core_r;
    sc.radius_sq = core_r * core_r;
    sc.owner_id = owner_id;
    sc.light_mask = light_mask;
    sc.is_sphere = true;
  }

  void Renderer3D::setShadowTerrain(const Terrain3D* terrain)
  {
    _shadow_terrain = terrain;
  }

  bool Renderer3D::isPointOccluded(uint8_t light_idx, const Vec3& light_pos, const Vec3& target_pos, uint32_t target_owner_id, uint32_t light_owner_id) const
  {
    if (_shadow_caster_count == 0 && !_shadow_terrain)
      return false;

    const Vec3 delta = target_pos - light_pos;
    const float dist_sq = delta.lengthSq();
    if (dist_sq <= 0.01f)
      return false;

    const float dist = sqrtf(dist_sq);
    const float max_t = dist - 0.08f;
    if (max_t <= 0.04f)
      return false;

    const Vec3 ray_dir = delta * (1.0f / dist);
    const uint8_t light_bit = static_cast<uint8_t>(1u << light_idx);

    for (uint8_t i = 0; i < _shadow_caster_count; ++i)
    {
      const ShadowCaster& sc = _shadow_casters[i];
      if ((sc.light_mask & light_bit) == 0)
        continue;

      if ((target_owner_id != 0 && sc.owner_id == target_owner_id) ||
          (light_owner_id != 0 && sc.owner_id == light_owner_id))
        continue;

      // Швидке сферичне відсікання променя до перевірки AABB (відкидає об'єкти позаду світла та далі цілі)
      const Vec3 oc = sc.center - light_pos;
      const float proj = oc.dot(ray_dir);
      if (proj <= -sc.radius || proj >= max_t + sc.radius)
        continue;

      const float d2 = oc.lengthSq() - proj * proj;
      if (d2 > sc.radius_sq)
        continue;

      if (sc.is_sphere)
      {
        const float thc = sqrtf(sc.radius_sq - d2);
        const float t0 = proj - thc;
        const float t1 = proj + thc;
        if (t0 < max_t && t1 > 0.02f)
          return true;
      }
      else
      {
        float t_hit = 0.0f;
        if (sc.box.intersectsRay(light_pos, ray_dir, max_t, t_hit))
          return true;
      }
    }

    // Швидкий heightmap ray-march у координатах сітки з фіксованим світовим кроком, щоб пагорби й береги не просвічувалися
    if (_shadow_terrain && _shadow_terrain->isRayOccluded(light_pos, delta, dist))
      return true;

    return false;
  }

  void Renderer3D::submitMesh(const Mesh3D& mesh, const Material3D& material, const Mat4& model_matrix, uint32_t owner_id)
  {
    if (!_is_initialized || !_camera || !_light || !mesh.isValid())
      return;

    _cur_mesh_owner_id = owner_id;

    // Швидке відсікання об'єкта за дальністю та малим екранним розміром (без sqrtf)
    const Vec3 world_center = model_matrix.transformPoint(mesh.getLocalBounds().getCenter());
    const float sx_sq = model_matrix.m[0] * model_matrix.m[0] + model_matrix.m[1] * model_matrix.m[1] + model_matrix.m[2] * model_matrix.m[2];
    const float sy_sq = model_matrix.m[4] * model_matrix.m[4] + model_matrix.m[5] * model_matrix.m[5] + model_matrix.m[6] * model_matrix.m[6];
    const float sz_sq = model_matrix.m[8] * model_matrix.m[8] + model_matrix.m[9] * model_matrix.m[9] + model_matrix.m[10] * model_matrix.m[10];
    const float max_scale = sqrtf(fmaxf(sx_sq, fmaxf(sy_sq, sz_sq)));
    const float world_radius = mesh.getBoundingRadius() * max_scale;

    const float dist_sq = world_center.distSq(_camera->getPosition());

    if (_lod.max_draw_distance > 0.0f)
    {
      const float max_d = _lod.max_draw_distance + world_radius;
      if (dist_sq > max_d * max_d)
      {
#if ENGINE3D_DIAGNOSTICS_ENABLED
        if (_diag)
          ++_diag->geometry.meshes_distance_culled;
#endif
        return;
      }
    }

    if (_small_cull_ratio_sq > 0.0f)
    {
      const float rad_sq = world_radius * world_radius;
      if (dist_sq > rad_sq && rad_sq < dist_sq * _small_cull_ratio_sq)
      {
#if ENGINE3D_DIAGNOSTICS_ENABLED
        if (_diag)
          ++_diag->geometry.meshes_distance_culled;
#endif
        return;
      }
    }

    // Швидке відсікання об'єкта за щільною охоплюючою сферою
    if (!_camera->isSphereInFrustum(world_center, world_radius))
    {
#if ENGINE3D_DIAGNOSTICS_ENABLED
      if (_diag)
        ++_diag->geometry.meshes_frustum_culled;
#endif
      return;
    }

    // Консервативне відсікання об'єктів та чанків, повністю схованих за пагорбами рельєфу відносно камери
    if (_shadow_terrain)
    {
      const float min_occl_dist = world_radius * 2.5f + 6.0f;
      if (dist_sq > min_occl_dist * min_occl_dist)
      {
        const Vec3 cam_pos = _camera->getPosition();
        const Vec3 top_center{world_center.x, world_center.y + world_radius + 0.35f, world_center.z};

        auto isBlockedByTerrain = [&](const Vec3& target) -> bool
        {
          const Vec3 delta = target - cam_pos;
          const float d = delta.length();
          return _shadow_terrain->isRayOccluded(cam_pos, delta, d, 0.30f);
        };

        if (isBlockedByTerrain(top_center))
        {
          const Vec3 side_off = _camera->getRight() * (world_radius * 0.85f);
          if (isBlockedByTerrain(top_center - side_off) && isBlockedByTerrain(top_center + side_off))
          {
#if ENGINE3D_DIAGNOSTICS_ENABLED
            if (_diag)
              ++_diag->geometry.meshes_occluded;
#endif
            return;
          }
        }
      }
    }

    // Спрощення матеріалу на дальній відстані (Texture/Gouraud LOD) або глобальний wireframe
    Material3D active_mat = material;
    if (_force_wireframe)
    {
      active_mat.mode = RENDER_WIREFRAME;
      active_mat.texture = nullptr;
    }
    else if (_tex_lod_dist_sq > 0.0f && dist_sq > _tex_lod_dist_sq)
    {
      if (active_mat.mode == RENDER_TEXTURED_FLAT || active_mat.mode == RENDER_TEXTURED_UNLIT)
      {
        active_mat.mode = (active_mat.mode == RENDER_TEXTURED_FLAT) ? RENDER_FLAT_SHADED : RENDER_UNLIT_COLOR;
        active_mat.texture = nullptr;
#if ENGINE3D_DIAGNOSTICS_ENABLED
        if (_diag)
          ++_diag->geometry.meshes_lod_downgraded;
#endif
      }
      else if (active_mat.mode == RENDER_GOURAUD_SHADED)
      {
        active_mat.mode = RENDER_FLAT_SHADED;
#if ENGINE3D_DIAGNOSTICS_ENABLED
        if (_diag)
          ++_diag->geometry.meshes_lod_downgraded;
#endif
      }
    }

#if ENGINE3D_DIAGNOSTICS_ENABLED
    const uint16_t tris_before = _tri_count;
    const uint16_t bins_before = _bin_count;
#endif

#if ENGINE3D_DIAGNOSTICS_ENABLED
    if (_diag)
    {
      ++_diag->geometry.meshes_submitted;
      _diag->geometry.tris_input += mesh.getTriangleCount();
    }
#endif

    const uint16_t vert_count = mesh.getVertexCount();
    const uint16_t index_count = mesh.getIndexCount();
    const Vertex3D* verts = mesh.getVertices();
    const uint16_t* inds = mesh.getIndices();

    const Mat4 mvp = _camera->getViewProjMatrix() * model_matrix;

    // Кешуємо трансформацію кожної унікальної вершини (у 4-6 разів менше множень для сіток/сфер)
    const bool is_gouraud = (active_mat.mode == RENDER_GOURAUD_SHADED);
    const bool use_cache = ensureClipCache(vert_count);
    if (use_cache)
    {
      for (uint16_t v = 0; v < vert_count; ++v)
        _clip_cache[v] = mvp.transformToClip(verts[v].pos);

      if (is_gouraud)
      {
        for (uint16_t v = 0; v < vert_count; ++v)
          _color_cache[v].x = -1.0f;
      }
    }

    // Переводимо вектор сонця у локальний простір об'єкта один раз на меш (замість 3x матриць на трикутник)
    const bool needs_shading = (active_mat.mode == RENDER_FLAT_SHADED || active_mat.mode == RENDER_TEXTURED_FLAT || is_gouraud);
    Vec3 local_light_dir{};
    _mesh_pl_count = 0;
    if (needs_shading)
    {
      const float* m = model_matrix.m;
      const float inv_sx2 = sx_sq > 1e-8f ? (1.0f / sx_sq) : 1.0f;
      const float inv_sy2 = sy_sq > 1e-8f ? (1.0f / sy_sq) : 1.0f;
      const float inv_sz2 = sz_sq > 1e-8f ? (1.0f / sz_sq) : 1.0f;
      local_light_dir = Vec3{
          (m[0] * _light_to_sun.x + m[1] * _light_to_sun.y + m[2] * _light_to_sun.z) * inv_sx2,
          (m[4] * _light_to_sun.x + m[5] * _light_to_sun.y + m[6] * _light_to_sun.z) * inv_sy2,
          (m[8] * _light_to_sun.x + m[9] * _light_to_sun.y + m[10] * _light_to_sun.z) * inv_sz2}
                            .normalized();

      // Broad-phase перевірка точкових джерел світла проти охоплюючої сфери мешу
      _mesh_pl_local = false;
      if (_active_pl_count > 0)
      {
        const bool uniform_scale = (sx_sq > 1e-6f) &&
            (fabsf(sx_sq - sy_sq) < 1e-3f * sx_sq) &&
            (fabsf(sx_sq - sz_sq) < 1e-3f * sx_sq);
        const float inv_s2 = uniform_scale ? (1.0f / sx_sq) : 1.0f;
        const float inv_scale = uniform_scale ? (1.0f / max_scale) : 1.0f;
        const Vec3 col0{m[0], m[1], m[2]};
        const Vec3 col1{m[4], m[5], m[6]};
        const Vec3 col2{m[8], m[9], m[10]};
        const Vec3 trans{m[12], m[13], m[14]};

        for (uint8_t p = 0; p < config3d::MAX_POINT_LIGHTS; ++p)
        {
          const PointLight3D& pl = _light->point_lights[p];
          if (!pl.enabled || pl.radius <= 0.01f || pl.intensity <= 0.0f)
            continue;

          if (isSphereInLightVolume(pl, world_center, world_radius))
          {
            const uint8_t slot = _mesh_pl_count++;
            _mesh_pl_indices[slot] = p;

            if (uniform_scale)
            {
              const Vec3 d = pl.position - trans;
              const float local_r = pl.radius * inv_scale;
              LocalPointLight& lpl = _mesh_local_pls[slot];
              lpl.pos = {col0.dot(d) * inv_s2, col1.dot(d) * inv_s2, col2.dot(d) * inv_s2};
              lpl.dir = {col0.dot(pl.direction) * inv_scale, col1.dot(pl.direction) * inv_scale, col2.dot(pl.direction) * inv_scale};
              lpl.radius_sq = local_r * local_r;
              lpl.inv_radius = 1.0f / local_r;
              lpl.intensity = pl.intensity;
              lpl.spot_cos_outer = pl.spot_cos_outer;
              lpl.spot_cos_outer_sq = pl.spot_cos_outer * pl.spot_cos_outer;
              lpl.spot_inv_range = pl.spot_inv_range;
              lpl.is_white = (pl.color == COLOR_WHITE);
              lpl.cast_shadows = pl.cast_shadows;

              if (lpl.is_white)
              {
                lpl.r = 1.0f;
                lpl.g = 1.0f;
                lpl.b = 1.0f;
              }
              else
              {
                lpl.r = static_cast<float>((pl.color >> 11) & 0x1Fu) * (1.0f / 31.0f);
                lpl.g = static_cast<float>((pl.color >> 5) & 0x3Fu) * (1.0f / 63.0f);
                lpl.b = static_cast<float>(pl.color & 0x1Fu) * (1.0f / 31.0f);
              }
            }
          }
        }

        _mesh_pl_local = uniform_scale && (_mesh_pl_count > 0);
      }
    }

    const Mat4* pl_model_ptr = (_mesh_pl_count > 0) ? &model_matrix : nullptr;

    for (uint32_t i = 0; i + 2 < index_count; i += 3)
    {
      if (_tri_count >= _max_tris)
      {
#if ENGINE3D_DIAGNOSTICS_ENABLED
        if (_diag)
          ++_diag->geometry.tris_overflow;
#endif
        return;
      }

      const uint16_t i0 = inds[i];
      const uint16_t i1 = inds[i + 1];
      const uint16_t i2 = inds[i + 2];

      const Vec4 c0 = use_cache ? _clip_cache[i0] : mvp.transformToClip(verts[i0].pos);
      const Vec4 c1 = use_cache ? _clip_cache[i1] : mvp.transformToClip(verts[i1].pos);
      const Vec4 c2 = use_cache ? _clip_cache[i2] : mvp.transformToClip(verts[i2].pos);

      const bool in0 = c0.w >= _near_z;
      const bool in1 = c1.w >= _near_z;
      const bool in2 = c2.w >= _near_z;

      if (!in0 && !in1 && !in2)
      {
#if ENGINE3D_DIAGNOSTICS_ENABLED
        if (_diag)
          ++_diag->geometry.tris_near_culled;
#endif
        continue;
      }

      // Швидке відсікання у clip-space (коректне лише коли всі 3 вершини мають w > 0)
      if (in0 && in1 && in2)
      {
        if ((c0.x < -c0.w && c1.x < -c1.w && c2.x < -c2.w) ||
            (c0.x > c0.w && c1.x > c1.w && c2.x > c2.w) ||
            (c0.y < -c0.w && c1.y < -c1.w && c2.y < -c2.w) ||
            (c0.y > c0.w && c1.y > c1.w && c2.y > c2.w) ||
            (c0.z > c0.w && c1.z > c1.w && c2.z > c2.w))
        {
#if ENGINE3D_DIAGNOSTICS_ENABLED
          if (_diag)
            ++_diag->geometry.tris_screen_culled;
#endif
          continue;
        }

        // Відсікаємо зворотні грані у clip-space ДО обчислення Gouraud-освітлення та тіней
        if (is_gouraud && !active_mat.double_sided)
        {
          const float det = (c1.x * c0.w - c0.x * c1.w) * (c2.y * c0.w - c0.y * c2.w) -
              (c1.y * c0.w - c0.y * c1.w) * (c2.x * c0.w - c0.x * c2.w);
          if (det <= 0.0f)
          {
#if ENGINE3D_DIAGNOSTICS_ENABLED
            if (_diag)
              ++_diag->geometry.tris_backface_culled;
#endif
            continue;
          }
        }
      }

      if (is_gouraud)
      {
        const Vec3 col0 = getOrComputeVertColor(i0, verts, use_cache, active_mat, local_light_dir, pl_model_ptr);
        const Vec3 col1 = getOrComputeVertColor(i1, verts, use_cache, active_mat, local_light_dir, pl_model_ptr);
        const Vec3 col2 = getOrComputeVertColor(i2, verts, use_cache, active_mat, local_light_dir, pl_model_ptr);

        clipAndPushTriangle({c0, verts[i0].uv, col0},
                            {c1, verts[i1].uv, col1},
                            {c2, verts[i2].uv, col2},
                            active_mat,
                            verts[i0].pos,
                            verts[i1].pos,
                            verts[i2].pos,
                            local_light_dir,
                            pl_model_ptr,
                            false);
      }
      else
      {
        clipAndPushTriangle({c0, verts[i0].uv, {}},
                            {c1, verts[i1].uv, {}},
                            {c2, verts[i2].uv, {}},
                            active_mat,
                            verts[i0].pos,
                            verts[i1].pos,
                            verts[i2].pos,
                            local_light_dir,
                            pl_model_ptr,
                            needs_shading);
      }
    }

#if ENGINE3D_DIAGNOSTICS_ENABLED
    if (_highlight_heavy && !_highlight_heavy_suspended)
    {
      const uint16_t mesh_tris = _tri_count - tris_before;
      if (mesh_tris >= _heavy_min_tris)
      {
        const uint16_t mesh_bins = _bin_count - bins_before;
        if (mesh_bins >= _heavy_crit_bins)
          drawAABB3D(mesh.getLocalBounds().transformed(model_matrix), COLOR_RED);
        else if (mesh_bins >= _heavy_warn_bins)
          drawAABB3D(mesh.getLocalBounds().transformed(model_matrix), COLOR_YELLOW);
      }
    }
#endif
  }

  void Renderer3D::submitBillboard(const Vec3& world_pos, float width, float height, const Material3D& material)
  {
    if (!_is_initialized || !_camera || !_light || _tri_count + 2 > _max_tris)
      return;

    const float radius = 0.5f * sqrtf(width * width + height * height);
    const float bb_max_dist = (_lod.billboard_draw_distance > 0.0f) ? _lod.billboard_draw_distance : _lod.max_draw_distance;
    if (bb_max_dist > 0.0f)
    {
      const float max_d = bb_max_dist + radius;
      if (world_pos.distSq(_camera->getPosition()) > max_d * max_d)
      {
#if ENGINE3D_DIAGNOSTICS_ENABLED
        if (_diag)
          ++_diag->geometry.meshes_distance_culled;
#endif
        return;
      }
    }

    if (!_camera->isSphereInFrustum(world_pos, radius))
      return;

#if ENGINE3D_DIAGNOSTICS_ENABLED
    if (_diag)
    {
      ++_diag->geometry.billboards_submitted;
      _diag->geometry.tris_input += 2;
    }
#endif

    const Vec3 right = _camera->getRight() * (width * 0.5f);
    const Vec3 up = _camera->getUp() * (height * 0.5f);

    const Mat4& vp = _camera->getViewProjMatrix();
    const ClipVert bl{vp.transformToClip(world_pos - right - up), {0.0f, 1.0f}, {}};
    const ClipVert br{vp.transformToClip(world_pos + right - up), {1.0f, 1.0f}, {}};
    const ClipVert tr{vp.transformToClip(world_pos + right + up), {1.0f, 0.0f}, {}};
    const ClipVert tl{vp.transformToClip(world_pos - right + up), {0.0f, 0.0f}, {}};

    Material3D active_mat = material;
    if (_force_wireframe)
    {
      active_mat.mode = RENDER_WIREFRAME;
      active_mat.texture = nullptr;
    }

    uint8_t bb_shade = 255;
    if (active_mat.mode == RENDER_TEXTURED_FLAT || active_mat.mode == RENDER_FLAT_SHADED)
    {
      float intensity = _light->ambient + _light->diffuse * 0.5f;

      if (_active_pl_count > 0)
      {
        for (uint8_t p = 0; p < config3d::MAX_POINT_LIGHTS; ++p)
        {
          const PointLight3D& pl = _light->point_lights[p];
          if (!pl.enabled || pl.radius <= 0.01f || pl.intensity <= 0.0f)
            continue;

          const Vec3 from_light = world_pos - pl.position;
          const float dist_sq = from_light.lengthSq();
          const float r_sq = pl.radius * pl.radius;
          if (dist_sq < r_sq && dist_sq > 1e-6f)
          {
            const float dist = sqrtf(dist_sq);
            const float lin_atten = 1.0f - (dist / pl.radius);
            float atten = lin_atten * lin_atten;

            if (pl.spot_cos_outer > -0.99f)
            {
              const float spot_dot = from_light.dot(pl.direction) / dist;
              if (spot_dot <= pl.spot_cos_outer)
                continue;

              float spot_factor = (spot_dot - pl.spot_cos_outer) * pl.spot_inv_range;
              if (spot_factor > 1.0f)
                spot_factor = 1.0f;

              atten *= spot_factor;
            }

            if (pl.cast_shadows && isPointOccluded(p, pl.position, world_pos, 0, pl.ignore_owner_id))
              continue;

            intensity += pl.intensity * atten;
          }
        }
      }

      if (intensity > 1.0f)
        intensity = 1.0f;

      bb_shade = static_cast<uint8_t>(intensity * 255.0f);
    }

    if (bl.clip.w >= _near_z && br.clip.w >= _near_z && tr.clip.w >= _near_z && tl.clip.w >= _near_z)
    {
      pushClippedTriangle(bl, br, tr, active_mat, bb_shade, nullptr, nullptr, nullptr, nullptr, nullptr);
      if (_tri_count < _max_tris)
        pushClippedTriangle(bl, tr, tl, active_mat, bb_shade, nullptr, nullptr, nullptr, nullptr, nullptr);
    }
    else
    {
      const Vec3 zero{};
      clipAndPushTriangle(bl, br, tr, active_mat, zero, zero, zero, zero, nullptr, false, bb_shade);
      if (_tri_count < _max_tris)
        clipAndPushTriangle(bl, tr, tl, active_mat, zero, zero, zero, zero, nullptr, false, bb_shade);
    }
  }

  void Renderer3D::drawLine3D(const Vec3& a, const Vec3& b, uint16_t color)
  {
    if (!_is_initialized || !_camera || _line_count >= config3d::MAX_DEBUG_LINES)
      return;

    const Mat4& vp = _camera->getViewProjMatrix();
    Vec4 ca = vp.transformToClip(a);
    Vec4 cb = vp.transformToClip(b);

    const bool in_a = ca.w >= _near_z;
    const bool in_b = cb.w >= _near_z;
    if (!in_a && !in_b)
      return;

    if (in_a != in_b)
    {
      const float t = (_near_z - ca.w) / (cb.w - ca.w);
      const Vec4 clipped{
          ca.x + (cb.x - ca.x) * t,
          ca.y + (cb.y - ca.y) * t,
          ca.z + (cb.z - ca.z) * t,
          _near_z};

      if (!in_a)
        ca = clipped;
      else
        cb = clipped;
    }

    const float inv_wa = 1.0f / ca.w;
    const float inv_wb = 1.0f / cb.w;
    const float half_w = static_cast<float>(_VIEW_W) * 0.5f;
    const float half_h = static_cast<float>(_VIEW_H) * 0.5f;

    DebugLine& ln = _line_pool[_line_count++];
    ln.x0 = static_cast<int16_t>((ca.x * inv_wa + 1.0f) * half_w);
    ln.y0 = static_cast<int16_t>((1.0f - ca.y * inv_wa) * half_h);
    ln.x1 = static_cast<int16_t>((cb.x * inv_wb + 1.0f) * half_w);
    ln.y1 = static_cast<int16_t>((1.0f - cb.y * inv_wb) * half_h);
    ln.color = color;
  }

  void Renderer3D::drawAABB3D(const AABB& box, uint16_t color)
  {
    const Vec3 c[8] = {
        {box.min.x, box.min.y, box.min.z},
        {box.max.x, box.min.y, box.min.z},
        {box.max.x, box.max.y, box.min.z},
        {box.min.x, box.max.y, box.min.z},
        {box.min.x, box.min.y, box.max.z},
        {box.max.x, box.min.y, box.max.z},
        {box.max.x, box.max.y, box.max.z},
        {box.min.x, box.max.y, box.max.z}};

    drawLine3D(c[0], c[1], color);
    drawLine3D(c[1], c[2], color);
    drawLine3D(c[2], c[3], color);
    drawLine3D(c[3], c[0], color);

    drawLine3D(c[4], c[5], color);
    drawLine3D(c[5], c[6], color);
    drawLine3D(c[6], c[7], color);
    drawLine3D(c[7], c[4], color);

    drawLine3D(c[0], c[4], color);
    drawLine3D(c[1], c[5], color);
    drawLine3D(c[2], c[6], color);
    drawLine3D(c[3], c[7], color);
  }

  void Renderer3D::clipAndPushTriangle(const ClipVert& cv0,
                                       const ClipVert& cv1,
                                       const ClipVert& cv2,
                                       const Material3D& mat,
                                       const Vec3& local_v0,
                                       const Vec3& local_v1,
                                       const Vec3& local_v2,
                                       const Vec3& local_light_dir,
                                       const Mat4* model_for_point_lights,
                                       bool compute_shade,
                                       uint8_t precomputed_shade)
  {
    const bool in0 = cv0.clip.w >= _near_z;
    const bool in1 = cv1.clip.w >= _near_z;
    const bool in2 = cv2.clip.w >= _near_z;

    const Vec3* lv0 = compute_shade ? &local_v0 : nullptr;
    const Vec3* lv1 = compute_shade ? &local_v1 : nullptr;
    const Vec3* lv2 = compute_shade ? &local_v2 : nullptr;
    const Vec3* ldir = compute_shade ? &local_light_dir : nullptr;

    if (in0 && in1 && in2)
    {
      pushClippedTriangle(cv0, cv1, cv2, mat, precomputed_shade, lv0, lv1, lv2, ldir, model_for_point_lights);
      return;
    }

#if ENGINE3D_DIAGNOSTICS_ENABLED
    if (_diag)
      ++_diag->geometry.tris_near_clipped;
#endif

    const ClipVert poly_in[3] = {cv0, cv1, cv2};
    ClipVert poly_out[4];
    uint8_t out_cnt = 0;

    for (uint8_t e = 0; e < 3; ++e)
    {
      const ClipVert& cur = poly_in[e];
      const ClipVert& nxt = poly_in[(e + 1) % 3];
      const bool cur_in = cur.clip.w >= _near_z;
      const bool nxt_in = nxt.clip.w >= _near_z;

      if (cur_in)
        poly_out[out_cnt++] = cur;

      if (cur_in != nxt_in)
      {
        const float t = (_near_z - cur.clip.w) / (nxt.clip.w - cur.clip.w);
        ClipVert inter;
        inter.clip.x = cur.clip.x + (nxt.clip.x - cur.clip.x) * t;
        inter.clip.y = cur.clip.y + (nxt.clip.y - cur.clip.y) * t;
        inter.clip.z = cur.clip.z + (nxt.clip.z - cur.clip.z) * t;
        inter.clip.w = _near_z;
        inter.uv = Vec2::lerp(cur.uv, nxt.uv, t);
        inter.color = Vec3::lerp(cur.color, nxt.color, t);
        poly_out[out_cnt++] = inter;
      }
    }

    if (out_cnt >= 3)
      pushClippedTriangle(poly_out[0], poly_out[1], poly_out[2], mat, precomputed_shade, lv0, lv1, lv2, ldir, model_for_point_lights);

    if (out_cnt == 4 && _tri_count < _max_tris)
      pushClippedTriangle(poly_out[0], poly_out[2], poly_out[3], mat, precomputed_shade, lv0, lv1, lv2, ldir, model_for_point_lights);
  }

  void Renderer3D::pushClippedTriangle(const ClipVert& a,
                                       const ClipVert& b,
                                       const ClipVert& c,
                                       const Material3D& mat,
                                       uint8_t shade_u8,
                                       const Vec3* local_v0,
                                       const Vec3* local_v1,
                                       const Vec3* local_v2,
                                       const Vec3* local_light_dir,
                                       const Mat4* model_for_point_lights)
  {
    const float inv_w0 = 1.0f / a.clip.w;
    const float inv_w1 = 1.0f / b.clip.w;
    const float inv_w2 = 1.0f / c.clip.w;

    const float half_w = static_cast<float>(_VIEW_W) * 0.5f;
    const float half_h = static_cast<float>(_VIEW_H) * 0.5f;

    ScreenVert sv0{
        (a.clip.x * inv_w0 + 1.0f) * half_w,
        (1.0f - a.clip.y * inv_w0) * half_h,
        inv_w0,
        a.uv.x * inv_w0,
        a.uv.y * inv_w0,
        a.color};

    ScreenVert sv1{
        (b.clip.x * inv_w1 + 1.0f) * half_w,
        (1.0f - b.clip.y * inv_w1) * half_h,
        inv_w1,
        b.uv.x * inv_w1,
        b.uv.y * inv_w1,
        b.color};

    ScreenVert sv2{
        (c.clip.x * inv_w2 + 1.0f) * half_w,
        (1.0f - c.clip.y * inv_w2) * half_h,
        inv_w2,
        c.uv.x * inv_w2,
        c.uv.y * inv_w2,
        c.color};

    float area = (sv1.x - sv0.x) * (sv2.y - sv0.y) - (sv1.y - sv0.y) * (sv2.x - sv0.x);

    if (fabsf(area) < 0.25f)
      return;

    if (area > 0.0f)
    {
      if (!mat.double_sided)
      {
#if ENGINE3D_DIAGNOSTICS_ENABLED
        if (_diag)
          ++_diag->geometry.tris_backface_culled;
#endif
        return;
      }

      const ScreenVert tmp = sv1;
      sv1 = sv2;
      sv2 = tmp;
      area = -area;
    }

    const float min_x = fminf(sv0.x, fminf(sv1.x, sv2.x));
    const float max_x = fmaxf(sv0.x, fmaxf(sv1.x, sv2.x));
    const float min_y = fminf(sv0.y, fminf(sv1.y, sv2.y));
    const float max_y = fmaxf(sv0.y, fmaxf(sv1.y, sv2.y));

    if (max_x < 0.0f || min_x >= static_cast<float>(_VIEW_W) ||
        max_y < 0.0f || min_y >= static_cast<float>(_VIEW_H))
    {
#if ENGINE3D_DIAGNOSTICS_ENABLED
      if (_diag)
        ++_diag->geometry.tris_screen_culled;
#endif
      return;
    }

    // Сортуємо вершини за Y один раз на трикутник (замість повторного сортування в кожному тайлі)
    const ScreenVert* p0 = &sv0;
    const ScreenVert* p1 = &sv1;
    const ScreenVert* p2 = &sv2;

    if (p1->y < p0->y)
    {
      const ScreenVert* tmp = p0;
      p0 = p1;
      p1 = tmp;
    }
    if (p2->y < p1->y)
    {
      const ScreenVert* tmp = p1;
      p1 = p2;
      p2 = tmp;
    }
    if (p1->y < p0->y)
    {
      const ScreenVert* tmp = p0;
      p0 = p1;
      p1 = tmp;
    }

    const float dy_02 = p2->y - p0->y;
    if (mat.mode != RENDER_WIREFRAME)
    {
      if (dy_02 < 1e-5f || fastCeil(p0->y - 0.5f) > fastFloor(p2->y - 0.5f))
        return;
    }

    // Ліниве обчислення освітлення: лише для трикутників, що пройшли всі етапи відсікання!
    uint16_t final_color = mat.color;
    if (local_v0)
    {
      const Vec3 face_n = (*local_v1 - *local_v0).cross(*local_v2 - *local_v0).normalized();
      float ndotl = face_n.dot(*local_light_dir);

      if (mat.double_sided && ndotl < 0.0f)
        ndotl = -ndotl;

      if (ndotl < 0.0f)
        ndotl = 0.0f;

      const float sun_int = _light->ambient + _light->diffuse * ndotl;
      float base_int = sun_int;
      float intensity = sun_int;
      float col_add_r = 0.0f;
      float col_add_g = 0.0f;
      float col_add_b = 0.0f;
      bool has_colored_pl = false;

      // Внесок точкових джерел світла (лише для мешів, що потрапили в радіус активних джерел)
      if (model_for_point_lights && _mesh_pl_count > 0)
      {
#if ENGINE3D_DIAGNOSTICS_ENABLED
        const uint32_t t_pl = _diag ? diagnostic3DMicros() : 0;
        if (_diag)
          ++_diag->geometry.point_light_tris;
#endif
        const Vec3 local_center = (*local_v0 + *local_v1 + *local_v2) * (1.0f / 3.0f);

        if (_mesh_pl_local)
        {
          // Швидкий шлях у локальному просторі мешу (без трансформації матрицею та без sqrtf на нормаль)
          for (uint8_t k = 0; k < _mesh_pl_count; ++k)
          {
            const LocalPointLight& lpl = _mesh_local_pls[k];
            const Vec3 to_light = lpl.pos - local_center;
            const float dist_sq = to_light.lengthSq();

            if (dist_sq >= lpl.radius_sq || dist_sq <= 1e-6f)
              continue;

            float raw_ndotl = face_n.dot(to_light);
            if (mat.double_sided && raw_ndotl < 0.0f)
              raw_ndotl = -raw_ndotl;

            if (raw_ndotl <= 0.0f)
              continue;

            float spot_proj = 0.0f;
            if (lpl.spot_cos_outer > -0.99f)
            {
              spot_proj = -(to_light.dot(lpl.dir));
              if (lpl.spot_cos_outer >= 0.0f && (spot_proj <= 0.0f || spot_proj * spot_proj <= dist_sq * lpl.spot_cos_outer_sq))
                continue;
            }

            const float dist = sqrtf(dist_sq);
            const float inv_dist = 1.0f / dist;
            const float lin_atten = 1.0f - (dist * lpl.inv_radius);
            float atten = lin_atten * lin_atten;

            if (lpl.spot_cos_outer > -0.99f)
            {
              const float spot_dot = spot_proj * inv_dist;
              if (spot_dot <= lpl.spot_cos_outer)
                continue;

              float spot_factor = (spot_dot - lpl.spot_cos_outer) * lpl.spot_inv_range;
              if (spot_factor > 1.0f)
                spot_factor = 1.0f;

              atten *= spot_factor;
            }

            if (lpl.cast_shadows && (_shadow_caster_count > 0 || _shadow_terrain))
            {
              const uint8_t pl_idx = _mesh_pl_indices[k];
              const PointLight3D& pl = _light->point_lights[pl_idx];
              const Vec3 world_center = model_for_point_lights->transformPoint(local_center);
              if (isPointOccluded(pl_idx, pl.position, world_center, _cur_mesh_owner_id, pl.ignore_owner_id))
                continue;
            }

            const float p_ndotl = raw_ndotl * inv_dist;
            const float soft_ndotl = 0.35f + 0.65f * p_ndotl;
            const float contrib = lpl.intensity * soft_ndotl * atten;
            intensity += contrib;

            if (lpl.is_white)
            {
              base_int += contrib;
            }
            else
            {
              has_colored_pl = true;
              col_add_r += contrib * lpl.r;
              col_add_g += contrib * lpl.g;
              col_add_b += contrib * lpl.b;
            }
          }
        }
        else
        {
          // Запасний шлях у світовому просторі для мешів із нерівномірним масштабом
          const Vec3 world_center = model_for_point_lights->transformPoint(local_center);
          const float* m = model_for_point_lights->m;
          const float sx_sq = m[0] * m[0] + m[1] * m[1] + m[2] * m[2];
          const float sy_sq = m[4] * m[4] + m[5] * m[5] + m[6] * m[6];
          const float sz_sq = m[8] * m[8] + m[9] * m[9] + m[10] * m[10];
          const Vec3 inv_s_n{
              sx_sq > 1e-8f ? (face_n.x / sx_sq) : face_n.x,
              sy_sq > 1e-8f ? (face_n.y / sy_sq) : face_n.y,
              sz_sq > 1e-8f ? (face_n.z / sz_sq) : face_n.z};
          const Vec3 world_normal = model_for_point_lights->transformDir(inv_s_n).normalized();

          for (uint8_t k = 0; k < _mesh_pl_count; ++k)
          {
            const PointLight3D& pl = _light->point_lights[_mesh_pl_indices[k]];
            const Vec3 to_light = pl.position - world_center;
            const float dist_sq = to_light.lengthSq();
            const float r_sq = pl.radius * pl.radius;

            if (dist_sq >= r_sq || dist_sq <= 1e-6f)
              continue;

            float raw_ndotl = world_normal.dot(to_light);
            if (mat.double_sided && raw_ndotl < 0.0f)
              raw_ndotl = -raw_ndotl;

            if (raw_ndotl <= 0.0f)
              continue;

            float spot_proj = 0.0f;
            if (pl.spot_cos_outer > -0.99f)
            {
              spot_proj = -(to_light.dot(pl.direction));
              if (pl.spot_cos_outer >= 0.0f && (spot_proj <= 0.0f || spot_proj * spot_proj <= dist_sq * pl.spot_cos_outer * pl.spot_cos_outer))
                continue;
            }

            const float dist = sqrtf(dist_sq);
            const float inv_dist = 1.0f / dist;
            const float lin_atten = 1.0f - (dist / pl.radius);
            float atten = lin_atten * lin_atten;

            if (pl.spot_cos_outer > -0.99f)
            {
              const float spot_dot = spot_proj * inv_dist;
              if (spot_dot <= pl.spot_cos_outer)
                continue;

              float spot_factor = (spot_dot - pl.spot_cos_outer) * pl.spot_inv_range;
              if (spot_factor > 1.0f)
                spot_factor = 1.0f;

              atten *= spot_factor;
            }

            if (pl.cast_shadows && (_shadow_caster_count > 0 || _shadow_terrain) && isPointOccluded(_mesh_pl_indices[k], pl.position, world_center, _cur_mesh_owner_id, pl.ignore_owner_id))
              continue;

            const float p_ndotl = raw_ndotl * inv_dist;
            const float soft_ndotl = 0.35f + 0.65f * p_ndotl;
            const float contrib = pl.intensity * soft_ndotl * atten;
            intensity += contrib;

            if (pl.color != COLOR_WHITE)
            {
              has_colored_pl = true;
              col_add_r += contrib * (static_cast<float>((pl.color >> 11) & 0x1Fu) * (1.0f / 31.0f));
              col_add_g += contrib * (static_cast<float>((pl.color >> 5) & 0x3Fu) * (1.0f / 63.0f));
              col_add_b += contrib * (static_cast<float>(pl.color & 0x1Fu) * (1.0f / 31.0f));
            }
            else
            {
              base_int += contrib;
            }
          }
        }
#if ENGINE3D_DIAGNOSTICS_ENABLED
        if (_diag)
          _diag->timings.point_light_us += diagnostic3DMicros() - t_pl;
#endif
      }

      if (base_int > 1.0f)
        base_int = 1.0f;
      if (intensity > 1.0f)
        intensity = 1.0f;

      shade_u8 = static_cast<uint8_t>(intensity * 255.0f);

      if (mat.mode == RENDER_FLAT_SHADED)
      {
        if (has_colored_pl)
          final_color = applyColoredLightRGB565(mat.color, base_int, col_add_r, col_add_g, col_add_b);
        else
          final_color = scaleRGB565(mat.color, shade_u8);
      }
    }
    else if (mat.mode == RENDER_FLAT_SHADED)
    {
      final_color = scaleRGB565(mat.color, shade_u8);
    }

    const uint16_t tri_idx = _tri_count++;
#if ENGINE3D_DIAGNOSTICS_ENABLED
    if (_diag)
      ++_diag->geometry.tris_rendered;
#endif
    ScreenTri& tri = _tri_pool[tri_idx];
    tri.x0 = p0->x;
    tri.y0 = p0->y;
    tri.x1 = p1->x;
    tri.y1 = p1->y;
    tri.x2 = p2->x;
    tri.y2 = p2->y;
    tri.texture = mat.texture;
    tri.tex_w = mat.tex_w;
    tri.tex_h = mat.tex_h;
    const bool is_translucent = mat.is_translucent && (mat.mode != RENDER_WIREFRAME);
    uint8_t tri_flags = 0;
    if (mat.has_transparency)
      tri_flags |= TRI_FLAG_TRANSPARENCY;
    if (is_translucent)
      tri_flags |= TRI_FLAG_TRANSLUCENT;

    tri.shade_u8 = shade_u8;
    tri.mode = mat.mode;
    tri.color = final_color;

    if (mat.mode != RENDER_WIREFRAME)
    {
      // Попередній розрахунок нахилів ребер і градієнтів один раз на трикутник (замість кожного тайла)
      tri.dx_02 = (p2->x - p0->x) / dy_02;
      const float dy_01 = p1->y - p0->y;
      tri.dx_01 = (dy_01 > 1e-5f) ? ((p1->x - p0->x) / dy_01) : 0.0f;
      const float dy_12 = p2->y - p1->y;
      tri.dx_12 = (dy_12 > 1e-5f) ? ((p2->x - p1->x) / dy_12) : 0.0f;

      if ((p0->x + dy_01 * tri.dx_02) < p1->x)
        tri_flags |= TRI_FLAG_LONG_LEFT;

      const float inv_area = 1.0f / area;
      const float b0_dx = (sv1.y - sv2.y) * inv_area;
      const float b1_dx = (sv2.y - sv0.y) * inv_area;
      const float b2_dx = (sv0.y - sv1.y) * inv_area;

      const float b0_dy = (sv2.x - sv1.x) * inv_area;
      const float b1_dy = (sv0.x - sv2.x) * inv_area;
      const float b2_dy = (sv1.x - sv0.x) * inv_area;

      const float z0_v = fminf(sv0.inv_w * _z_scale, 65535.0f);
      const float z1_v = fminf(sv1.inv_w * _z_scale, 65535.0f);
      const float z2_v = fminf(sv2.inv_w * _z_scale, 65535.0f);

      tri.z0 = fminf(p0->inv_w * _z_scale, 65535.0f);
      tri.z_dx = b0_dx * z0_v + b1_dx * z1_v + b2_dx * z2_v;
      tri.z_dy = b0_dy * z0_v + b1_dy * z1_v + b2_dy * z2_v;
      tri.dz_dx_fp = static_cast<int32_t>(tri.z_dx * 16384.0f);

      const float min_tri_z = fminf(z0_v, fminf(z1_v, z2_v));
      const bool is_textured = (mat.mode == RENDER_TEXTURED_UNLIT || mat.mode == RENDER_TEXTURED_FLAT) &&
          mat.texture != nullptr && mat.tex_w > 0 && mat.tex_h > 0;
      if (is_textured)
        tri_flags |= TRI_FLAG_TEXTURED;

      if (mat.mode == RENDER_GOURAUD_SHADED)
      {
        // Для Gouraud туман змішуємо прямо в кольори вершин — він плавно інтерполюється по пікселях безкоштовно
        if (_fog_z_scale_fp > 0u && min_tri_z < static_cast<float>(_fog_z_start_u16))
        {
          const uint16_t fc = _light->fog_color;
          const float fr = static_cast<float>((fc >> 11) & 0x1Fu);
          const float fg = static_cast<float>((fc >> 5) & 0x3Fu);
          const float fb = static_cast<float>(fc & 0x1Fu);

          auto applyVertFog = [&](Vec3& vc, float zv)
          {
            const uint16_t zu = static_cast<uint16_t>(zv);
            if (zu < _fog_z_start_u16)
            {
              uint32_t a_u32 = (static_cast<uint32_t>(_fog_z_start_u16 - zu) * _fog_z_scale_fp) >> 16;
              if (a_u32 > 255u)
                a_u32 = 255u;

              const float af = static_cast<float>(a_u32) * (1.0f / 255.0f);
              vc.x += (fr - vc.x) * af;
              vc.y += (fg - vc.y) * af;
              vc.z += (fb - vc.z) * af;
            }
          };

          applyVertFog(sv0.color, z0_v);
          applyVertFog(sv1.color, z1_v);
          applyVertFog(sv2.color, z2_v);
        }

        auto packVertRGB565 = [](const Vec3& vc) -> uint16_t
        {
          const uint32_t r = static_cast<uint32_t>(vc.x + 0.5f);
          const uint32_t g = static_cast<uint32_t>(vc.y + 0.5f);
          const uint32_t b = static_cast<uint32_t>(vc.z + 0.5f);
          return static_cast<uint16_t>(((r > 31u ? 31u : r) << 11) |
                                       ((g > 63u ? 63u : g) << 5) |
                                       (b > 31u ? 31u : b));
        };

        const uint16_t c0_565 = packVertRGB565(sv0.color);
        const uint16_t c1_565 = packVertRGB565(sv1.color);
        const uint16_t c2_565 = packVertRGB565(sv2.color);

        // Якщо всі 3 вершини дають однаковий RGB565 — автоматично йдемо по швидкому flat-циклу!
        if (c0_565 == c1_565 && c0_565 == c2_565)
        {
          tri.color = c0_565;
        }
        else
        {
          auto clampGrad = [](float g) -> float
          {
            return (g > 64.0f) ? 64.0f : ((g < -64.0f) ? -64.0f : g);
          };

          tri_flags |= TRI_FLAG_GOURAUD;
          tri.gouraud.r0 = p0->color.x;
          tri.gouraud.r_dx = clampGrad(b0_dx * sv0.color.x + b1_dx * sv1.color.x + b2_dx * sv2.color.x);
          tri.gouraud.r_dy = b0_dy * sv0.color.x + b1_dy * sv1.color.x + b2_dy * sv2.color.x;

          tri.gouraud.g0 = p0->color.y;
          tri.gouraud.g_dx = clampGrad(b0_dx * sv0.color.y + b1_dx * sv1.color.y + b2_dx * sv2.color.y);
          tri.gouraud.g_dy = b0_dy * sv0.color.y + b1_dy * sv1.color.y + b2_dy * sv2.color.y;

          tri.gouraud.b0 = p0->color.z;
          tri.gouraud.b_dx = clampGrad(b0_dx * sv0.color.z + b1_dx * sv1.color.z + b2_dx * sv2.color.z);
          tri.gouraud.b_dy = b0_dy * sv0.color.z + b1_dy * sv1.color.z + b2_dy * sv2.color.z;
        }
      }
      else if (_fog_z_scale_fp > 0u && min_tri_z < static_cast<float>(_fog_z_start_u16))
      {
        if (!is_textured)
        {
          // Запікаємо туман у колір трикутника, якщо перепад альфи <= 12/255 (< 1 кроку 5-бітного каналу RGB565)
          const float max_tri_z = fmaxf(z0_v, fmaxf(z1_v, z2_v));
          const uint16_t z_far_u16 = static_cast<uint16_t>(min_tri_z);
          const uint16_t z_near_u16 = static_cast<uint16_t>(max_tri_z);

          uint32_t alpha_far = (static_cast<uint32_t>(_fog_z_start_u16 - z_far_u16) * _fog_z_scale_fp) >> 16;
          if (alpha_far > 255u)
            alpha_far = 255u;

          uint32_t alpha_near = 0u;
          if (z_near_u16 < _fog_z_start_u16)
          {
            alpha_near = (static_cast<uint32_t>(_fog_z_start_u16 - z_near_u16) * _fog_z_scale_fp) >> 16;
            if (alpha_near > 255u)
              alpha_near = 255u;
          }

          if (alpha_far - alpha_near <= 12u)
            tri.color = blendRGB565(tri.color, _light->fog_color, static_cast<uint8_t>((alpha_far + alpha_near) >> 1));
          else
            tri_flags |= TRI_FLAG_USE_FOG;
        }
        else
        {
          tri_flags |= TRI_FLAG_USE_FOG;
        }
      }

      if (is_textured)
      {
        tri.tex.inv_w0 = p0->inv_w;
        tri.tex.inv_w_dx = b0_dx * sv0.inv_w + b1_dx * sv1.inv_w + b2_dx * sv2.inv_w;
        tri.tex.inv_w_dy = b0_dy * sv0.inv_w + b1_dy * sv1.inv_w + b2_dy * sv2.inv_w;

        tri.tex.uow0 = p0->u_over_w;
        tri.tex.uow_dx = b0_dx * sv0.u_over_w + b1_dx * sv1.u_over_w + b2_dx * sv2.u_over_w;
        tri.tex.uow_dy = b0_dy * sv0.u_over_w + b1_dy * sv1.u_over_w + b2_dy * sv2.u_over_w;

        tri.tex.vow0 = p0->v_over_w;
        tri.tex.vow_dx = b0_dx * sv0.v_over_w + b1_dx * sv1.v_over_w + b2_dx * sv2.v_over_w;
        tri.tex.vow_dy = b0_dy * sv0.v_over_w + b1_dy * sv1.v_over_w + b2_dy * sv2.v_over_w;

        if (((mat.tex_w & (mat.tex_w - 1)) == 0) && ((mat.tex_h & (mat.tex_h - 1)) == 0))
          tri_flags |= TRI_FLAG_POW2_TEX;
      }
    }

    tri.flags = tri_flags;
    binTriangle(tri_idx, is_translucent, min_x, max_x, min_y, max_y);
  }

  void Renderer3D::binTriangle(uint16_t tri_idx, bool is_translucent, float min_x_f, float max_x_f, float min_y_f, float max_y_f)
  {
    const float max_w_f = static_cast<float>(_VIEW_W - 1);
    const float max_h_f = static_cast<float>(_VIEW_H - 1);

    const int32_t min_x = (min_x_f <= 0.0f) ? 0 : fastFloor(min_x_f);
    const int32_t max_x = (max_x_f >= max_w_f) ? (_VIEW_W - 1) : fastCeil(max_x_f);
    const int32_t min_y = (min_y_f <= 0.0f) ? 0 : fastFloor(min_y_f);
    const int32_t max_y = (max_y_f >= max_h_f) ? (_VIEW_H - 1) : fastCeil(max_y_f);

    const uint16_t tx0 = static_cast<uint16_t>(static_cast<uint32_t>(min_x) / TILE_SIZE);
    const uint16_t tx1 = static_cast<uint16_t>(static_cast<uint32_t>(max_x) / TILE_SIZE);
    const uint16_t ty0 = static_cast<uint16_t>(static_cast<uint32_t>(min_y) / TILE_SIZE);
    const uint16_t ty1 = static_cast<uint16_t>(static_cast<uint32_t>(max_y) / TILE_SIZE);
    int16_t* heads = is_translucent ? _tile_trans_heads : _tile_heads;

    for (uint16_t ty = ty0; ty <= ty1; ++ty)
    {
      const uint16_t row_off = ty * _TILES_X;

      for (uint16_t tx = tx0; tx <= tx1; ++tx)
      {
        if (_bin_count >= _max_bins)
        {
#if ENGINE3D_DIAGNOSTICS_ENABLED
          if (_diag)
            ++_diag->raster.bins_overflow;
#endif
          return;
        }

        const uint16_t tile_idx = row_off + tx;
        const int16_t entry_idx = static_cast<int16_t>(_bin_count++);
        _bin_pool[entry_idx].tri_idx = tri_idx;
        _bin_pool[entry_idx].next = heads[tile_idx];
        heads[tile_idx] = entry_idx;
      }
    }
  }

  void Renderer3D::endFrame()
  {
    if (!_is_initialized || !_light)
      return;

#if ENGINE3D_DIAGNOSTICS_ENABLED
    if (_diag)
    {
      _diag->raster.tiles_total += _TILE_COUNT;
      _diag->raster.bins_used += _bin_count;
    }
#endif

    const bool use_sky_gradient = _light->enable_sky_gradient && (_light->sky_top_color != _light->sky_bottom_color);
    const float inv_h = 1.0f / static_cast<float>(_VIEW_H);
    const uint32_t solid_sky_pair = (static_cast<uint32_t>(_light->sky_bottom_color) << 16) | _light->sky_bottom_color;
    uint32_t sky_row_pairs[TILE_SIZE];

    for (uint16_t ty = 0; ty < _TILES_Y; ++ty)
    {
      const int16_t tile_y = static_cast<int16_t>(ty * TILE_SIZE);
      const int16_t tile_h = static_cast<int16_t>((tile_y + TILE_SIZE > _VIEW_H) ? (_VIEW_H - tile_y) : TILE_SIZE);

      // Обчислюємо кольори градієнта неба один раз на рядок тайлів (замість кожного тайла)
      if (use_sky_gradient)
      {
        for (int16_t row = 0; row < tile_h; ++row)
        {
          const uint8_t alpha = static_cast<uint8_t>(static_cast<float>(tile_y + row) * inv_h * 255.0f);
          const uint16_t row_color = blendRGB565(_light->sky_top_color, _light->sky_bottom_color, alpha);
          sky_row_pairs[row] = (static_cast<uint32_t>(row_color) << 16) | row_color;
        }
      }
      else
      {
        for (int16_t row = 0; row < tile_h; ++row)
          sky_row_pairs[row] = solid_sky_pair;
      }

      for (uint16_t tx = 0; tx < _TILES_X; ++tx)
      {
        const int16_t tile_x = static_cast<int16_t>(tx * TILE_SIZE);
        const int16_t tile_w = static_cast<int16_t>((tile_x + TILE_SIZE > _VIEW_W) ? (_VIEW_W - tile_x) : TILE_SIZE);
        const uint16_t tile_idx = ty * _TILES_X + tx;
        int16_t bin_idx = _tile_heads[tile_idx];
        int16_t trans_idx = _tile_trans_heads[tile_idx];
        const bool has_geo = (bin_idx >= 0) || (trans_idx >= 0);

#if ENGINE3D_DIAGNOSTICS_ENABLED
        const uint32_t t_clear = _diag ? diagnostic3DMicros() : 0;
#endif
        clearTileBuffers(sky_row_pairs, tile_w, tile_h, has_geo);
#if ENGINE3D_DIAGNOSTICS_ENABLED
        if (_diag)
          _diag->timings.tile_clear_us += diagnostic3DMicros() - t_clear;
#endif

        if (has_geo)
        {
#if ENGINE3D_DIAGNOSTICS_ENABLED
          const uint32_t t_raster = _diag ? diagnostic3DMicros() : 0;
          if (_diag)
            ++_diag->raster.tiles_active;
#endif
          // 1. Спочатку всі непрозорі трикутники (заповнюють Z-буфер і фон)
          while (bin_idx >= 0)
          {
            const ScreenTri& tri = _tri_pool[_bin_pool[bin_idx].tri_idx];

            if (tri.mode == RENDER_WIREFRAME)
              rasterizeWireframeInTile(tri, tile_x, tile_y, tile_w, tile_h);
            else
              rasterizeTriangleInTile(tri, tile_x, tile_y, tile_w, tile_h);

            bin_idx = _bin_pool[bin_idx].next;
          }

          // 2. Потім напівпрозорі (вода, скло) — змішуються 50/50 із уже намальованим фоном
          while (trans_idx >= 0)
          {
            const ScreenTri& tri = _tri_pool[_bin_pool[trans_idx].tri_idx];
            rasterizeTriangleInTile(tri, tile_x, tile_y, tile_w, tile_h);
            trans_idx = _bin_pool[trans_idx].next;
          }
#if ENGINE3D_DIAGNOSTICS_ENABLED
          if (_diag)
            _diag->timings.raster_us += diagnostic3DMicros() - t_raster;
#endif
        }

#if ENGINE3D_DIAGNOSTICS_ENABLED
        const uint32_t t_blit = _diag ? diagnostic3DMicros() : 0;
#endif
        _display.drawBitmap(tile_x, tile_y, _tile_color_buf, tile_w, tile_h);
#if ENGINE3D_DIAGNOSTICS_ENABLED
        if (_diag)
          _diag->timings.blit_us += diagnostic3DMicros() - t_blit;
#endif
      }
    }

#if ENGINE3D_DIAGNOSTICS_ENABLED
    const uint32_t t_lines = (_diag && _line_count > 0) ? diagnostic3DMicros() : 0;
#endif
    for (uint16_t i = 0; i < _line_count; ++i)
    {
      const DebugLine& ln = _line_pool[i];
      _display.drawLine(ln.x0, ln.y0, ln.x1, ln.y1, ln.color);
    }
#if ENGINE3D_DIAGNOSTICS_ENABLED
    if (_diag && _line_count > 0)
      _diag->timings.blit_us += diagnostic3DMicros() - t_lines;
#endif
  }

  void Renderer3D::clearTileBuffers(const uint32_t* sky_row_pairs, int16_t tile_w, int16_t tile_h, bool clear_z)
  {
    const uint32_t pix_count = static_cast<uint32_t>(tile_w) * static_cast<uint32_t>(tile_h);
    if (clear_z)
      memset(_tile_z_buf, 0, pix_count * sizeof(uint16_t));

    if ((tile_w & 1) == 0)
    {
      const int16_t pairs_per_row = tile_w >> 1;
      uint32_t* dst32 = reinterpret_cast<uint32_t*>(_tile_color_buf);
      for (int16_t row = 0; row < tile_h; ++row)
      {
        const uint32_t row_pair = sky_row_pairs[row];
        for (int16_t p = 0; p < pairs_per_row; ++p)
          dst32[p] = row_pair;

        dst32 += pairs_per_row;
      }
    }
    else
    {
      uint16_t* dst = _tile_color_buf;
      for (int16_t row = 0; row < tile_h; ++row)
      {
        const uint16_t row_col = static_cast<uint16_t>(sky_row_pairs[row]);
        for (int16_t x = 0; x < tile_w; ++x)
          dst[x] = row_col;

        dst += tile_w;
      }
    }
  }

  ENGINE3D_IRAM_ATTR void Renderer3D::rasterizeTriangleInTile(const ScreenTri& tri, int16_t tile_x, int16_t tile_y, int16_t tile_w, int16_t tile_h)
  {
    const int32_t tile_max_x = tile_x + tile_w - 1;
    const int32_t tile_max_y = tile_y + tile_h - 1;

    int32_t y_start = fastCeil(tri.y0 - 0.5f);
    int32_t y_end = fastFloor(tri.y2 - 0.5f);

    if (y_start < tile_y)
      y_start = tile_y;
    if (y_end > tile_max_y)
      y_end = tile_max_y;

    if (y_start > y_end)
      return;

    const float x0 = tri.x0;
    const float y0 = tri.y0;
    const float y1 = tri.y1;
    const float dx_02 = tri.dx_02;
    const float dx_01 = tri.dx_01;
    const float dx_12 = tri.dx_12;
    const float z_dx = tri.z_dx;
    const float z_dy = tri.z_dy;
    const int32_t dz_dx_fp = tri.dz_dx_fp;
    const uint16_t fog_col = _light->fog_color;
    const uint8_t flags = tri.flags;
    const bool long_left = (flags & TRI_FLAG_LONG_LEFT) != 0;
    const bool is_textured = (flags & TRI_FLAG_TEXTURED) != 0;
    const bool is_translucent = (flags & TRI_FLAG_TRANSLUCENT) != 0;
    const bool use_fog = (flags & TRI_FLAG_USE_FOG) != 0;

    const int32_t y_switch = fastCeil(y1 - 0.5f);

    const float py_first = static_cast<float>(y_start) + 0.5f;
    const float dy_first = py_first - y0;
    float z_row_base = tri.z0 + dy_first * z_dy;

    const float xa0 = x0 + dy_first * dx_02;
    float xb0;
    float dxb0;
    if (y_start < y_switch)
    {
      xb0 = x0 + dy_first * dx_01;
      dxb0 = dx_01;
    }
    else
    {
      xb0 = tri.x1 + (py_first - y1) * dx_12;
      dxb0 = dx_12;
    }

    float xl = long_left ? xa0 : xb0;
    float xr = long_left ? xb0 : xa0;
    float dxl = long_left ? dx_02 : dxb0;
    float dxr = long_left ? dxb0 : dx_02;

    uint16_t* row_z = _tile_z_buf + static_cast<uint32_t>(y_start - tile_y) * static_cast<uint32_t>(tile_w);
    uint16_t* row_c = _tile_color_buf + static_cast<uint32_t>(y_start - tile_y) * static_cast<uint32_t>(tile_w);

    if (!is_textured)
    {
      if ((flags & TRI_FLAG_GOURAUD) != 0)
      {
        const float r_dx = tri.gouraud.r_dx;
        const float r_dy = tri.gouraud.r_dy;
        const float g_dx = tri.gouraud.g_dx;
        const float g_dy = tri.gouraud.g_dy;
        const float b_dx = tri.gouraud.b_dx;
        const float b_dy = tri.gouraud.b_dy;
        const int32_t dr_dx_fp = static_cast<int32_t>(r_dx * 65536.0f);
        const int32_t dg_dx_fp = static_cast<int32_t>(g_dx * 65536.0f);
        const int32_t db_dx_fp = static_cast<int32_t>(b_dx * 65536.0f);

        float r_row = tri.gouraud.r0 + dy_first * r_dy;
        float g_row = tri.gouraud.g0 + dy_first * g_dy;
        float b_row = tri.gouraud.b0 + dy_first * b_dy;

        for (int32_t y = y_start; y <= y_end; ++y, xl += dxl, xr += dxr, z_row_base += z_dy, r_row += r_dy, g_row += g_dy, b_row += b_dy, row_z += tile_w, row_c += tile_w)
        {
          if (y == y_switch) [[unlikely]]
          {
            const float xb_new = tri.x1 + (static_cast<float>(y) + 0.5f - y1) * dx_12;
            if (long_left)
            {
              xr = xb_new;
              dxr = dx_12;
            }
            else
            {
              xl = xb_new;
              dxl = dx_12;
            }
          }

          int32_t x_start = fastCeil(xl - 0.5f);
          int32_t x_end = fastFloor(xr - 0.5f);

          if (x_start < tile_x)
            x_start = tile_x;
          if (x_end > tile_max_x)
            x_end = tile_max_x;

          if (x_start > x_end)
            continue;

          const float dx_from_v0 = (static_cast<float>(x_start) + 0.5f) - x0;
          int32_t z_fp = static_cast<int32_t>((z_row_base + dx_from_v0 * z_dx) * 16384.0f);
          int32_t r_fp = static_cast<int32_t>((r_row + dx_from_v0 * r_dx) * 65536.0f) + 32768;
          int32_t g_fp = static_cast<int32_t>((g_row + dx_from_v0 * g_dx) * 65536.0f) + 32768;
          int32_t b_fp = static_cast<int32_t>((b_row + dx_from_v0 * b_dx) * 65536.0f) + 32768;

          const int32_t x_off = x_start - tile_x;
          uint16_t* z_ptr = row_z + x_off;
          uint16_t* c_ptr = row_c + x_off;
          const int32_t count = x_end - x_start + 1;
          const int32_t steps = count - 1;
          int32_t row_dr = dr_dx_fp;
          int32_t row_dg = dg_dx_fp;
          int32_t row_db = db_dx_fp;

          constexpr int32_t MAX_RB_FP{(31 << 16) | 0xFFFF};
          constexpr int32_t MAX_G_FP{(63 << 16) | 0xFFFF};

          if (static_cast<uint32_t>(r_fp) > static_cast<uint32_t>(MAX_RB_FP)) [[unlikely]]
            r_fp = (r_fp < 0) ? 0 : MAX_RB_FP;
          if (static_cast<uint32_t>(g_fp) > static_cast<uint32_t>(MAX_G_FP)) [[unlikely]]
            g_fp = (g_fp < 0) ? 0 : MAX_G_FP;
          if (static_cast<uint32_t>(b_fp) > static_cast<uint32_t>(MAX_RB_FP)) [[unlikely]]
            b_fp = (b_fp < 0) ? 0 : MAX_RB_FP;

          if (steps > 0)
          {
            const int32_t end_r = r_fp + row_dr * steps;
            if (static_cast<uint32_t>(end_r) > static_cast<uint32_t>(MAX_RB_FP)) [[unlikely]]
              row_dr = ((end_r < 0) ? -r_fp : (MAX_RB_FP - r_fp)) / steps;

            const int32_t end_g = g_fp + row_dg * steps;
            if (static_cast<uint32_t>(end_g) > static_cast<uint32_t>(MAX_G_FP)) [[unlikely]]
              row_dg = ((end_g < 0) ? -g_fp : (MAX_G_FP - g_fp)) / steps;

            const int32_t end_b = b_fp + row_db * steps;
            if (static_cast<uint32_t>(end_b) > static_cast<uint32_t>(MAX_RB_FP)) [[unlikely]]
              row_db = ((end_b < 0) ? -b_fp : (MAX_RB_FP - b_fp)) / steps;
          }

#if ENGINE3D_DIAGNOSTICS_ENABLED
          uint32_t row_passed = 0;
          if (_diag)
            _diag->raster.pixels_tested += static_cast<uint32_t>(count);
#endif
          if (!is_translucent)
          {
            for (int32_t n = count; n > 0; --n)
            {
              const int32_t z_i = z_fp >> 14;
              if (z_i > static_cast<int32_t>(*z_ptr))
              {
                *z_ptr = static_cast<uint16_t>(z_i);
                *c_ptr = static_cast<uint16_t>(((r_fp >> 5) & 0xF800) | ((g_fp >> 11) & 0x07E0) | (b_fp >> 16));
#if ENGINE3D_DIAGNOSTICS_ENABLED
                ++row_passed;
#endif
              }
              ++z_ptr;
              ++c_ptr;
              z_fp += dz_dx_fp;
              r_fp += row_dr;
              g_fp += row_dg;
              b_fp += row_db;
            }
          }
          else
          {
            for (int32_t n = count; n > 0; --n)
            {
              const int32_t z_i = z_fp >> 14;
              if (z_i > static_cast<int32_t>(*z_ptr))
              {
                *z_ptr = static_cast<uint16_t>(z_i);
                const uint16_t pix = static_cast<uint16_t>(((r_fp >> 5) & 0xF800) | ((g_fp >> 11) & 0x07E0) | (b_fp >> 16));
                *c_ptr = blend50RGB565(*c_ptr, pix);
#if ENGINE3D_DIAGNOSTICS_ENABLED
                ++row_passed;
#endif
              }
              ++z_ptr;
              ++c_ptr;
              z_fp += dz_dx_fp;
              r_fp += row_dr;
              g_fp += row_dg;
              b_fp += row_db;
            }
          }

#if ENGINE3D_DIAGNOSTICS_ENABLED
          if (_diag)
          {
            _diag->raster.pixels_z_passed += row_passed;
            if (is_translucent)
              _diag->raster.pixels_translucent += row_passed;
            else
              _diag->raster.pixels_flat += row_passed;
          }
#endif
        }

        return;
      }

      const uint16_t tri_col = tri.color;

      for (int32_t y = y_start; y <= y_end; ++y, xl += dxl, xr += dxr, z_row_base += z_dy, row_z += tile_w, row_c += tile_w)
      {
        if (y == y_switch) [[unlikely]]
        {
          const float xb_new = tri.x1 + (static_cast<float>(y) + 0.5f - y1) * dx_12;
          if (long_left)
          {
            xr = xb_new;
            dxr = dx_12;
          }
          else
          {
            xl = xb_new;
            dxl = dx_12;
          }
        }

        int32_t x_start = fastCeil(xl - 0.5f);
        int32_t x_end = fastFloor(xr - 0.5f);

        if (x_start < tile_x)
          x_start = tile_x;
        if (x_end > tile_max_x)
          x_end = tile_max_x;

        if (x_start > x_end)
          continue;

        const float dx_from_v0 = (static_cast<float>(x_start) + 0.5f) - x0;
        int32_t z_fp = static_cast<int32_t>((z_row_base + dx_from_v0 * z_dx) * 16384.0f);

        const int32_t x_off = x_start - tile_x;
        uint16_t* z_ptr = row_z + x_off;
        uint16_t* c_ptr = row_c + x_off;
        const int32_t count = x_end - x_start + 1;

#if ENGINE3D_DIAGNOSTICS_ENABLED
        uint32_t row_passed = 0;
        if (_diag)
          _diag->raster.pixels_tested += static_cast<uint32_t>(count);
#endif
        if (!use_fog)
        {
          if (!is_translucent)
          {
            for (int32_t n = count; n > 0; --n)
            {
              const int32_t z_i = z_fp >> 14;
              if (z_i > static_cast<int32_t>(*z_ptr))
              {
                *z_ptr = static_cast<uint16_t>(z_i);
                *c_ptr = tri_col;
#if ENGINE3D_DIAGNOSTICS_ENABLED
                ++row_passed;
#endif
              }
              ++z_ptr;
              ++c_ptr;
              z_fp += dz_dx_fp;
            }
          }
          else
          {
            for (int32_t n = count; n > 0; --n)
            {
              const int32_t z_i = z_fp >> 14;
              if (z_i > static_cast<int32_t>(*z_ptr))
              {
                *z_ptr = static_cast<uint16_t>(z_i);
                *c_ptr = blend50RGB565(*c_ptr, tri_col);
#if ENGINE3D_DIAGNOSTICS_ENABLED
                ++row_passed;
#endif
              }
              ++z_ptr;
              ++c_ptr;
              z_fp += dz_dx_fp;
            }
          }
        }
        else if (!is_translucent)
        {
          for (int32_t n = count; n > 0; --n)
          {
            const int32_t z_i = z_fp >> 14;
            if (z_i > static_cast<int32_t>(*z_ptr))
            {
              const uint16_t z_u16 = static_cast<uint16_t>(z_i);
              uint16_t pixel_color = tri_col;

              if (z_u16 < _fog_z_start_u16)
              {
                uint32_t alpha = (static_cast<uint32_t>(_fog_z_start_u16 - z_u16) * _fog_z_scale_fp) >> 16;
                if (alpha > 255u)
                  alpha = 255u;

                pixel_color = blendRGB565(pixel_color, fog_col, static_cast<uint8_t>(alpha));
              }

              *z_ptr = z_u16;
              *c_ptr = pixel_color;
#if ENGINE3D_DIAGNOSTICS_ENABLED
              ++row_passed;
#endif
            }
            ++z_ptr;
            ++c_ptr;
            z_fp += dz_dx_fp;
          }
        }
        else
        {
          for (int32_t n = count; n > 0; --n)
          {
            const int32_t z_i = z_fp >> 14;
            if (z_i > static_cast<int32_t>(*z_ptr))
            {
              const uint16_t z_u16 = static_cast<uint16_t>(z_i);
              uint16_t pixel_color = tri_col;

              if (z_u16 < _fog_z_start_u16)
              {
                uint32_t alpha = (static_cast<uint32_t>(_fog_z_start_u16 - z_u16) * _fog_z_scale_fp) >> 16;
                if (alpha > 255u)
                  alpha = 255u;

                pixel_color = blendRGB565(pixel_color, fog_col, static_cast<uint8_t>(alpha));
              }

              *z_ptr = z_u16;
              *c_ptr = blend50RGB565(*c_ptr, pixel_color);
#if ENGINE3D_DIAGNOSTICS_ENABLED
              ++row_passed;
#endif
            }
            ++z_ptr;
            ++c_ptr;
            z_fp += dz_dx_fp;
          }
        }

#if ENGINE3D_DIAGNOSTICS_ENABLED
        if (_diag)
        {
          _diag->raster.pixels_z_passed += row_passed;
          if (is_translucent)
            _diag->raster.pixels_translucent += row_passed;
          else
            _diag->raster.pixels_flat += row_passed;
        }
#endif
      }

      return;
    }

    // Текстурований scanline-шлях із 16.14 fixed-point Z та субдивізією перспективи (1 ділення на 8 пікселів)
    const float inv_w_dx = tri.tex.inv_w_dx;
    const float inv_w_dy = tri.tex.inv_w_dy;
    const float uow_dx = tri.tex.uow_dx;
    const float uow_dy = tri.tex.uow_dy;
    const float vow_dx = tri.tex.vow_dx;
    const float vow_dy = tri.tex.vow_dy;

    float inv_w_row = tri.tex.inv_w0 + dy_first * inv_w_dy;
    float uow_row = tri.tex.uow0 + dy_first * uow_dy;
    float vow_row = tri.tex.vow0 + dy_first * vow_dy;

    const bool shade_tex = (tri.mode == RENDER_TEXTURED_FLAT) && (tri.shade_u8 < 252);
    const uint32_t shade_scale5 = (static_cast<uint32_t>(tri.shade_u8) + 4u) >> 3;
    const bool pow2_tex = (flags & TRI_FLAG_POW2_TEX) != 0;
    const bool has_trans = (flags & TRI_FLAG_TRANSPARENCY) != 0;
    const uint16_t* tex_ptr = tri.texture;
    const int32_t tex_w = tri.tex_w;
    const int32_t tex_h = tri.tex_h;
    const int32_t tex_w_mask = tex_w - 1;
    const int32_t tex_h_mask = tex_h - 1;
    const float tex_w_f = static_cast<float>(tex_w);
    const float tex_h_f = static_cast<float>(tex_h);

    for (int32_t y = y_start; y <= y_end; ++y, xl += dxl, xr += dxr, z_row_base += z_dy, inv_w_row += inv_w_dy, uow_row += uow_dy, vow_row += vow_dy, row_z += tile_w, row_c += tile_w)
    {
      if (y == y_switch) [[unlikely]]
      {
        const float xb_new = tri.x1 + (static_cast<float>(y) + 0.5f - y1) * dx_12;
        if (long_left)
        {
          xr = xb_new;
          dxr = dx_12;
        }
        else
        {
          xl = xb_new;
          dxl = dx_12;
        }
      }

      int32_t x_start = fastCeil(xl - 0.5f);
      int32_t x_end = fastFloor(xr - 0.5f);

      if (x_start < tile_x)
        x_start = tile_x;
      if (x_end > tile_max_x)
        x_end = tile_max_x;

      if (x_start > x_end)
        continue;

      const float dx_from_v0 = (static_cast<float>(x_start) + 0.5f) - x0;
      int32_t z_fp = static_cast<int32_t>((z_row_base + dx_from_v0 * z_dx) * 16384.0f);

      float inv_w = inv_w_row + dx_from_v0 * inv_w_dx;
      float uow = uow_row + dx_from_v0 * uow_dx;
      float vow = vow_row + dx_from_v0 * vow_dx;

      const int32_t x_off = x_start - tile_x;
      uint16_t* z_ptr = row_z + x_off;
      uint16_t* c_ptr = row_c + x_off;
      int32_t remaining = x_end - x_start + 1;

#if ENGINE3D_DIAGNOSTICS_ENABLED
      uint32_t row_passed = 0;
      if (_diag)
        _diag->raster.pixels_tested += static_cast<uint32_t>(remaining);
#endif
      float w_cur = (inv_w > 1e-6f) ? (1.0f / inv_w) : 1.0f;
      float u_start = uow * w_cur * tex_w_f;
      float v_start = vow * w_cur * tex_h_f;

      while (remaining > 0)
      {
        const int32_t span = (remaining < TEX_SPAN_LEN) ? remaining : TEX_SPAN_LEN;
        int32_t u_fp = static_cast<int32_t>(u_start * 65536.0f);
        int32_t v_fp = static_cast<int32_t>(v_start * 65536.0f);
        int32_t du_fp = 0;
        int32_t dv_fp = 0;
        float next_inv_w = inv_w;
        float next_uow = uow;
        float next_vow = vow;
        float w_nxt = w_cur;
        float u_end = u_start;
        float v_end = v_start;

        if (span > 1)
        {
          const float span_f = static_cast<float>(span);
          next_inv_w = inv_w + inv_w_dx * span_f;
          next_uow = uow + uow_dx * span_f;
          next_vow = vow + vow_dx * span_f;
          w_nxt = (next_inv_w > 1e-6f) ? (1.0f / next_inv_w) : w_cur;
          u_end = next_uow * w_nxt * tex_w_f;
          v_end = next_vow * w_nxt * tex_h_f;

          const float inv_span = INV_SPAN_LUT[span];
          du_fp = static_cast<int32_t>((u_end - u_start) * inv_span * 65536.0f);
          dv_fp = static_cast<int32_t>((v_end - v_start) * inv_span * 65536.0f);
        }

        if (pow2_tex && !has_trans && !use_fog && !is_translucent)
        {
          if (!shade_tex)
          {
            for (int32_t s = span; s > 0; --s)
            {
              const int32_t z_i = z_fp >> 14;
              if (z_i > static_cast<int32_t>(*z_ptr))
              {
                const int32_t tx = (u_fp >> 16) & tex_w_mask;
                const int32_t ty = (v_fp >> 16) & tex_h_mask;
                *z_ptr = static_cast<uint16_t>(z_i);
                *c_ptr = tex_ptr[ty * tex_w + tx];
#if ENGINE3D_DIAGNOSTICS_ENABLED
                ++row_passed;
#endif
              }
              ++z_ptr;
              ++c_ptr;
              z_fp += dz_dx_fp;
              u_fp += du_fp;
              v_fp += dv_fp;
            }
          }
          else
          {
            for (int32_t s = span; s > 0; --s)
            {
              const int32_t z_i = z_fp >> 14;
              if (z_i > static_cast<int32_t>(*z_ptr))
              {
                const int32_t tx = (u_fp >> 16) & tex_w_mask;
                const int32_t ty = (v_fp >> 16) & tex_h_mask;
                *z_ptr = static_cast<uint16_t>(z_i);
                *c_ptr = scaleRGB565Fast(tex_ptr[ty * tex_w + tx], shade_scale5);
#if ENGINE3D_DIAGNOSTICS_ENABLED
                ++row_passed;
#endif
              }
              ++z_ptr;
              ++c_ptr;
              z_fp += dz_dx_fp;
              u_fp += du_fp;
              v_fp += dv_fp;
            }
          }
        }
        else if (pow2_tex)
        {
          for (int32_t s = span; s > 0; --s)
          {
            const int32_t z_i = z_fp >> 14;
            if (z_i > static_cast<int32_t>(*z_ptr))
            {
              const int32_t tx = (u_fp >> 16) & tex_w_mask;
              const int32_t ty = (v_fp >> 16) & tex_h_mask;
              uint16_t pixel_color = tex_ptr[ty * tex_w + tx];

              if (!has_trans || pixel_color != COLOR_TRANSPARENT)
              {
                if (shade_tex)
                  pixel_color = scaleRGB565Fast(pixel_color, shade_scale5);

                const uint16_t z_u16 = static_cast<uint16_t>(z_i);
                if (use_fog && z_u16 < _fog_z_start_u16)
                {
                  uint32_t alpha = (static_cast<uint32_t>(_fog_z_start_u16 - z_u16) * _fog_z_scale_fp) >> 16;
                  if (alpha > 255u)
                    alpha = 255u;

                  pixel_color = blendRGB565(pixel_color, fog_col, static_cast<uint8_t>(alpha));
                }

                *z_ptr = z_u16;
                *c_ptr = is_translucent ? blend50RGB565(*c_ptr, pixel_color) : pixel_color;
#if ENGINE3D_DIAGNOSTICS_ENABLED
                ++row_passed;
#endif
              }
            }

            ++z_ptr;
            ++c_ptr;
            z_fp += dz_dx_fp;
            u_fp += du_fp;
            v_fp += dv_fp;
          }
        }
        else
        {
          for (int32_t s = span; s > 0; --s)
          {
            const int32_t z_i = z_fp >> 14;
            if (z_i > static_cast<int32_t>(*z_ptr))
            {
              int32_t tx = (u_fp >> 16) % tex_w;
              if (tx < 0)
                tx += tex_w;

              int32_t ty = (v_fp >> 16) % tex_h;
              if (ty < 0)
                ty += tex_h;

              uint16_t pixel_color = tex_ptr[ty * tex_w + tx];
              if (!has_trans || pixel_color != COLOR_TRANSPARENT)
              {
                if (shade_tex)
                  pixel_color = scaleRGB565Fast(pixel_color, shade_scale5);

                const uint16_t z_u16 = static_cast<uint16_t>(z_i);
                if (use_fog && z_u16 < _fog_z_start_u16)
                {
                  uint32_t alpha = (static_cast<uint32_t>(_fog_z_start_u16 - z_u16) * _fog_z_scale_fp) >> 16;
                  if (alpha > 255u)
                    alpha = 255u;

                  pixel_color = blendRGB565(pixel_color, fog_col, static_cast<uint8_t>(alpha));
                }

                *z_ptr = z_u16;
                *c_ptr = is_translucent ? blend50RGB565(*c_ptr, pixel_color) : pixel_color;
#if ENGINE3D_DIAGNOSTICS_ENABLED
                ++row_passed;
#endif
              }
            }

            ++z_ptr;
            ++c_ptr;
            z_fp += dz_dx_fp;
            u_fp += du_fp;
            v_fp += dv_fp;
          }
        }

        inv_w = next_inv_w;
        uow = next_uow;
        vow = next_vow;
        w_cur = w_nxt;
        u_start = u_end;
        v_start = v_end;
        remaining -= span;
      }

#if ENGINE3D_DIAGNOSTICS_ENABLED
      if (_diag)
      {
        _diag->raster.pixels_z_passed += row_passed;
        if (is_translucent)
          _diag->raster.pixels_translucent += row_passed;
        else
          _diag->raster.pixels_textured += row_passed;
      }
#endif
    }
  }

  void Renderer3D::rasterizeWireframeInTile(const ScreenTri& tri, int16_t tile_x, int16_t tile_y, int16_t tile_w, int16_t tile_h)
  {
    const int16_t x0 = static_cast<int16_t>(tri.x0);
    const int16_t y0 = static_cast<int16_t>(tri.y0);
    const int16_t x1 = static_cast<int16_t>(tri.x1);
    const int16_t y1 = static_cast<int16_t>(tri.y1);
    const int16_t x2 = static_cast<int16_t>(tri.x2);
    const int16_t y2 = static_cast<int16_t>(tri.y2);

    drawLineInTile(x0, y0, x1, y1, tile_x, tile_y, tile_w, tile_h, tri.color);
    drawLineInTile(x1, y1, x2, y2, tile_x, tile_y, tile_w, tile_h, tri.color);
    drawLineInTile(x2, y2, x0, y0, tile_x, tile_y, tile_w, tile_h, tri.color);
  }

  void Renderer3D::drawLineInTile(int16_t x0,
                                  int16_t y0,
                                  int16_t x1,
                                  int16_t y1,
                                  int16_t tile_x,
                                  int16_t tile_y,
                                  int16_t tile_w,
                                  int16_t tile_h,
                                  uint16_t color)
  {
    const int16_t max_x = tile_x + tile_w - 1;
    const int16_t max_y = tile_y + tile_h - 1;

    int32_t dx = abs(x1 - x0);
    int32_t dy = -abs(y1 - y0);
    const int16_t sx = (x0 < x1) ? 1 : -1;
    const int16_t sy = (y0 < y1) ? 1 : -1;
    int32_t err = dx + dy;

    while (true)
    {
      if (x0 >= tile_x && x0 <= max_x && y0 >= tile_y && y0 <= max_y)
        _tile_color_buf[(y0 - tile_y) * tile_w + (x0 - tile_x)] = color;

      if (x0 == x1 && y0 == y1)
        break;

      const int32_t e2 = 2 * err;
      if (e2 >= dy)
      {
        err += dy;
        x0 += sx;
      }

      if (e2 <= dx)
      {
        err += dx;
        y0 += sy;
      }
    }
  }

  uint16_t Renderer3D::getViewWidth() const
  {
    return _VIEW_W;
  }

  uint16_t Renderer3D::getViewHeight() const
  {
    return _VIEW_H;
  }

  uint16_t Renderer3D::getSubmittedTriCount() const
  {
    return _tri_count;
  }

  uint16_t Renderer3D::getBinCount() const
  {
    return _bin_count;
  }

  uint32_t Renderer3D::getSramUsageBytes() const
  {
    if (!_is_initialized)
      return 0;

    return static_cast<uint32_t>(sizeof(uint16_t) * TILE_PIXELS * 2 + sizeof(int16_t) * _TILE_COUNT * 2);
  }

  uint32_t Renderer3D::getPoolUsageBytes() const
  {
    if (!_is_initialized)
      return 0;

    return static_cast<uint32_t>(
        sizeof(ScreenTri) * _max_tris +
        sizeof(BinEntry) * _max_bins +
        (sizeof(Vec4) + sizeof(Vec3)) * _clip_cache_cap +
        sizeof(DebugLine) * config3d::MAX_DEBUG_LINES);
  }

  void Renderer3D::setLod(const RenderLod3D& lod)
  {
    _lod = lod;
    _tex_lod_dist_sq = (lod.texture_lod_distance > 0.0f) ? (lod.texture_lod_distance * lod.texture_lod_distance) : 0.0f;
    _small_cull_ratio_sq = (lod.small_object_cull_ratio > 0.0f) ? (lod.small_object_cull_ratio * lod.small_object_cull_ratio) : 0.0f;
  }

  const RenderLod3D& Renderer3D::getLod() const
  {
    return _lod;
  }

  void Renderer3D::setForceWireframe(bool enabled)
  {
    _force_wireframe = enabled;
  }

  bool Renderer3D::isForceWireframe() const
  {
    return _force_wireframe;
  }

#if ENGINE3D_DIAGNOSTICS_ENABLED
  void Renderer3D::setDiagnostics(Diagnostics3D* diag)
  {
    _diag = diag;
  }

  void Renderer3D::setHighlightHeavy(bool enabled, uint16_t warn_bins, uint16_t crit_bins, uint16_t min_tris)
  {
    _highlight_heavy = enabled;
    _heavy_warn_bins = warn_bins;
    _heavy_crit_bins = crit_bins;
    _heavy_min_tris = min_tris;
  }

  bool Renderer3D::isHighlightHeavy() const
  {
    return _highlight_heavy;
  }

  void Renderer3D::setHighlightHeavySuspended(bool suspended)
  {
    _highlight_heavy_suspended = suspended;
  }
#endif
}  // namespace pixeler
