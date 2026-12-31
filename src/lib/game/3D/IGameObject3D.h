#pragma once

#include <cstdint>

#include "../DataStream.h"
#include "../sound/SfxPlayer.h"
#include "defines.h"
#include "math/AABB.h"
#include "math/Transform3D.h"
#include "mesh/MeshState.h"
#include "mesh/MeshTemplate.h"
#include "mesh/PhysicsState3D.h"

namespace pixeler
{
  class IGameScene3D;

  /**
   * @brief Базовий абстрактний клас 3D ігрового об'єкта.
   * Аналог IGameObject2D із 2D-рушія.
   */
  class IGameObject3D
  {
  public:
    IGameObject3D(const IGameObject3D& rhs) = delete;
    IGameObject3D& operator=(const IGameObject3D& rhs) = delete;

    IGameObject3D(uint32_t id, uint16_t type_id, IGameScene3D& game_scene, SfxPlayer& audio);
    virtual ~IGameObject3D() = 0;

    /**
     * @brief Повертає реальний розмір даних об'єкта, які будуть серіалізовані.
     *
     * @return size_t Розмір даних у байтах.
     */
    virtual size_t getDataSize() const = 0;

    /**
     * @brief Серіалізує об'єкт у DataStream.
     *
     * @param ds Потік даних для запису.
     */
    virtual void serialize(DataStream& ds) const = 0;

    /**
     * @brief Десеріалізує об'єкт із DataStream.
     *
     * @param ds Потік даних для читання.
     */
    virtual void deserialize(DataStream& ds) = 0;

    /**
     * @brief Повертає унікальний ідентифікатор об'єкта.
     *
     * @return uint32_t Ідентифікатор об'єкта.
     */
    uint32_t getID() const;

    /**
     * @brief Повертає ідентифікатор типу об'єкта (заміна RTTI/instanceof).
     *
     * @return uint16_t Ідентифікатор типу.
     */
    uint16_t getTypeID() const;

    /**
     * @brief Встановлює локальну позицію об'єкта.
     *
     * @param pos Нова позиція.
     */
    void setPos(const Vec3& pos);

    /**
     * @brief Встановлює локальну позицію об'єкта за координатами.
     *
     * @param x Координата X.
     * @param y Координата Y.
     * @param z Координата Z.
     */
    void setPos(float x, float y, float z);

    /**
     * @brief Повертає локальну позицію об'єкта.
     *
     * @return const Vec3& Позиція об'єкта.
     */
    const Vec3& getPos() const;

    /**
     * @brief Повертає посилання на Transform3D для керування позицією, поворотом і масштабом.
     *
     * @return Transform3D& Посилання на трансформацію.
     */
    Transform3D& getTransform();

    /**
     * @brief Повертає константне посилання на Transform3D.
     *
     * @return const Transform3D& Константне посилання на трансформацію.
     */
    const Transform3D& getTransform() const;

    /**
     * @brief Прикріплює об'єкт до батьківського об'єкта (опціональна ієрархія).
     * Передайте nullptr для відкріплення.
     *
     * @param parent Вказівник на батьківський об'єкт або nullptr.
     */
    void setParent(IGameObject3D* parent);

    /**
     * @brief Повертає батьківський об'єкт або nullptr.
     *
     * @return IGameObject3D* Вказівник на батька.
     */
    IGameObject3D* getParent() const;

    /**
     * @brief Повертає світову матрицю перетворення з урахуванням батьківської ієрархії.
     *
     * @return Mat4 Світова матриця моделі.
     */
    Mat4 getWorldMatrix() const;

    /**
     * @brief Повертає світовий AABB об'єкта (колайдер або межі мешу).
     *
     * @return AABB Світовий обмежуючий паралелепіпед.
     */
    AABB getWorldAABB() const;

    /**
     * @brief Обчислює центр і радіус сферичного колайдера у світових координатах.
     *
     * @param[out] out_center Центр сфери у світі.
     * @param[out] out_radius Радіус сфери з урахуванням масштабу.
     */
    void getWorldSphere(Vec3& out_center, float& out_radius) const;

  protected:
    /**
     * @brief Оновлює стан об'єкта. Викликається автоматично сценою кожен кадр.
     */
    virtual void __update() = 0;

    /**
     * @brief Подає меш об'єкта до рендерера сцени. Може бути перевизначено.
     */
    virtual void __onDraw();

    /**
     * @brief Перевіряє перетин об'єкта з точкою.
     *
     * @param pt Точка у світових координатах.
     * @param rigid_only Якщо true, перевіряються лише об'єкти з is_rigid == true.
     * @return true - Якщо точка всередині AABB об'єкта. false - Інакше.
     */
    bool hasIntersectWithPoint(const Vec3& pt, bool rigid_only = false) const;

    /**
     * @brief Перевіряє перетин об'єкта зі світовим AABB.
     *
     * @param box Світовий AABB.
     * @param rigid_only Якщо true, перевіряються лише об'єкти з is_rigid == true.
     * @return true - Якщо є перетин. false - Інакше.
     */
    bool hasIntersectWithBox(const AABB& box, bool rigid_only = false) const;

    /**
     * @brief Перевіряє перетин об'єкта зі сферою.
     *
     * @param center Центр сфери.
     * @param radius Радіус сфери.
     * @param rigid_only Якщо true, перевіряються лише об'єкти з is_rigid == true.
     * @return true - Якщо є перетин. false - Інакше.
     */
    bool hasIntersectWithSphere(const Vec3& center, float radius, bool rigid_only = false) const;

    /**
     * @brief Перевіряє перетин з іншим 3D-об'єктом.
     *
     * @param other Інший об'єкт.
     * @param rigid_only Якщо true, обидва об'єкти повинні мати is_rigid == true.
     * @return true - Якщо об'єкти перетинаються. false - Інакше.
     */
    bool hasIntersectWithObject(const IGameObject3D& other, bool rigid_only = false) const;

    /**
     * @brief Обчислює відстань від позиції об'єкта до вказаної точки.
     *
     * @param pt Цільова точка.
     * @return float Відстань.
     */
    float calcDistToPoint(const Vec3& pt) const;

    /**
     * @brief Перевіряє, чи знаходиться точка в межах заданої відстані без квадратного кореня.
     *
     * @param pt Цільова точка.
     * @param distance Максимальна відстань.
     * @return true - Якщо точка в межах distance. false - Інакше.
     */
    bool isWithinDistance(const Vec3& pt, float distance) const;

    /**
     * @brief Переміщує об'єкт у напрямку вказаної точки на задану довжину кроку.
     *
     * @param target Цільова точка.
     * @param step_dist Довжина кроку.
     */
    void stepToPoint(const Vec3& target, float step_dist);

    /**
     * @brief Орієнтує об'єкт у напрямку вказаної точки.
     *
     * @param target Цільова точка.
     */
    void lookAt(const Vec3& target);

    /**
     * @brief Перевіряє, чи може об'єкт піднятися в точку (target_x, target_z) на рельєфі сцени з урахуванням _physics.max_slope_deg.
     *
     * @param target_x Цільова координата X.
     * @param target_z Цільова координата Z.
     * @return true - Якщо підйом дозволено (або рельєф/обмеження не задано). false - Якщо схил занадто крутий.
     */
    bool canMoveToOnTerrain(float target_x, float target_z) const;

    /**
     * @brief Встановлює варіант мешу із зареєстрованого MeshTemplate.
     *
     * @param mesh_variant_id Індекс варіанта мешу.
     */
    void setMeshVariant(uint8_t mesh_variant_id);

    /**
     * @brief Встановлює варіант матеріалу із зареєстрованого MeshTemplate.
     *
     * @param mat_variant_id Індекс варіанта матеріалу.
     */
    void setMaterialVariant(uint8_t mat_variant_id);

    /**
     * @brief Встановлює варіант локального колайдера із зареєстрованого MeshTemplate.
     *
     * @param collider_variant_id Індекс варіанта колайдера.
     */
    void setColliderVariant(uint8_t collider_variant_id);

  private:
    friend class IGameScene3D;
    uint32_t getWorldVersion() const;
    const Mat4& getCachedWorldMatrix() const;

  protected:
    Transform3D _transform{};  // Позиція, поворот і масштаб об'єкта
    MeshState _mesh{};         // Стан відображення мешу
    IGameScene3D& _scene;      // Ігрова сцена-власник
    SfxPlayer& _sfx_player;    // Плеєр звукових ефектів

  private:
    mutable Mat4 _world_matrix_cache{};
    mutable AABB _world_aabb_cache{};
    const MeshTemplate* _mesh_tmpl{nullptr};  // Спільний шаблон ресурсів для _TYPE_ID
    const AABB* _local_collider{nullptr};     // Локальний бокс колізій із шаблону
    IGameObject3D* _parent{nullptr};          // Опціональний батьківський об'єкт
    mutable const Mesh3D* _cached_aabb_mesh{nullptr};
    mutable const AABB* _cached_aabb_collider{nullptr};
    mutable uint32_t _cached_mat_ver{0};
    mutable uint32_t _cached_aabb_ver{0};

  protected:
    const uint32_t _OBJ_ID;  // Унікальний ідентифікатор об'єкта

    PhysicsState3D _physics{};  // Стан фізичних властивостей

    const uint16_t _TYPE_ID{0};  // Ідентифікатор типу об'єкта
    uint16_t _trigger_ID{0};     // Ідентифікатор тригера

    bool _is_triggered{false};  // Прапор спрацювання тригера
    bool _is_alive{true};       // Прапор існування об'єкта
  };
}  // namespace pixeler
