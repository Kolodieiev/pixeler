#pragma once

#include "Mat4.h"
#include "Vec3.h"

namespace pixeler
{
  /**
   * @brief Зберігає просторове положення, поворот (кути Ейлера в градусах) та масштаб 3D-об'єкта.
   * Матриця перетворення кешується та перераховується ліниво лише після змін.
   */
  class Transform3D
  {
  public:
    Transform3D() = default;

    /**
     * @brief Встановлює позицію об'єкта.
     *
     * @param pos Нова позиція.
     */
    void setPosition(const Vec3& pos);

    /**
     * @brief Встановлює позицію об'єкта за окремими координатами.
     *
     * @param x Координата X.
     * @param y Координата Y.
     * @param z Координата Z.
     */
    void setPosition(float x, float y, float z);

    /**
     * @brief Зміщує об'єкт на заданий вектор.
     *
     * @param delta Вектор зміщення.
     */
    void translate(const Vec3& delta);

    /**
     * @brief Повертає поточну позицію об'єкта.
     *
     * @return const Vec3& Посилання на позицію.
     */
    const Vec3& getPosition() const;

    /**
     * @brief Встановлює кути повороту об'єкта в градусах (x = pitch, y = yaw, z = roll).
     *
     * @param rot_deg Кути повороту в градусах.
     */
    void setRotation(const Vec3& rot_deg);

    /**
     * @brief Встановлює кути повороту об'єкта за осями в градусах.
     *
     * @param pitch_deg Нахил вперед/назад (навколо X).
     * @param yaw_deg Поворот вліво/вправо (навколо Y).
     * @param roll_deg Крен (навколо Z).
     */
    void setRotation(float pitch_deg, float yaw_deg, float roll_deg);

    /**
     * @brief Додає зміну кутів повороту в градусах.
     *
     * @param delta_deg Дельта кутів у градусах.
     */
    void rotate(const Vec3& delta_deg);

    /**
     * @brief Повертає поточні кути повороту в градусах.
     *
     * @return const Vec3& Посилання на кути повороту.
     */
    const Vec3& getRotation() const;

    /**
     * @brief Встановлює масштаб по кожній осі.
     *
     * @param scl Вектор масштабу.
     */
    void setScale(const Vec3& scl);

    /**
     * @brief Встановлює однаковий масштаб по всіх трьох осях.
     *
     * @param uniform_scale Коефіцієнт масштабування.
     */
    void setScale(float uniform_scale);

    /**
     * @brief Повертає поточний масштаб об'єкта.
     *
     * @return const Vec3& Посилання на вектор масштабу.
     */
    const Vec3& getScale() const;

    /**
     * @brief Орієнтує об'єкт так, щоб його вісь вперед (-Z) вказувала на цільову точку.
     *
     * @param target Цільова точка у просторі.
     */
    void lookAt(const Vec3& target);

    /**
     * @brief Повертає одиничний вектор напрямку вперед (-Z) з урахуванням повороту.
     *
     * @return Vec3 Напрямок вперед.
     */
    Vec3 getForward() const;

    /**
     * @brief Повертає одиничний вектор напрямку вправо (+X) з урахуванням повороту.
     *
     * @return Vec3 Напрямок вправо.
     */
    Vec3 getRight() const;

    /**
     * @brief Повертає одиничний вектор напрямку вгору (+Y) з урахуванням повороту.
     *
     * @return Vec3 Напрямок вгору.
     */
    Vec3 getUp() const;

    /**
     * @brief Повертає локальну матрицю перетворення (перераховує при потребі).
     *
     * @return const Mat4& Матриця моделі.
     */
    const Mat4& getMatrix() const;

    /**
     * @brief Повертає лічильник версії трансформації, що зростає при кожній зміні.
     *
     * @return uint32_t Номер версії трансформації.
     */
    uint32_t getVersion() const;

  private:
    mutable Mat4 _local_matrix{};
    Vec3 _position{0.0f, 0.0f, 0.0f};
    Vec3 _rotation{0.0f, 0.0f, 0.0f};
    Vec3 _scale{1.0f, 1.0f, 1.0f};
    uint32_t _version{1};
    mutable bool _is_dirty{true};
  };
}  // namespace pixeler
