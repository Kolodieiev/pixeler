#pragma once

#include <cmath>

namespace pixeler
{
  /**
   * @brief Тривимірний вектор одинарної точності (позиція, напрямок, нормаль, масштаб).
   * Система координат: Right-Handed Y-Up (+X вправо, +Y вгору, -Z вперед).
   */
  struct Vec3
  {
    float x{0.0f};
    float y{0.0f};
    float z{0.0f};

    constexpr Vec3() = default;

    constexpr Vec3(float x_val, float y_val, float z_val)
        : x{x_val},
          y{y_val},
          z{z_val} {}

    /**
     * @brief Повертає протилежний вектор.
     *
     * @return Vec3 Інвертований вектор.
     */
    constexpr Vec3 operator-() const
    {
      return {-x, -y, -z};
    }

    /**
     * @brief Додає два вектори покомпонентно.
     *
     * @param rhs Правий операнд.
     * @return Vec3 Сума векторів.
     */
    constexpr Vec3 operator+(const Vec3& rhs) const
    {
      return {x + rhs.x, y + rhs.y, z + rhs.z};
    }

    /**
     * @brief Віднімає вектор rhs від поточного.
     *
     * @param rhs Правий операнд.
     * @return Vec3 Різниця векторів.
     */
    constexpr Vec3 operator-(const Vec3& rhs) const
    {
      return {x - rhs.x, y - rhs.y, z - rhs.z};
    }

    /**
     * @brief Масштабує вектор на скаляр.
     *
     * @param scalar Множник.
     * @return Vec3 Масштабований вектор.
     */
    constexpr Vec3 operator*(float scalar) const
    {
      return {x * scalar, y * scalar, z * scalar};
    }

    /**
     * @brief Покомпонентне множення двох векторів.
     *
     * @param rhs Правий операнд.
     * @return Vec3 Покомпонентний добуток.
     */
    constexpr Vec3 operator*(const Vec3& rhs) const
    {
      return {x * rhs.x, y * rhs.y, z * rhs.z};
    }

    /**
     * @brief Ділить вектор на скаляр.
     *
     * @param scalar Дільник (не повинен дорівнювати нулю).
     * @return Vec3 Поділений вектор.
     */
    constexpr Vec3 operator/(float scalar) const
    {
      const float inv = 1.0f / scalar;
      return {x * inv, y * inv, z * inv};
    }

    /**
     * @brief Додає інший вектор до поточного.
     *
     * @param rhs Вектор для додавання.
     * @return Vec3& Посилання на поточний вектор.
     */
    Vec3& operator+=(const Vec3& rhs)
    {
      x += rhs.x;
      y += rhs.y;
      z += rhs.z;
      return *this;
    }

    /**
     * @brief Віднімає інший вектор від поточного.
     *
     * @param rhs Вектор для віднімання.
     * @return Vec3& Посилання на поточний вектор.
     */
    Vec3& operator-=(const Vec3& rhs)
    {
      x -= rhs.x;
      y -= rhs.y;
      z -= rhs.z;
      return *this;
    }

    /**
     * @brief Масштабує поточний вектор на скаляр.
     *
     * @param scalar Множник.
     * @return Vec3& Посилання на поточний вектор.
     */
    Vec3& operator*=(float scalar)
    {
      x *= scalar;
      y *= scalar;
      z *= scalar;
      return *this;
    }

    /**
     * @brief Обчислює скалярний добуток (dot product) з іншим вектором.
     *
     * @param rhs Інший вектор.
     * @return float Скалярний добуток.
     */
    constexpr float dot(const Vec3& rhs) const
    {
      return x * rhs.x + y * rhs.y + z * rhs.z;
    }

    /**
     * @brief Обчислює векторний добуток (cross product) з іншим вектором.
     *
     * @param rhs Інший вектор.
     * @return Vec3 Вектор, перпендикулярний обом операндам.
     */
    constexpr Vec3 cross(const Vec3& rhs) const
    {
      return {
          y * rhs.z - z * rhs.y,
          z * rhs.x - x * rhs.z,
          x * rhs.y - y * rhs.x};
    }

    /**
     * @brief Обчислює квадрат довжини вектора без квадратного кореня.
     *
     * @return float Квадрат довжини.
     */
    constexpr float lengthSq() const
    {
      return x * x + y * y + z * z;
    }

    /**
     * @brief Обчислює довжину вектора.
     *
     * @return float Довжина вектора.
     */
    float length() const
    {
      return sqrtf(x * x + y * y + z * z);
    }

    /**
     * @brief Повертає нормалізовану копію вектора (довжиною 1).
     * Для майже нульового вектора повертає (0, 0, 0).
     *
     * @return Vec3 Нормалізований вектор.
     */
    Vec3 normalized() const
    {
      const float len_sq = lengthSq();
      if (len_sq <= 1e-12f)
        return {0.0f, 0.0f, 0.0f};

      const float inv_len = 1.0f / sqrtf(len_sq);
      return {x * inv_len, y * inv_len, z * inv_len};
    }

    /**
     * @brief Обчислює квадрат відстані до іншої точки.
     *
     * @param other Інша точка.
     * @return float Квадрат відстані.
     */
    constexpr float distSq(const Vec3& other) const
    {
      const float dx = x - other.x;
      const float dy = y - other.y;
      const float dz = z - other.z;
      return dx * dx + dy * dy + dz * dz;
    }

    /**
     * @brief Обчислює відстань до іншої точки.
     *
     * @param other Інша точка.
     * @return float Відстань.
     */
    float dist(const Vec3& other) const
    {
      return sqrtf(distSq(other));
    }

    /**
     * @brief Виконує лінійну інтерполяцію між двома векторами.
     *
     * @param a Початковий вектор (t = 0).
     * @param b Кінцевий вектор (t = 1).
     * @param t Коефіцієнт інтерполяції.
     * @return Vec3 Інтерпольований вектор.
     */
    static constexpr Vec3 lerp(const Vec3& a, const Vec3& b, float t)
    {
      return {
          a.x + (b.x - a.x) * t,
          a.y + (b.y - a.y) * t,
          a.z + (b.z - a.z) * t};
    }

    /**
     * @brief Повертає одиничний вектор напрямку вгору (+Y).
     *
     * @return Vec3 (0, 1, 0).
     */
    static constexpr Vec3 up()
    {
      return {0.0f, 1.0f, 0.0f};
    }

    /**
     * @brief Повертає одиничний вектор напрямку вперед (-Z).
     *
     * @return Vec3 (0, 0, -1).
     */
    static constexpr Vec3 forward()
    {
      return {0.0f, 0.0f, -1.0f};
    }

    /**
     * @brief Повертає одиничний вектор напрямку вправо (+X).
     *
     * @return Vec3 (1, 0, 0).
     */
    static constexpr Vec3 right()
    {
      return {1.0f, 0.0f, 0.0f};
    }
  };
}  // namespace pixeler
