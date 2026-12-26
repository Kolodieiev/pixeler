#pragma once

#include <cstdint>

#include "../math/AABB.h"
#include "../math/Mat4.h"
#include "../math/Vec3.h"

namespace pixeler
{
  /**
   * @brief Камера 3D-сцени з перспективною проєкцією та 6 площинами відсікання (Frustum).
   */
  class Camera3D
  {
  public:
    Camera3D();

    /**
     * @brief Встановлює світову позицію камери.
     *
     * @param pos Нова позиція.
     */
    void setPosition(const Vec3& pos);

    /**
     * @brief Встановлює світову позицію камери за координатами.
     *
     * @param x Координата X.
     * @param y Координата Y.
     * @param z Координата Z.
     */
    void setPosition(float x, float y, float z);

    /**
     * @brief Зміщує камеру на заданий вектор.
     *
     * @param delta Вектор зміщення.
     */
    void translate(const Vec3& delta);

    /**
     * @brief Повертає поточну позицію камери.
     *
     * @return const Vec3& Позиція камери.
     */
    const Vec3& getPosition() const;

    /**
     * @brief Встановлює кути орієнтації камери в градусах (x = pitch, y = yaw, z = roll).
     * Кут pitch обмежується діапазоном [-89, 89] для уникнення перевороту.
     *
     * @param rot_deg Кути повороту в градусах.
     */
    void setRotation(const Vec3& rot_deg);

    /**
     * @brief Встановлює кути орієнтації камери за осями в градусах.
     *
     * @param pitch_deg Нахил вгору/вниз.
     * @param yaw_deg Поворот вліво/вправо.
     * @param roll_deg Крен.
     */
    void setRotation(float pitch_deg, float yaw_deg, float roll_deg = 0.0f);

    /**
     * @brief Додає зміну кутів повороту камери в градусах.
     *
     * @param delta_deg Дельта кутів.
     */
    void rotate(const Vec3& delta_deg);

    /**
     * @brief Повертає поточні кути повороту камери в градусах.
     *
     * @return const Vec3& Кути повороту.
     */
    const Vec3& getRotation() const;

    /**
     * @brief Направляє камеру на вказану точку у просторі.
     *
     * @param target Цільова точка.
     */
    void lookAt(const Vec3& target);

    /**
     * @brief Налаштовує параметри перспективної проєкції камери.
     *
     * @param fov_y_deg Вертикальний кут огляду в градусах.
     * @param aspect Співвідношення сторін (ширина / висота).
     * @param near_z Ближня площина відсікання (> 0.01).
     * @param far_z Дальня площина відсікання (> near_z).
     */
    void setPerspective(float fov_y_deg, float aspect, float near_z, float far_z);

    /**
     * @brief Повертає нормалізований напрямок погляду камери.
     *
     * @return Vec3 Вектор вперед.
     */
    Vec3 getForward() const;

    /**
     * @brief Повертає нормалізований напрямок вправо від камери.
     *
     * @return Vec3 Вектор вправо.
     */
    Vec3 getRight() const;

    /**
     * @brief Повертає нормалізований напрямок вгору від камери.
     *
     * @return Vec3 Вектор вгору.
     */
    Vec3 getUp() const;

    /**
     * @brief Повертає матрицю виду (View), перераховуючи за потреби.
     *
     * @return const Mat4& Матриця виду.
     */
    const Mat4& getViewMatrix() const;

    /**
     * @brief Повертає матрицю проєкції (Projection), перераховуючи за потреби.
     *
     * @return const Mat4& Матриця проєкції.
     */
    const Mat4& getProjMatrix() const;

    /**
     * @brief Повертає комбіновану матрицю Projection * View.
     *
     * @return const Mat4& Матриця ViewProjection.
     */
    const Mat4& getViewProjMatrix() const;

    /**
     * @brief Повертає відстань до ближньої площини відсікання.
     *
     * @return float Значення near_z.
     */
    float getNearZ() const;

    /**
     * @brief Повертає відстань до дальньої площини відсікання.
     *
     * @return float Значення far_z.
     */
    float getFarZ() const;

    /**
     * @brief Повертає вертикальний кут огляду в градусах.
     *
     * @return float Кут FOV.
     */
    float getFovDeg() const;

    /**
     * @brief Перевіряє, чи потрапляє сфера хоча б частково у піраміду видимості (Frustum).
     *
     * @param center Центр сфери у світових координатах.
     * @param radius Радіус сфери.
     * @return true - Якщо сфера видима. false - Якщо повністю за межами камери.
     */
    bool isSphereInFrustum(const Vec3& center, float radius) const;

    /**
     * @brief Перевіряє, чи потрапляє світовий AABB хоча б частково у піраміду видимості.
     *
     * @param box Світовий AABB.
     * @return true - Якщо AABB видимий. false - Якщо повністю за межами камери.
     */
    bool isAABBInFrustum(const AABB& box) const;

    /**
     * @brief Проєктує світову 3D-точку в екранні піксельні координати.
     *
     * @param world_pos Точка у світі.
     * @param view_w Ширина в'юпорту в пікселях.
     * @param view_h Висота в'юпорту в пікселях.
     * @param[out] out_x Екранна X-координата.
     * @param[out] out_y Екранна Y-координата.
     * @return true - Якщо точка знаходиться перед камерою. false - Якщо позаду камери.
     */
    bool worldToScreen(const Vec3& world_pos, int16_t view_w, int16_t view_h, int16_t& out_x, int16_t& out_y) const;

    /**
     * @brief Будує нормалізований напрямок променя зі світу через вказаний піксель екрана.
     *
     * @param screen_x X-координата пікселя.
     * @param screen_y Y-координата пікселя.
     * @param view_w Ширина в'юпорту.
     * @param view_h Висота в'юпорту.
     * @return Vec3 Нормалізований вектор напрямку променя.
     */
    Vec3 screenToRay(int16_t screen_x, int16_t screen_y, int16_t view_w, int16_t view_h) const;

  private:
    struct FrustumPlane
    {
      Vec3 normal{};
      float dist{0.0f};
    };

    void updateMatrices() const;
    void extractFrustumPlanes() const;

  private:
    mutable Mat4 _view_matrix{};
    mutable Mat4 _proj_matrix{};
    mutable Mat4 _vp_matrix{};
    mutable FrustumPlane _frustum[6]{};

    Vec3 _position{0.0f, 2.0f, 5.0f};
    Vec3 _rotation{0.0f, 0.0f, 0.0f};

    float _fov_deg{60.0f};
    float _aspect{0.75f};
    float _near_z{0.2f};
    float _far_z{120.0f};

    mutable bool _view_dirty{true};
    mutable bool _proj_dirty{true};
  };
}  // namespace pixeler
