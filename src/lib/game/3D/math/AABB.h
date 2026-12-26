#pragma once

#include <cmath>

#include "Mat4.h"
#include "Vec3.h"

namespace pixeler
{
  /**
   * @brief Паралелепіпед, вирівняний за осями координат (Axis-Aligned Bounding Box).
   * Використовується для швидкої перевірки колізій та відсікання об'єктів поза камерою.
   */
  struct AABB
  {
    Vec3 min{0.0f, 0.0f, 0.0f};
    Vec3 max{0.0f, 0.0f, 0.0f};

    constexpr AABB() = default;

    constexpr AABB(const Vec3& min_pt, const Vec3& max_pt)
        : min{min_pt},
          max{max_pt} {}

    /**
     * @brief Повертає центр паралелепіпеда.
     *
     * @return Vec3 Координати центру.
     */
    constexpr Vec3 getCenter() const
    {
      return {(min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f, (min.z + max.z) * 0.5f};
    }

    /**
     * @brief Повертає половини розмірів (extents) по кожній осі.
     *
     * @return Vec3 Половини розмірів.
     */
    constexpr Vec3 getExtents() const
    {
      return {(max.x - min.x) * 0.5f, (max.y - min.y) * 0.5f, (max.z - min.z) * 0.5f};
    }

    /**
     * @brief Перевіряє, чи міститься точка всередині або на межі AABB.
     *
     * @param p Точка у просторі.
     * @return true - Якщо точка всередині AABB. false - Інакше.
     */
    constexpr bool containsPoint(const Vec3& p) const
    {
      return p.x >= min.x && p.x <= max.x &&
          p.y >= min.y && p.y <= max.y &&
          p.z >= min.z && p.z <= max.z;
    }

    /**
     * @brief Перевіряє перетин з іншим AABB.
     *
     * @param other Інший AABB.
     * @return true - Якщо паралелепіпеди перетинаються. false - Інакше.
     */
    constexpr bool intersectsAABB(const AABB& other) const
    {
      return min.x <= other.max.x && max.x >= other.min.x &&
          min.y <= other.max.y && max.y >= other.min.y &&
          min.z <= other.max.z && max.z >= other.min.z;
    }

    /**
     * @brief Перевіряє перетин AABB зі сферою.
     *
     * @param center Центр сфери.
     * @param radius Радіус сфери.
     * @return true - Якщо є перетин. false - Інакше.
     */
    bool intersectsSphere(const Vec3& center, float radius) const
    {
      const float cx = fmaxf(min.x, fminf(center.x, max.x));
      const float cy = fmaxf(min.y, fminf(center.y, max.y));
      const float cz = fmaxf(min.z, fminf(center.z, max.z));

      const float dx = center.x - cx;
      const float dy = center.y - cy;
      const float dz = center.z - cz;

      return (dx * dx + dy * dy + dz * dz) <= (radius * radius);
    }

    /**
     * @brief Перевіряє перетин променя з AABB методом Slab.
     *
     * @param origin Початкова точка променя.
     * @param dir Нормалізований вектор напрямку променя.
     * @param max_dist Максимальна дальність перевірки.
     * @param[out] out_dist Відстань до точки входу променя в AABB (якщо є перетин).
     * @return true - Якщо промінь перетинає AABB у межах [0, max_dist]. false - Інакше.
     */
    bool intersectsRay(const Vec3& origin, const Vec3& dir, float max_dist, float& out_dist) const
    {
      float t_min = 0.0f;
      float t_max = max_dist;

      const float orig[3] = {origin.x, origin.y, origin.z};
      const float d[3] = {dir.x, dir.y, dir.z};
      const float b_min[3] = {min.x, min.y, min.z};
      const float b_max[3] = {max.x, max.y, max.z};

      for (int i = 0; i < 3; ++i)
      {
        if (fabsf(d[i]) < 1e-8f)
        {
          if (orig[i] < b_min[i] || orig[i] > b_max[i])
            return false;
        }
        else
        {
          const float inv_d = 1.0f / d[i];
          float t1 = (b_min[i] - orig[i]) * inv_d;
          float t2 = (b_max[i] - orig[i]) * inv_d;

          if (t1 > t2)
          {
            const float tmp = t1;
            t1 = t2;
            t2 = tmp;
          }

          if (t1 > t_min)
            t_min = t1;

          if (t2 < t_max)
            t_max = t2;

          if (t_min > t_max)
            return false;
        }
      }

      out_dist = t_min;
      return true;
    }

    /**
     * @brief Обчислює новий AABB після трансформації матрицею моделі (метод Arvo).
     *
     * @param mat Матриця перетворення.
     * @return AABB Світовий AABB, що охоплює трансформований об'єкт.
     */
    AABB transformed(const Mat4& mat) const
    {
      const Vec3 center = getCenter();
      const Vec3 extents = getExtents();

      const Vec3 new_center = mat.transformPoint(center);

      const float ex = fabsf(mat.m[0]) * extents.x + fabsf(mat.m[4]) * extents.y + fabsf(mat.m[8]) * extents.z;
      const float ey = fabsf(mat.m[1]) * extents.x + fabsf(mat.m[5]) * extents.y + fabsf(mat.m[9]) * extents.z;
      const float ez = fabsf(mat.m[2]) * extents.x + fabsf(mat.m[6]) * extents.y + fabsf(mat.m[10]) * extents.z;

      return {
          {new_center.x - ex, new_center.y - ey, new_center.z - ez},
          {new_center.x + ex, new_center.y + ey, new_center.z + ez}};
    }
  };
}  // namespace pixeler
