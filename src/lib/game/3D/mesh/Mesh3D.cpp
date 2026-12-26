#include "Mesh3D.h"

#include <cmath>
#include <cstdlib>
#include <cstring>

#include "defines.h"

namespace pixeler
{
  static void* allocMeshBuffer(size_t bytes)
  {
    if (psramInit())
      return ps_malloc(bytes);

    return malloc(bytes);
  }

  Mesh3D::~Mesh3D()
  {
    clear();
  }

  Mesh3D::Mesh3D(Mesh3D&& other) noexcept
      : _vertices{other._vertices},
        _indices{other._indices},
        _owned_vertices{other._owned_vertices},
        _owned_indices{other._owned_indices},
        _local_bounds{other._local_bounds},
        _bounding_radius{other._bounding_radius},
        _vertex_count{other._vertex_count},
        _index_count{other._index_count}
  {
    other._vertices = nullptr;
    other._indices = nullptr;
    other._owned_vertices = nullptr;
    other._owned_indices = nullptr;
    other._vertex_count = 0;
    other._index_count = 0;
    other._bounding_radius = 0.0f;
  }

  Mesh3D& Mesh3D::operator=(Mesh3D&& other) noexcept
  {
    if (this == &other)
      return *this;

    clear();

    _vertices = other._vertices;
    _indices = other._indices;
    _owned_vertices = other._owned_vertices;
    _owned_indices = other._owned_indices;
    _local_bounds = other._local_bounds;
    _bounding_radius = other._bounding_radius;
    _vertex_count = other._vertex_count;
    _index_count = other._index_count;

    other._vertices = nullptr;
    other._indices = nullptr;
    other._owned_vertices = nullptr;
    other._owned_indices = nullptr;
    other._vertex_count = 0;
    other._index_count = 0;
    other._bounding_radius = 0.0f;

    return *this;
  }

  void Mesh3D::setExternal(const Vertex3D* vertices, uint16_t vertex_count, const uint16_t* indices, uint16_t index_count)
  {
    clear();

    if (!vertices || !indices || vertex_count == 0 || index_count < 3)
      return;

    _vertices = vertices;
    _indices = indices;
    _vertex_count = vertex_count;
    _index_count = index_count;

    recalculateBounds();
  }

  bool Mesh3D::allocate(uint16_t vertex_count, uint16_t index_count)
  {
    clear();

    if (vertex_count == 0 || index_count < 3)
      return false;

    Vertex3D* v_buf = static_cast<Vertex3D*>(allocMeshBuffer(sizeof(Vertex3D) * vertex_count));
    if (!v_buf)
    {
      log_e("Не вдалося виділити пам'ять для %u вершин мешу", vertex_count);
      return false;
    }

    uint16_t* i_buf = static_cast<uint16_t*>(allocMeshBuffer(sizeof(uint16_t) * index_count));
    if (!i_buf)
    {
      free(v_buf);
      log_e("Не вдалося виділити пам'ять для %u індексів мешу", index_count);
      return false;
    }

    _owned_vertices = v_buf;
    _owned_indices = i_buf;
    _vertices = v_buf;
    _indices = i_buf;
    _vertex_count = vertex_count;
    _index_count = index_count;

    return true;
  }

  bool Mesh3D::copyFrom(const Vertex3D* vertices, uint16_t vertex_count, const uint16_t* indices, uint16_t index_count)
  {
    if (!vertices || !indices)
      return false;

    if (!allocate(vertex_count, index_count))
      return false;

    memcpy(_owned_vertices, vertices, sizeof(Vertex3D) * vertex_count);
    memcpy(_owned_indices, indices, sizeof(uint16_t) * index_count);

    recalculateBounds();
    return true;
  }

  void Mesh3D::clear()
  {
    free(_owned_vertices);
    free(_owned_indices);

    _owned_vertices = nullptr;
    _owned_indices = nullptr;
    _vertices = nullptr;
    _indices = nullptr;
    _vertex_count = 0;
    _index_count = 0;
    _local_bounds = AABB{};
    _bounding_radius = 0.0f;
  }

  void Mesh3D::recalculateBounds()
  {
    if (!_vertices || _vertex_count == 0)
    {
      _local_bounds = AABB{};
      _bounding_radius = 0.0f;
      return;
    }

    Vec3 min_pt = _vertices[0].pos;
    Vec3 max_pt = _vertices[0].pos;

    for (uint16_t i = 1; i < _vertex_count; ++i)
    {
      const Vec3& p = _vertices[i].pos;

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

    _local_bounds.min = min_pt;
    _local_bounds.max = max_pt;

    const Vec3 center = _local_bounds.getCenter();
    float max_rad_sq = 0.0f;

    for (uint16_t i = 0; i < _vertex_count; ++i)
    {
      const float r_sq = _vertices[i].pos.distSq(center);
      if (r_sq > max_rad_sq)
        max_rad_sq = r_sq;
    }

    _bounding_radius = sqrtf(max_rad_sq);
  }

  void Mesh3D::recalculateNormals()
  {
    if (!_owned_vertices || !_indices || _vertex_count == 0 || _index_count < 3)
      return;

    for (uint16_t i = 0; i < _vertex_count; ++i)
      _owned_vertices[i].normal = {0.0f, 0.0f, 0.0f};

    for (uint16_t i = 0; i + 2 < _index_count; i += 3)
    {
      const uint16_t i0 = _indices[i];
      const uint16_t i1 = _indices[i + 1];
      const uint16_t i2 = _indices[i + 2];

      if (i0 >= _vertex_count || i1 >= _vertex_count || i2 >= _vertex_count)
        continue;

      const Vec3 e1 = _owned_vertices[i1].pos - _owned_vertices[i0].pos;
      const Vec3 e2 = _owned_vertices[i2].pos - _owned_vertices[i0].pos;
      const Vec3 face_n = e1.cross(e2);

      _owned_vertices[i0].normal += face_n;
      _owned_vertices[i1].normal += face_n;
      _owned_vertices[i2].normal += face_n;
    }

    for (uint16_t i = 0; i < _vertex_count; ++i)
    {
      const Vec3 n = _owned_vertices[i].normal.normalized();
      _owned_vertices[i].normal = (n.lengthSq() > 0.0f) ? n : Vec3::up();
    }
  }

  const Vertex3D* Mesh3D::getVertices() const
  {
    return _vertices;
  }

  Vertex3D* Mesh3D::getMutableVertices()
  {
    return _owned_vertices;
  }

  const uint16_t* Mesh3D::getIndices() const
  {
    return _indices;
  }

  uint16_t* Mesh3D::getMutableIndices()
  {
    return _owned_indices;
  }

  uint16_t Mesh3D::getVertexCount() const
  {
    return _vertex_count;
  }

  uint16_t Mesh3D::getIndexCount() const
  {
    return _index_count;
  }

  uint16_t Mesh3D::getTriangleCount() const
  {
    return _index_count / 3;
  }

  const AABB& Mesh3D::getLocalBounds() const
  {
    return _local_bounds;
  }

  float Mesh3D::getBoundingRadius() const
  {
    return _bounding_radius;
  }

  bool Mesh3D::isValid() const
  {
    return _vertices != nullptr && _indices != nullptr && _vertex_count > 0 && _index_count >= 3;
  }
}  // namespace pixeler
