#include "IGameObject3D.h"

#include <cmath>

#include "IGameScene3D.h"

namespace pixeler
{
  IGameObject3D::IGameObject3D(uint32_t id, uint16_t type_id, IGameScene3D& game_scene, SfxPlayer& audio)
      : _scene{game_scene},
        _sfx_player{audio},
        _OBJ_ID{id},
        _TYPE_ID{type_id}
  {
    _mesh_tmpl = _scene.findMeshTemplate(_TYPE_ID);
  }

  IGameObject3D::~IGameObject3D()
  {
  }

  uint32_t IGameObject3D::getID() const
  {
    return _OBJ_ID;
  }

  uint16_t IGameObject3D::getTypeID() const
  {
    return _TYPE_ID;
  }

  void IGameObject3D::setPos(const Vec3& pos)
  {
    _transform.setPosition(pos);
  }

  void IGameObject3D::setPos(float x, float y, float z)
  {
    _transform.setPosition(x, y, z);
  }

  const Vec3& IGameObject3D::getPos() const
  {
    return _transform.getPosition();
  }

  Transform3D& IGameObject3D::getTransform()
  {
    return _transform;
  }

  const Transform3D& IGameObject3D::getTransform() const
  {
    return _transform;
  }

  void IGameObject3D::setParent(IGameObject3D* parent)
  {
    // Захист від циклів в ієрархії (A -> B -> A)
    for (const IGameObject3D* cur = parent; cur != nullptr; cur = cur->_parent)
    {
      if (cur == this)
        return;
    }

    _parent = parent;
    _cached_mat_ver = 0;
    _cached_aabb_ver = 0;
  }

  IGameObject3D* IGameObject3D::getParent() const
  {
    return _parent;
  }

  uint32_t IGameObject3D::getWorldVersion() const
  {
    const uint32_t local_v = _transform.getVersion();
    if (!_parent)
      return local_v;

    return local_v ^ (_parent->getWorldVersion() * 2654435761u);
  }

  const Mat4& IGameObject3D::getCachedWorldMatrix() const
  {
    if (!_parent)
      return _transform.getMatrix();

    const uint32_t ver = getWorldVersion();
    if (_cached_mat_ver != ver)
    {
      _world_matrix_cache = _parent->getCachedWorldMatrix() * _transform.getMatrix();
      _cached_mat_ver = ver;
    }

    return _world_matrix_cache;
  }

  Mat4 IGameObject3D::getWorldMatrix() const
  {
    return getCachedWorldMatrix();
  }

  AABB IGameObject3D::getWorldAABB() const
  {
    const uint32_t ver = getWorldVersion();
    if (_cached_aabb_ver == ver &&
        _cached_aabb_collider == _local_collider &&
        _cached_aabb_mesh == _mesh.mesh &&
        ver != 0)
      return _world_aabb_cache;

    const Mat4& mat = getCachedWorldMatrix();
    bool cacheable = true;
    if (_local_collider)
      _world_aabb_cache = _local_collider->transformed(mat);
    else if (_mesh.mesh && _mesh.mesh->isValid())
      _world_aabb_cache = _mesh.mesh->getLocalBounds().transformed(mat);
    else
    {
      const Vec3 p = !_parent ? _transform.getPosition() : mat.transformPoint({0.0f, 0.0f, 0.0f});
      _world_aabb_cache = {p, p};
      cacheable = (_mesh.mesh == nullptr);
    }

    _cached_aabb_collider = _local_collider;
    _cached_aabb_mesh = _mesh.mesh;
    _cached_aabb_ver = cacheable ? ver : 0;
    return _world_aabb_cache;
  }

  void IGameObject3D::getWorldSphere(Vec3& out_center, float& out_radius) const
  {
    Vec3 local_center{};
    if (_local_collider)
      local_center = _local_collider->getCenter();
    else if (_mesh.mesh && _mesh.mesh->isValid())
      local_center = _mesh.mesh->getLocalBounds().getCenter();

    const Mat4& mat = getCachedWorldMatrix();
    out_center = mat.transformPoint(local_center);

    if (!_parent)
    {
      const Vec3& s = _transform.getScale();
      out_radius = _physics.collider_radius * fmaxf(fabsf(s.x), fmaxf(fabsf(s.y), fabsf(s.z)));
      return;
    }

    const float sx_sq = mat.m[0] * mat.m[0] + mat.m[1] * mat.m[1] + mat.m[2] * mat.m[2];
    const float sy_sq = mat.m[4] * mat.m[4] + mat.m[5] * mat.m[5] + mat.m[6] * mat.m[6];
    const float sz_sq = mat.m[8] * mat.m[8] + mat.m[9] * mat.m[9] + mat.m[10] * mat.m[10];
    out_radius = _physics.collider_radius * sqrtf(fmaxf(sx_sq, fmaxf(sy_sq, sz_sq)));
  }

  void IGameObject3D::__onDraw()
  {
    if (!_mesh.is_visible || !_mesh.mesh || !_mesh.material)
      return;

    _scene.getRenderer().submitMesh(*_mesh.mesh, *_mesh.material, getCachedWorldMatrix(), _OBJ_ID);
  }

  bool IGameObject3D::hasIntersectWithPoint(const Vec3& pt, bool rigid_only) const
  {
    if (rigid_only && !_physics.is_rigid)
      return false;

    if (_physics.collider_radius > 0.0f)
    {
      Vec3 c;
      float r = 0.0f;
      getWorldSphere(c, r);
      return pt.distSq(c) <= (r * r);
    }

    return getWorldAABB().containsPoint(pt);
  }

  bool IGameObject3D::hasIntersectWithBox(const AABB& box, bool rigid_only) const
  {
    if (rigid_only && !_physics.is_rigid)
      return false;

    if (_physics.collider_radius > 0.0f)
    {
      Vec3 c;
      float r = 0.0f;
      getWorldSphere(c, r);
      return box.intersectsSphere(c, r);
    }

    return getWorldAABB().intersectsAABB(box);
  }

  bool IGameObject3D::hasIntersectWithSphere(const Vec3& center, float radius, bool rigid_only) const
  {
    if (rigid_only && !_physics.is_rigid)
      return false;

    if (_physics.collider_radius > 0.0f)
    {
      Vec3 c;
      float r = 0.0f;
      getWorldSphere(c, r);
      const float sum = radius + r;
      return center.distSq(c) <= (sum * sum);
    }

    return getWorldAABB().intersectsSphere(center, radius);
  }

  bool IGameObject3D::hasIntersectWithObject(const IGameObject3D& other, bool rigid_only) const
  {
    if (rigid_only && (!_physics.is_rigid || !other._physics.is_rigid))
      return false;

    if ((_physics.collision_mask & other._physics.collision_layer) == 0 ||
        (other._physics.collision_mask & _physics.collision_layer) == 0)
      return false;

    const bool self_sphere = _physics.collider_radius > 0.0f;
    const bool other_sphere = other._physics.collider_radius > 0.0f;

    if (self_sphere && other_sphere)
    {
      Vec3 c1;
      Vec3 c2;
      float r1 = 0.0f;
      float r2 = 0.0f;
      getWorldSphere(c1, r1);
      other.getWorldSphere(c2, r2);
      const float sum = r1 + r2;
      return c1.distSq(c2) <= (sum * sum);
    }

    if (self_sphere)
    {
      Vec3 c;
      float r = 0.0f;
      getWorldSphere(c, r);
      return other.getWorldAABB().intersectsSphere(c, r);
    }

    if (other_sphere)
    {
      Vec3 c;
      float r = 0.0f;
      other.getWorldSphere(c, r);
      return getWorldAABB().intersectsSphere(c, r);
    }

    return getWorldAABB().intersectsAABB(other.getWorldAABB());
  }

  float IGameObject3D::calcDistToPoint(const Vec3& pt) const
  {
    const Vec3 pos = !_parent ? _transform.getPosition() : getCachedWorldMatrix().transformPoint({0.0f, 0.0f, 0.0f});
    return pos.dist(pt);
  }

  bool IGameObject3D::isWithinDistance(const Vec3& pt, float distance) const
  {
    if (distance < 0.0f)
      return false;

    const Vec3 pos = !_parent ? _transform.getPosition() : getCachedWorldMatrix().transformPoint({0.0f, 0.0f, 0.0f});
    return pos.distSq(pt) <= (distance * distance);
  }

  void IGameObject3D::stepToPoint(const Vec3& target, float step_dist)
  {
    if (step_dist <= 0.0f)
      return;

    const Vec3 delta = target - _transform.getPosition();
    const float dist_sq = delta.lengthSq();

    if (dist_sq <= step_dist * step_dist)
    {
      _transform.setPosition(target);
      return;
    }

    const float scale = step_dist / sqrtf(dist_sq);
    _transform.translate(delta * scale);
  }

  void IGameObject3D::lookAt(const Vec3& target)
  {
    _transform.lookAt(target);
  }

  bool IGameObject3D::canMoveToOnTerrain(float target_x, float target_z) const
  {
    if (_physics.max_slope_deg <= 0.0f)
      return true;

    const Terrain3D& terrain = _scene.getTerrain();
    if (terrain.getWorldWidth() <= 0.0f)
      return true;

    const Vec3 pos = !_parent ? _transform.getPosition() : getCachedWorldMatrix().transformPoint({0.0f, 0.0f, 0.0f});
    return terrain.canClimb(pos, target_x, target_z, _physics.max_slope_deg);
  }

  void IGameObject3D::setMeshVariant(uint8_t mesh_variant_id)
  {
    if (!_mesh_tmpl || _mesh_tmpl->mesh_variants.size() <= mesh_variant_id)
    {
      log_e("Відсутній меш з ID [%u] для Type_ID [%u]", mesh_variant_id, _TYPE_ID);
      esp_restart();
    }

    _mesh.mesh = &_mesh_tmpl->mesh_variants[mesh_variant_id];
  }

  void IGameObject3D::setMaterialVariant(uint8_t mat_variant_id)
  {
    if (!_mesh_tmpl || _mesh_tmpl->material_variants.size() <= mat_variant_id)
    {
      log_e("Відсутній матеріал з ID [%u] для Type_ID [%u]", mat_variant_id, _TYPE_ID);
      esp_restart();
    }

    _mesh.material = &_mesh_tmpl->material_variants[mat_variant_id];
  }

  void IGameObject3D::setColliderVariant(uint8_t collider_variant_id)
  {
    if (!_mesh_tmpl || _mesh_tmpl->collider_variants.size() <= collider_variant_id)
    {
      log_e("Відсутній колайдер з ID [%u] для Type_ID [%u]", collider_variant_id, _TYPE_ID);
      esp_restart();
    }

    _local_collider = &_mesh_tmpl->collider_variants[collider_variant_id];
  }
}  // namespace pixeler
