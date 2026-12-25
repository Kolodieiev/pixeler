#pragma once

#include <cmath>

namespace pixeler
{
  /**
   * @brief Двовимірний вектор одинарної точності (UV-координати, екранні зміщення).
   */
  struct Vec2
  {
    float x{0.0f};
    float y{0.0f};

    constexpr Vec2() = default;

    constexpr Vec2(float x_val, float y_val)
        : x{x_val},
          y{y_val} {}

    /**
     * @brief Додає два вектори покомпонентно.
     *
     * @param rhs Правий операнд.
     * @return Vec2 Сума векторів.
     */
    constexpr Vec2 operator+(const Vec2& rhs) const
    {
      return {x + rhs.x, y + rhs.y};
    }

    /**
     * @brief Віднімає вектор rhs від поточного.
     *
     * @param rhs Правий операнд.
     * @return Vec2 Різниця векторів.
     */
    constexpr Vec2 operator-(const Vec2& rhs) const
    {
      return {x - rhs.x, y - rhs.y};
    }

    /**
     * @brief Масштабує вектор на скаляр.
     *
     * @param scalar Множник.
     * @return Vec2 Масштабований вектор.
     */
    constexpr Vec2 operator*(float scalar) const
    {
      return {x * scalar, y * scalar};
    }

    /**
     * @brief Додає інший вектор до поточного.
     *
     * @param rhs Вектор для додавання.
     * @return Vec2& Посилання на поточний вектор.
     */
    Vec2& operator+=(const Vec2& rhs)
    {
      x += rhs.x;
      y += rhs.y;
      return *this;
    }

    /**
     * @brief Віднімає інший вектор від поточного.
     *
     * @param rhs Вектор для віднімання.
     * @return Vec2& Посилання на поточний вектор.
     */
    Vec2& operator-=(const Vec2& rhs)
    {
      x -= rhs.x;
      y -= rhs.y;
      return *this;
    }

    /**
     * @brief Обчислює квадрат довжини вектора без квадратного кореня.
     *
     * @return float Квадрат довжини.
     */
    constexpr float lengthSq() const
    {
      return x * x + y * y;
    }

    /**
     * @brief Обчислює довжину вектора.
     *
     * @return float Довжина вектора.
     */
    float length() const
    {
      return sqrtf(x * x + y * y);
    }

    /**
     * @brief Виконує лінійну інтерполяцію між двома векторами.
     *
     * @param a Початковий вектор (t = 0).
     * @param b Кінцевий вектор (t = 1).
     * @param t Коефіцієнт інтерполяції.
     * @return Vec2 Інтерпольований вектор.
     */
    static constexpr Vec2 lerp(const Vec2& a, const Vec2& b, float t)
    {
      return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
    }
  };
}  // namespace pixeler
