#include "Mat4.h"

#include <cmath>

namespace pixeler
{
  static constexpr float DEG_TO_RAD_F{0.017453292519943295f};

  Mat4 Mat4::identity()
  {
    return Mat4{};
  }

  Mat4 Mat4::translation(const Vec3& pos)
  {
    Mat4 res{};
    res.m[12] = pos.x;
    res.m[13] = pos.y;
    res.m[14] = pos.z;
    return res;
  }

  Mat4 Mat4::scale(const Vec3& scl)
  {
    Mat4 res{};
    res.m[0] = scl.x;
    res.m[5] = scl.y;
    res.m[10] = scl.z;
    return res;
  }

  Mat4 Mat4::rotationX(float rad)
  {
    Mat4 res{};
    const float c = cosf(rad);
    const float s = sinf(rad);

    res.m[5] = c;
    res.m[6] = s;
    res.m[9] = -s;
    res.m[10] = c;
    return res;
  }

  Mat4 Mat4::rotationY(float rad)
  {
    Mat4 res{};
    const float c = cosf(rad);
    const float s = sinf(rad);

    res.m[0] = c;
    res.m[2] = -s;
    res.m[8] = s;
    res.m[10] = c;
    return res;
  }

  Mat4 Mat4::rotationZ(float rad)
  {
    Mat4 res{};
    const float c = cosf(rad);
    const float s = sinf(rad);

    res.m[0] = c;
    res.m[1] = s;
    res.m[4] = -s;
    res.m[5] = c;
    return res;
  }

  Mat4 Mat4::trs(const Vec3& pos, const Vec3& rot_deg, const Vec3& scl)
  {
    const float px = rot_deg.x * DEG_TO_RAD_F;
    const float py = rot_deg.y * DEG_TO_RAD_F;
    const float pz = rot_deg.z * DEG_TO_RAD_F;

    const float cx = cosf(px);
    const float sx = sinf(px);
    const float cy = cosf(py);
    const float sy = sinf(py);
    const float cz = cosf(pz);
    const float sz = sinf(pz);

    // Пряме обчислення T * Ry(yaw) * Rx(pitch) * Rz(roll) * S без зайвих множень 4x4
    const float r00 = cy * cz + sy * sx * sz;
    const float r01 = cx * sz;
    const float r02 = -sy * cz + cy * sx * sz;

    const float r10 = -cy * sz + sy * sx * cz;
    const float r11 = cx * cz;
    const float r12 = sy * sz + cy * sx * cz;

    const float r20 = sy * cx;
    const float r21 = -sx;
    const float r22 = cy * cx;

    Mat4 res{};
    res.m[0] = r00 * scl.x;
    res.m[1] = r01 * scl.x;
    res.m[2] = r02 * scl.x;
    res.m[3] = 0.0f;

    res.m[4] = r10 * scl.y;
    res.m[5] = r11 * scl.y;
    res.m[6] = r12 * scl.y;
    res.m[7] = 0.0f;

    res.m[8] = r20 * scl.z;
    res.m[9] = r21 * scl.z;
    res.m[10] = r22 * scl.z;
    res.m[11] = 0.0f;

    res.m[12] = pos.x;
    res.m[13] = pos.y;
    res.m[14] = pos.z;
    res.m[15] = 1.0f;

    return res;
  }

  Mat4 Mat4::lookAt(const Vec3& eye, const Vec3& target, const Vec3& up)
  {
    Vec3 f = (target - eye).normalized();
    if (f.lengthSq() <= 1e-12f)
      f = Vec3::forward();

    Vec3 r = f.cross(up);
    if (r.lengthSq() <= 1e-12f)
    {
      const Vec3 fallback_up = (fabsf(f.y) < 0.9f) ? Vec3::up() : Vec3{0.0f, 0.0f, -1.0f};
      r = f.cross(fallback_up);
    }

    r = r.normalized();
    const Vec3 u = r.cross(f);

    Mat4 res{};
    res.m[0] = r.x;
    res.m[4] = r.y;
    res.m[8] = r.z;
    res.m[12] = -r.dot(eye);

    res.m[1] = u.x;
    res.m[5] = u.y;
    res.m[9] = u.z;
    res.m[13] = -u.dot(eye);

    res.m[2] = -f.x;
    res.m[6] = -f.y;
    res.m[10] = -f.z;
    res.m[14] = f.dot(eye);

    res.m[3] = 0.0f;
    res.m[7] = 0.0f;
    res.m[11] = 0.0f;
    res.m[15] = 1.0f;

    return res;
  }

  Mat4 Mat4::perspective(float fov_y_deg, float aspect, float near_z, float far_z)
  {
    const float half_fov_rad = fov_y_deg * 0.5f * DEG_TO_RAD_F;
    const float f = 1.0f / tanf(half_fov_rad);
    const float inv_range = 1.0f / (near_z - far_z);

    Mat4 res{};
    res.m[0] = f / aspect;
    res.m[5] = f;
    res.m[10] = (far_z + near_z) * inv_range;
    res.m[11] = -1.0f;
    res.m[14] = 2.0f * far_z * near_z * inv_range;
    res.m[15] = 0.0f;

    return res;
  }

  Mat4 Mat4::operator*(const Mat4& rhs) const
  {
    Mat4 res{};

    for (uint8_t col = 0; col < 4; ++col)
    {
      const uint8_t c = col * 4;
      const float b0 = rhs.m[c + 0];
      const float b1 = rhs.m[c + 1];
      const float b2 = rhs.m[c + 2];
      const float b3 = rhs.m[c + 3];

      res.m[c + 0] = m[0] * b0 + m[4] * b1 + m[8] * b2 + m[12] * b3;
      res.m[c + 1] = m[1] * b0 + m[5] * b1 + m[9] * b2 + m[13] * b3;
      res.m[c + 2] = m[2] * b0 + m[6] * b1 + m[10] * b2 + m[14] * b3;
      res.m[c + 3] = m[3] * b0 + m[7] * b1 + m[11] * b2 + m[15] * b3;
    }

    return res;
  }

  Vec3 Mat4::transformPoint(const Vec3& p) const
  {
    return {
        m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12],
        m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13],
        m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14]};
  }

  Vec3 Mat4::transformDir(const Vec3& dir) const
  {
    return {
        m[0] * dir.x + m[4] * dir.y + m[8] * dir.z,
        m[1] * dir.x + m[5] * dir.y + m[9] * dir.z,
        m[2] * dir.x + m[6] * dir.y + m[10] * dir.z};
  }

  Vec4 Mat4::transformToClip(const Vec3& p) const
  {
    return {
        m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12],
        m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13],
        m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14],
        m[3] * p.x + m[7] * p.y + m[11] * p.z + m[15]};
  }
}  // namespace pixeler
