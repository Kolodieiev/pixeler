#include "Camera3D.h"

#include <cmath>

#include "graphics_config.h"

namespace pixeler
{
  static constexpr float DEG_TO_RAD_F{0.017453292519943295f};
  static constexpr float RAD_TO_DEG_F{57.2957795f};
  static constexpr float MAX_PITCH_DEG{89.0f};

  static float clampPitch(float pitch)
  {
    if (pitch > MAX_PITCH_DEG)
      return MAX_PITCH_DEG;

    if (pitch < -MAX_PITCH_DEG)
      return -MAX_PITCH_DEG;

    return pitch;
  }

  Camera3D::Camera3D()
  {
#ifdef GRAPHICS_ENABLED
    _aspect = static_cast<float>(UI_WIDTH) / static_cast<float>(UI_HEIGHT);
#else
    _aspect = 1.0f;
#endif
  }

  void Camera3D::setPosition(const Vec3& pos)
  {
    _position = pos;
    _view_dirty = true;
  }

  void Camera3D::setPosition(float x, float y, float z)
  {
    _position.x = x;
    _position.y = y;
    _position.z = z;
    _view_dirty = true;
  }

  void Camera3D::translate(const Vec3& delta)
  {
    _position += delta;
    _view_dirty = true;
  }

  const Vec3& Camera3D::getPosition() const
  {
    return _position;
  }

  void Camera3D::setRotation(const Vec3& rot_deg)
  {
    _rotation.x = clampPitch(rot_deg.x);
    _rotation.y = rot_deg.y;
    _rotation.z = rot_deg.z;
    _view_dirty = true;
  }

  void Camera3D::setRotation(float pitch_deg, float yaw_deg, float roll_deg)
  {
    _rotation.x = clampPitch(pitch_deg);
    _rotation.y = yaw_deg;
    _rotation.z = roll_deg;
    _view_dirty = true;
  }

  void Camera3D::rotate(const Vec3& delta_deg)
  {
    _rotation.x = clampPitch(_rotation.x + delta_deg.x);
    _rotation.y += delta_deg.y;
    _rotation.z += delta_deg.z;
    _view_dirty = true;
  }

  const Vec3& Camera3D::getRotation() const
  {
    return _rotation;
  }

  void Camera3D::lookAt(const Vec3& target)
  {
    const Vec3 dir = (target - _position).normalized();
    if (dir.lengthSq() <= 1e-12f)
      return;

    const float yaw = atan2f(-dir.x, -dir.z) * RAD_TO_DEG_F;
    const float horiz = sqrtf(dir.x * dir.x + dir.z * dir.z);
    const float pitch = atan2f(dir.y, horiz) * RAD_TO_DEG_F;

    _rotation.x = clampPitch(pitch);
    _rotation.y = yaw;
    _rotation.z = 0.0f;
    _view_dirty = true;
  }

  void Camera3D::setPerspective(float fov_y_deg, float aspect, float near_z, float far_z)
  {
    _fov_deg = fov_y_deg;
    _aspect = aspect > 0.01f ? aspect : 1.0f;
    _near_z = near_z > 0.01f ? near_z : 0.01f;
    _far_z = far_z > _near_z + 0.1f ? far_z : _near_z + 1.0f;
    _proj_dirty = true;
  }

  Vec3 Camera3D::getForward() const
  {
    const float pitch = _rotation.x * DEG_TO_RAD_F;
    const float yaw = _rotation.y * DEG_TO_RAD_F;
    const float cp = cosf(pitch);

    return Vec3{-sinf(yaw) * cp, sinf(pitch), -cosf(yaw) * cp}.normalized();
  }

  Vec3 Camera3D::getRight() const
  {
    const Mat4& view = getViewMatrix();
    return {view.m[0], view.m[4], view.m[8]};
  }

  Vec3 Camera3D::getUp() const
  {
    const Mat4& view = getViewMatrix();
    return {view.m[1], view.m[5], view.m[9]};
  }

  const Mat4& Camera3D::getViewMatrix() const
  {
    updateMatrices();
    return _view_matrix;
  }

  const Mat4& Camera3D::getProjMatrix() const
  {
    updateMatrices();
    return _proj_matrix;
  }

  const Mat4& Camera3D::getViewProjMatrix() const
  {
    updateMatrices();
    return _vp_matrix;
  }

  float Camera3D::getNearZ() const
  {
    return _near_z;
  }

  float Camera3D::getFarZ() const
  {
    return _far_z;
  }

  float Camera3D::getFovDeg() const
  {
    return _fov_deg;
  }

  bool Camera3D::isSphereInFrustum(const Vec3& center, float radius) const
  {
    updateMatrices();

    for (uint8_t i = 0; i < 6; ++i)
    {
      if (_frustum[i].normal.dot(center) + _frustum[i].dist < -radius)
        return false;
    }

    return true;
  }

  bool Camera3D::isAABBInFrustum(const AABB& box) const
  {
    updateMatrices();

    for (uint8_t i = 0; i < 6; ++i)
    {
      const Vec3& n = _frustum[i].normal;
      const Vec3 p{
          n.x >= 0.0f ? box.max.x : box.min.x,
          n.y >= 0.0f ? box.max.y : box.min.y,
          n.z >= 0.0f ? box.max.z : box.min.z};

      if (n.dot(p) + _frustum[i].dist < 0.0f)
        return false;
    }

    return true;
  }

  bool Camera3D::worldToScreen(const Vec3& world_pos, int16_t view_w, int16_t view_h, int16_t& out_x, int16_t& out_y) const
  {
    const Vec4 clip = getViewProjMatrix().transformToClip(world_pos);
    if (clip.w <= _near_z)
      return false;

    const float inv_w = 1.0f / clip.w;
    const float ndc_x = clip.x * inv_w;
    const float ndc_y = clip.y * inv_w;

    const float sx = (ndc_x * 0.5f + 0.5f) * static_cast<float>(view_w);
    const float sy = (0.5f - ndc_y * 0.5f) * static_cast<float>(view_h);
    out_x = static_cast<int16_t>(fmaxf(-32768.0f, fminf(32767.0f, sx)));
    out_y = static_cast<int16_t>(fmaxf(-32768.0f, fminf(32767.0f, sy)));
    return true;
  }

  Vec3 Camera3D::screenToRay(int16_t screen_x, int16_t screen_y, int16_t view_w, int16_t view_h) const
  {
    if (view_w <= 0 || view_h <= 0)
      return getForward();

    updateMatrices();

    const float ndc_x = (2.0f * static_cast<float>(screen_x) / static_cast<float>(view_w)) - 1.0f;
    const float ndc_y = 1.0f - (2.0f * static_cast<float>(screen_y) / static_cast<float>(view_h));

    const float tan_half_fov = tanf(_fov_deg * 0.5f * DEG_TO_RAD_F);
    const float ray_x = ndc_x * _aspect * tan_half_fov;
    const float ray_y = ndc_y * tan_half_fov;

    const Vec3 right = getRight();
    const Vec3 up = getUp();
    const Vec3 forward = getForward();

    return (forward + right * ray_x + up * ray_y).normalized();
  }

  void Camera3D::updateMatrices() const
  {
    if (!_view_dirty && !_proj_dirty)
      return;

    if (_view_dirty)
    {
      const Vec3 forward = getForward();
      Vec3 up = Vec3::up();

      if (fabsf(_rotation.z) > 1e-4f)
      {
        const float roll = _rotation.z * DEG_TO_RAD_F;
        const Vec3 base_right = forward.cross(up).normalized();
        const Vec3 base_up = base_right.cross(forward);
        up = base_up * cosf(roll) - base_right * sinf(roll);
      }

      _view_matrix = Mat4::lookAt(_position, _position + forward, up);
      _view_dirty = false;
    }

    if (_proj_dirty)
    {
      _proj_matrix = Mat4::perspective(_fov_deg, _aspect, _near_z, _far_z);
      _proj_dirty = false;
    }

    _vp_matrix = _proj_matrix * _view_matrix;
    extractFrustumPlanes();
  }

  void Camera3D::extractFrustumPlanes() const
  {
    const float* m = _vp_matrix.m;

    auto setPlane = [this](uint8_t idx, float a, float b, float c, float d)
    {
      const float len = sqrtf(a * a + b * b + c * c);
      if (len > 1e-8f)
      {
        const float inv = 1.0f / len;
        _frustum[idx].normal = {a * inv, b * inv, c * inv};
        _frustum[idx].dist = d * inv;
      }
    };

    // Метод Gribb-Hartmann для column-major матриці ViewProjection
    setPlane(0, m[3] + m[0], m[7] + m[4], m[11] + m[8], m[15] + m[12]);   // Left
    setPlane(1, m[3] - m[0], m[7] - m[4], m[11] - m[8], m[15] - m[12]);   // Right
    setPlane(2, m[3] + m[1], m[7] + m[5], m[11] + m[9], m[15] + m[13]);   // Bottom
    setPlane(3, m[3] - m[1], m[7] - m[5], m[11] - m[9], m[15] - m[13]);   // Top
    setPlane(4, m[3] + m[2], m[7] + m[6], m[11] + m[10], m[15] + m[14]);  // Near
    setPlane(5, m[3] - m[2], m[7] - m[6], m[11] - m[10], m[15] - m[14]);  // Far
  }
}  // namespace pixeler
