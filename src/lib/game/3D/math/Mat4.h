#pragma once

#include <cstdint>

#include "Vec3.h"

namespace pixeler
{
  /**
   * @brief Чотирикомпонентний однорідний вектор для кліп-простору (x, y, z, w).
   */
  struct Vec4
  {
    float x{0.0f};
    float y{0.0f};
    float z{0.0f};
    float w{1.0f};

    constexpr Vec4() = default;

    constexpr Vec4(float x_val, float y_val, float z_val, float w_val)
        : x{x_val},
          y{y_val},
          z{z_val},
          w{w_val} {}

    constexpr Vec4(const Vec3& v, float w_val)
        : x{v.x},
          y{v.y},
          z{v.z},
          w{w_val} {}
  };

  /**
   * @brief Матриця 4x4 одинарної точності у column-major порядку (стандарт OpenGL/GLM).
   * Елемент у стовпці col та рядку row знаходиться за індексом m[col * 4 + row].
   */
  struct Mat4
  {
    float m[16]{
        1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f};

    /**
     * @brief Повертає одиничну матрицю.
     *
     * @return Mat4 Одинична матриця.
     */
    static Mat4 identity();

    /**
     * @brief Створює матрицю переносу (зміщення).
     *
     * @param pos Вектор зміщення.
     * @return Mat4 Матриця переносу.
     */
    static Mat4 translation(const Vec3& pos);

    /**
     * @brief Створює матрицю масштабування.
     *
     * @param scl Коефіцієнти масштабу по осях X, Y, Z.
     * @return Mat4 Матриця масштабування.
     */
    static Mat4 scale(const Vec3& scl);

    /**
     * @brief Створює матрицю повороту навколо осі X (Pitch).
     *
     * @param rad Кут повороту в радіанах.
     * @return Mat4 Матриця повороту.
     */
    static Mat4 rotationX(float rad);

    /**
     * @brief Створює матрицю повороту навколо осі Y (Yaw).
     *
     * @param rad Кут повороту в радіанах.
     * @return Mat4 Матриця повороту.
     */
    static Mat4 rotationY(float rad);

    /**
     * @brief Створює матрицю повороту навколо осі Z (Roll).
     *
     * @param rad Кут повороту в радіанах.
     * @return Mat4 Матриця повороту.
     */
    static Mat4 rotationZ(float rad);

    /**
     * @brief Створює комбіновану матрицю моделі T * Ry(yaw) * Rx(pitch) * Rz(roll) * S.
     *
     * @param pos Позиція об'єкта.
     * @param rot_deg Кути Ейлера в градусах (x = pitch, y = yaw, z = roll).
     * @param scl Масштаб об'єкта.
     * @return Mat4 Матриця перетворення моделі.
     */
    static Mat4 trs(const Vec3& pos, const Vec3& rot_deg, const Vec3& scl);

    /**
     * @brief Створює матрицю виду (View) для правосторонньої камери.
     *
     * @param eye Позиція камери у світі.
     * @param target Точка, на яку дивиться камера.
     * @param up Вектор напрямку «вгору».
     * @return Mat4 Матриця виду.
     */
    static Mat4 lookAt(const Vec3& eye, const Vec3& target, const Vec3& up);

    /**
     * @brief Створює матрицю перспективної проєкції (Right-Handed, OpenGL NDC [-1, 1]).
     *
     * @param fov_y_deg Вертикальний кут огляду в градусах.
     * @param aspect Співвідношення сторін (ширина / висота).
     * @param near_z Ближня площина відсікання (> 0).
     * @param far_z Дальня площина відсікання (> near_z).
     * @return Mat4 Матриця проєкції.
     */
    static Mat4 perspective(float fov_y_deg, float aspect, float near_z, float far_z);

    /**
     * @brief Перемножає поточну матрицю на rhs (this * rhs).
     *
     * @param rhs Права матриця.
     * @return Mat4 Добуток матриць.
     */
    Mat4 operator*(const Mat4& rhs) const;

    /**
     * @brief Трансформує 3D-точку (із w = 1, враховуючи перенос).
     *
     * @param p Вхідна точка.
     * @return Vec3 Трансформована точка.
     */
    Vec3 transformPoint(const Vec3& p) const;

    /**
     * @brief Трансформує 3D-напрямок або нормаль (із w = 0, без переносу).
     *
     * @param dir Вхідний напрямок.
     * @return Vec3 Трансформований напрямок.
     */
    Vec3 transformDir(const Vec3& dir) const;

    /**
     * @brief Трансформує 3D-точку в однорідні координати кліп-простору (x, y, z, w).
     *
     * @param p Вхідна точка.
     * @return Vec4 Координати у кліп-просторі.
     */
    Vec4 transformToClip(const Vec3& p) const;
  };
}  // namespace pixeler
