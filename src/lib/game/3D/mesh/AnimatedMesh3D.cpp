#include "AnimatedMesh3D.h"

#include <cmath>
#include <cstdlib>
#include <cstring>

#include "defines.h"
#include "manager/FileManager.h"

namespace pixeler
{
  static void* allocAnimBuffer(size_t bytes)
  {
    if (psramInit())
      return ps_malloc(bytes);

    return malloc(bytes);
  }

  static bool readAnimExact(FILE* file, void* dst, size_t bytes)
  {
    return _fs.readFromFile(file, dst, bytes) == bytes;
  }

  AnimatedMesh3D::~AnimatedMesh3D()
  {
    clear();
  }

  AnimatedMesh3D::AnimatedMesh3D(AnimatedMesh3D&& other) noexcept
      : _mesh{std::move(other._mesh)},
        _clips{std::move(other._clips)},
        _frames{other._frames},
        _blend_from{other._blend_from},
        _clip_time{other._clip_time},
        _speed_scale{other._speed_scale},
        _blend_duration{other._blend_duration},
        _blend_elapsed{other._blend_elapsed},
        _vert_count{other._vert_count},
        _frame_count{other._frame_count},
        _cur_clip{other._cur_clip},
        _loop{other._loop},
        _finished{other._finished}
  {
    other._frames = nullptr;
    other._blend_from = nullptr;
    other._vert_count = 0;
    other._frame_count = 0;
  }

  AnimatedMesh3D& AnimatedMesh3D::operator=(AnimatedMesh3D&& other) noexcept
  {
    if (this == &other)
      return *this;

    clear();
    _mesh = std::move(other._mesh);
    _clips = std::move(other._clips);
    _frames = other._frames;
    _blend_from = other._blend_from;
    _clip_time = other._clip_time;
    _speed_scale = other._speed_scale;
    _blend_duration = other._blend_duration;
    _blend_elapsed = other._blend_elapsed;
    _vert_count = other._vert_count;
    _frame_count = other._frame_count;
    _cur_clip = other._cur_clip;
    _loop = other._loop;
    _finished = other._finished;

    other._frames = nullptr;
    other._blend_from = nullptr;
    other._vert_count = 0;
    other._frame_count = 0;
    return *this;
  }

  void AnimatedMesh3D::clear()
  {
    free(_frames);
    free(_blend_from);
    _frames = nullptr;
    _blend_from = nullptr;
    _clips.clear();
    _mesh.clear();
    _vert_count = 0;
    _frame_count = 0;
    _cur_clip = 0;
    _clip_time = 0.0f;
    _speed_scale = 1.0f;
    _blend_duration = 0.0f;
    _blend_elapsed = 0.0f;
    _loop = true;
    _finished = false;
  }

  bool AnimatedMesh3D::allocate(uint16_t vertex_count, uint16_t index_count, uint16_t frame_count)
  {
    clear();

    if (vertex_count == 0 || index_count < 3 || frame_count == 0)
      return false;

    const size_t max_frame_verts = static_cast<size_t>(-1) / sizeof(P3AFrameVert);
    if (static_cast<size_t>(vertex_count) > max_frame_verts / static_cast<size_t>(frame_count))
      return false;

    if (!_mesh.allocate(vertex_count, index_count))
      return false;

    const size_t frame_bytes = static_cast<size_t>(vertex_count) * frame_count * sizeof(P3AFrameVert);
    const size_t blend_bytes = static_cast<size_t>(vertex_count) * sizeof(P3AFrameVert);

    _frames = static_cast<P3AFrameVert*>(allocAnimBuffer(frame_bytes));
    _blend_from = static_cast<P3AFrameVert*>(allocAnimBuffer(blend_bytes));

    if (!_frames || !_blend_from)
    {
      log_e("AnimatedMesh3D: недостатньо пам'яті для %u кадрів (%u вершин)", frame_count, vertex_count);
      clear();
      return false;
    }

    memset(_frames, 0, frame_bytes);
    memset(_blend_from, 0, blend_bytes);
    _vert_count = vertex_count;
    _frame_count = frame_count;
    return true;
  }

  bool AnimatedMesh3D::load(const char* p3a_path)
  {
    clear();

    if (!p3a_path)
      return false;

    FILE* file = _fs.openFile(p3a_path, "rb");
    if (!file)
    {
      log_e("AnimatedMesh3D: не вдалося відкрити %s", p3a_path);
      return false;
    }

    P3AHeader hdr{};
    if (!readAnimExact(file, &hdr, sizeof(P3AHeader)) || memcmp(hdr.magic, "P3A1", 4) != 0)
    {
      _fs.closeFile(file);
      log_e("AnimatedMesh3D: невірний заголовок .p3a у файлі %s", p3a_path);
      return false;
    }

    if (!allocate(hdr.vertex_count, hdr.index_count, hdr.frame_count))
    {
      _fs.closeFile(file);
      return false;
    }

    _clips.resize(hdr.clip_count);
    if (hdr.clip_count > 0 && !readAnimExact(file, _clips.data(), sizeof(P3AClipDesc) * hdr.clip_count))
    {
      _fs.closeFile(file);
      clear();
      return false;
    }

    for (P3AClipDesc& clip : _clips)
    {
      clip.name[sizeof(clip.name) - 1] = '\0';
      if (clip.frame_count == 0)
        clip.frame_count = 1;
      if (!(clip.fps > 0.1f))
        clip.fps = 12.0f;
    }

    // Читаємо спільні UV-координати
    Vec2* uv_tmp = static_cast<Vec2*>(allocAnimBuffer(sizeof(Vec2) * hdr.vertex_count));
    if (!uv_tmp || !readAnimExact(file, uv_tmp, sizeof(Vec2) * hdr.vertex_count))
    {
      free(uv_tmp);
      _fs.closeFile(file);
      clear();
      return false;
    }

    Vertex3D* dst_verts = _mesh.getMutableVertices();
    for (uint16_t i = 0; i < hdr.vertex_count; ++i)
      dst_verts[i].uv = uv_tmp[i];

    free(uv_tmp);

    // Читаємо спільні індекси трикутників
    if (!readAnimExact(file, _mesh.getMutableIndices(), sizeof(uint16_t) * hdr.index_count))
    {
      _fs.closeFile(file);
      clear();
      return false;
    }

    const uint16_t* inds = _mesh.getIndices();
    for (uint32_t i = 0; i < hdr.index_count; ++i)
    {
      if (inds[i] >= hdr.vertex_count)
      {
        _fs.closeFile(file);
        clear();
        log_e("AnimatedMesh3D: некоректний індекс вершини у %s", p3a_path);
        return false;
      }
    }

    // Читаємо масив усіх ключових кадрів у PSRAM
    const size_t frames_bytes = static_cast<size_t>(hdr.vertex_count) * hdr.frame_count * sizeof(P3AFrameVert);
    const bool ok = readAnimExact(file, _frames, frames_bytes);
    _fs.closeFile(file);

    if (!ok)
    {
      clear();
      return false;
    }

    if (_clips.empty())
      addClip("Default", 0, hdr.frame_count, 12.0f);

    finalize();
    return true;
  }

  uint16_t AnimatedMesh3D::addClip(const char* name, uint16_t start_frame, uint16_t frame_count, float fps)
  {
    P3AClipDesc desc{};
    if (name)
    {
      strncpy(desc.name, name, sizeof(desc.name) - 1);
      desc.name[sizeof(desc.name) - 1] = '\0';
    }

    desc.start_frame = start_frame;
    desc.frame_count = (frame_count > 0) ? frame_count : 1;
    desc.fps = (fps > 0.1f) ? fps : 12.0f;
    _clips.push_back(desc);
    return static_cast<uint16_t>(_clips.size() - 1);
  }

  P3AFrameVert* AnimatedMesh3D::getMutableFrame(uint16_t frame_idx)
  {
    if (!_frames || frame_idx >= _frame_count)
      return nullptr;

    return _frames + static_cast<size_t>(frame_idx) * _vert_count;
  }

  Mesh3D& AnimatedMesh3D::getMutableMesh()
  {
    return _mesh;
  }

  void AnimatedMesh3D::finalize()
  {
    if (!_frames || _vert_count == 0 || _frame_count == 0)
      return;

    applyPose(0, 0, 0.0f, 0.0f);
    _mesh.recalculateBounds();

    // Розширюємо AABB на всі ключові кадри, щоб анімація не відсікалась передчасно
    if (_frame_count > 1)
    {
      Vertex3D* dst = _mesh.getMutableVertices();
      Vec3 min_pt = _frames[0].pos;
      Vec3 max_pt = _frames[0].pos;
      const size_t total = static_cast<size_t>(_frame_count) * _vert_count;
      for (size_t i = 1; i < total; ++i)
      {
        const Vec3& p = _frames[i].pos;
        if (p.x < min_pt.x)
          min_pt.x = p.x;
        else if (p.x > max_pt.x)
          max_pt.x = p.x;

        if (p.y < min_pt.y)
          min_pt.y = p.y;
        else if (p.y > max_pt.y)
          max_pt.y = p.y;

        if (p.z < min_pt.z)
          min_pt.z = p.z;
        else if (p.z > max_pt.z)
          max_pt.z = p.z;
      }

      if (_vert_count >= 2)
      {
        const Vec3 saved0 = dst[0].pos;
        const Vec3 saved1 = dst[1].pos;
        dst[0].pos = min_pt;
        dst[1].pos = max_pt;
        _mesh.recalculateBounds();
        dst[0].pos = saved0;
        dst[1].pos = saved1;
      }
    }
  }

  void AnimatedMesh3D::play(uint16_t clip_idx, bool loop, float blend_time)
  {
    if (clip_idx >= _clips.size())
      return;

    if (clip_idx == _cur_clip && _loop == loop && !_finished)
      return;

    // Зберігаємо поточну позу для плавного переходу (crossfade) у новий кліп
    if (blend_time > 0.001f && _blend_from && _mesh.isValid())
    {
      const Vertex3D* cur = _mesh.getVertices();
      for (uint16_t i = 0; i < _vert_count; ++i)
      {
        _blend_from[i].pos = cur[i].pos;
        _blend_from[i].normal = cur[i].normal;
      }

      _blend_duration = blend_time;
      _blend_elapsed = 0.0f;
    }
    else
    {
      _blend_duration = 0.0f;
      _blend_elapsed = 0.0f;
    }

    _cur_clip = clip_idx;
    _clip_time = 0.0f;
    _loop = loop;
    _finished = false;
  }

  bool AnimatedMesh3D::playByName(const char* clip_name, bool loop, float blend_time)
  {
    if (!clip_name)
      return false;

    for (uint16_t i = 0; i < _clips.size(); ++i)
    {
      if (strcmp(_clips[i].name, clip_name) == 0)
      {
        play(i, loop, blend_time);
        return true;
      }
    }

    return false;
  }

  void AnimatedMesh3D::setSpeed(float speed_scale)
  {
    _speed_scale = (speed_scale >= 0.0f) ? speed_scale : 0.0f;
  }

#if ENGINE3D_DIAGNOSTICS_ENABLED
  void AnimatedMesh3D::update(float dt, Diagnostics3D* diag)
#else
  void AnimatedMesh3D::update(float dt)
#endif
  {
    if (!_frames || _clips.empty() || _vert_count == 0 || dt < 0.0f)
      return;

    if (_finished && _blend_duration <= 0.0f)
      return;

#if ENGINE3D_DIAGNOSTICS_ENABLED
    const uint32_t t_start = diag ? diagnostic3DMicros() : 0;
#endif

    const P3AClipDesc& clip = _clips[_cur_clip];
    if (!_finished)
      _clip_time += dt * clip.fps * _speed_scale;

    uint16_t f_a = clip.start_frame;
    uint16_t f_b = clip.start_frame;
    float alpha = 0.0f;

    if (clip.frame_count > 1)
    {
      const float max_f = static_cast<float>(clip.frame_count);
      if (_loop)
      {
        if (_clip_time >= max_f)
          _clip_time = fmodf(_clip_time, max_f);

        const uint16_t idx_a = static_cast<uint16_t>(_clip_time);
        const uint16_t idx_b = static_cast<uint16_t>((idx_a + 1) % clip.frame_count);
        alpha = _clip_time - static_cast<float>(idx_a);
        f_a = static_cast<uint16_t>(clip.start_frame + idx_a);
        f_b = static_cast<uint16_t>(clip.start_frame + idx_b);
      }
      else
      {
        const float last_f = static_cast<float>(clip.frame_count - 1);
        if (_clip_time >= last_f)
        {
          _clip_time = last_f;
          _finished = true;
          f_a = static_cast<uint16_t>(clip.start_frame + clip.frame_count - 1);
          f_b = f_a;
          alpha = 0.0f;
        }
        else
        {
          const uint16_t idx_a = static_cast<uint16_t>(_clip_time);
          alpha = _clip_time - static_cast<float>(idx_a);
          f_a = static_cast<uint16_t>(clip.start_frame + idx_a);
          f_b = static_cast<uint16_t>(f_a + 1);
        }
      }
    }
    else if (!_loop)
    {
      _finished = true;
    }

    if (f_a >= _frame_count)
      f_a = static_cast<uint16_t>(_frame_count - 1);
    if (f_b >= _frame_count)
      f_b = static_cast<uint16_t>(_frame_count - 1);

    float blend_factor = 0.0f;
    if (_blend_duration > 0.0f)
    {
      _blend_elapsed += dt;
      if (_blend_elapsed >= _blend_duration)
      {
        _blend_duration = 0.0f;
      }
      else
      {
        blend_factor = 1.0f - (_blend_elapsed / _blend_duration);
      }
    }

    applyPose(f_a, f_b, alpha, blend_factor);

#if ENGINE3D_DIAGNOSTICS_ENABLED
    if (diag)
      diag->timings.anim_us += diagnostic3DMicros() - t_start;
#endif
  }

  void AnimatedMesh3D::applyPose(uint16_t frame_a, uint16_t frame_b, float alpha, float blend_factor)
  {
    const P3AFrameVert* src_a = _frames + static_cast<size_t>(frame_a) * _vert_count;
    const P3AFrameVert* src_b = _frames + static_cast<size_t>(frame_b) * _vert_count;
    Vertex3D* dst = _mesh.getMutableVertices();

    if (blend_factor <= 0.001f)
    {
      if (frame_a == frame_b || alpha <= 0.0001f)
      {
        for (uint16_t i = 0; i < _vert_count; ++i)
        {
          dst[i].pos = src_a[i].pos;
          dst[i].normal = src_a[i].normal;
        }
      }
      else
      {
        for (uint16_t i = 0; i < _vert_count; ++i)
        {
          const Vec3& pa = src_a[i].pos;
          const Vec3& pb = src_b[i].pos;
          dst[i].pos = {
              pa.x + (pb.x - pa.x) * alpha,
              pa.y + (pb.y - pa.y) * alpha,
              pa.z + (pb.z - pa.z) * alpha};

          const Vec3& na = src_a[i].normal;
          const Vec3& nb = src_b[i].normal;
          dst[i].normal = {
              na.x + (nb.x - na.x) * alpha,
              na.y + (nb.y - na.y) * alpha,
              na.z + (nb.z - na.z) * alpha};
        }
      }
    }
    else
    {
      const float inv_b = 1.0f - blend_factor;
      for (uint16_t i = 0; i < _vert_count; ++i)
      {
        const Vec3& pa = src_a[i].pos;
        const Vec3& pb = src_b[i].pos;
        const Vec3 target_p{
            pa.x + (pb.x - pa.x) * alpha,
            pa.y + (pb.y - pa.y) * alpha,
            pa.z + (pb.z - pa.z) * alpha};
        dst[i].pos = {
            _blend_from[i].pos.x * blend_factor + target_p.x * inv_b,
            _blend_from[i].pos.y * blend_factor + target_p.y * inv_b,
            _blend_from[i].pos.z * blend_factor + target_p.z * inv_b};

        const Vec3& na = src_a[i].normal;
        const Vec3& nb = src_b[i].normal;
        const Vec3 target_n{
            na.x + (nb.x - na.x) * alpha,
            na.y + (nb.y - na.y) * alpha,
            na.z + (nb.z - na.z) * alpha};
        dst[i].normal = {
            _blend_from[i].normal.x * blend_factor + target_n.x * inv_b,
            _blend_from[i].normal.y * blend_factor + target_n.y * inv_b,
            _blend_from[i].normal.z * blend_factor + target_n.z * inv_b};
      }
    }
  }

  const Mesh3D& AnimatedMesh3D::getMesh() const
  {
    return _mesh;
  }

  uint16_t AnimatedMesh3D::getClipCount() const
  {
    return static_cast<uint16_t>(_clips.size());
  }

  uint16_t AnimatedMesh3D::getCurrentClip() const
  {
    return _cur_clip;
  }

  bool AnimatedMesh3D::isFinished() const
  {
    return _finished;
  }

  bool AnimatedMesh3D::isValid() const
  {
    return _frames != nullptr && _mesh.isValid();
  }
}  // namespace pixeler
