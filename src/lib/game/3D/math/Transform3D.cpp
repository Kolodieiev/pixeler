#include "Transform3D.h"

#include <cmath>

namespace pixeler
{
  static constexpr float RAD_TO_DEG_F{57.2957795f};

  void Transform3D::setPosition(const Vec3& pos)
  {
    _position = pos;
    _is_dirty = true;
    ++_version;
  }

  void Transform3D::setPosition(float x, float y, float z)
  {
    _position.x = x;
    _position.y = y;
    _position.z = z;
    _is_dirty = true;
    ++_version;
  }

  void Transform3D::translate(const Vec3& delta)
  {
    _position += delta;
    _is_dirty = true;
    ++_version;
  }

  const Vec3& Transform3D::getPosition() const
  {
    return _position;
  }

  void Transform3D::setRotation(const Vec3& rot_deg)
  {
    _rotation = rot_deg;
    _is_dirty = true;
    ++_version;
  }

  void Transform3D::setRotation(float pitch_deg, float yaw_deg, float roll_deg)
  {
    _rotation.x = pitch_deg;
    _rotation.y = yaw_deg;
    _rotation.z = roll_deg;
    _is_dirty = true;
    ++_version;
  }

  void Transform3D::rotate(const Vec3& delta_deg)
  {
    _rotation += delta_deg;
    _is_dirty = true;
    ++_version;
  }

  const Vec3& Transform3D::getRotation() const
  {
    return _rotation;
  }

  void Transform3D::setScale(const Vec3& scl)
  {
    _scale = scl;
    _is_dirty = true;
    ++_version;
  }

  void Transform3D::setScale(float uniform_scale)
  {
    _scale.x = uniform_scale;
    _scale.y = uniform_scale;
    _scale.z = uniform_scale;
    _is_dirty = true;
    ++_version;
  }

  const Vec3& Transform3D::getScale() const
  {
    return _scale;
  }

  void Transform3D::lookAt(const Vec3& target)
  {
    const Vec3 dir = (target - _position).normalized();
    if (dir.lengthSq() <= 1e-12f)
      return;

    const float yaw = atan2f(-dir.x, -dir.z) * RAD_TO_DEG_F;
    const float horiz = sqrtf(dir.x * dir.x + dir.z * dir.z);
    const float pitch = atan2f(dir.y, horiz) * RAD_TO_DEG_F;

    _rotation.x = pitch;
    _rotation.y = yaw;
    _rotation.z = 0.0f;
    _is_dirty = true;
    ++_version;
  }

  Vec3 Transform3D::getForward() const
  {
    const Mat4& mat = getMatrix();
    if (fabsf(_scale.z - 1.0f) < 1e-5f)
      return {-mat.m[8], -mat.m[9], -mat.m[10]};

    if (fabsf(_scale.z) > 1e-6f)
    {
      const float inv = -1.0f / _scale.z;
      return {mat.m[8] * inv, mat.m[9] * inv, mat.m[10] * inv};
    }

    return Vec3::forward();
  }

  Vec3 Transform3D::getRight() const
  {
    const Mat4& mat = getMatrix();
    if (fabsf(_scale.x - 1.0f) < 1e-5f)
      return {mat.m[0], mat.m[1], mat.m[2]};

    if (fabsf(_scale.x) > 1e-6f)
    {
      const float inv = 1.0f / _scale.x;
      return {mat.m[0] * inv, mat.m[1] * inv, mat.m[2] * inv};
    }

    return Vec3::right();
  }

  Vec3 Transform3D::getUp() const
  {
    const Mat4& mat = getMatrix();
    if (fabsf(_scale.y - 1.0f) < 1e-5f)
      return {mat.m[4], mat.m[5], mat.m[6]};

    if (fabsf(_scale.y) > 1e-6f)
    {
      const float inv = 1.0f / _scale.y;
      return {mat.m[4] * inv, mat.m[5] * inv, mat.m[6] * inv};
    }

    return Vec3::up();
  }

  const Mat4& Transform3D::getMatrix() const
  {
    if (_is_dirty)
    {
      _local_matrix = Mat4::trs(_position, _rotation, _scale);
      _is_dirty = false;
    }

    return _local_matrix;
  }

  uint32_t Transform3D::getVersion() const
  {
    return _version;
  }
}  // namespace pixeler
