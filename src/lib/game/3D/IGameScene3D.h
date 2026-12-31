#pragma once

#include <functional>
#include <span>
#include <unordered_map>
#include <vector>

#include "../sound/SfxPlayer.h"
#include "../ui/IGameMenu.h"
#include "../ui/IGameUI.h"
#include "Diagnostics3D.h"
#include "IGameObject3D.h"
#include "config.hpp"
#include "defines.h"
#include "driver/graphics/DisplayWrapper.h"
#include "driver/input/Input.h"
#include "manager/ResManager.h"
#include "mesh/MeshTemplate.h"
#include "render/Camera3D.h"
#include "render/Light3D.h"
#include "render/Renderer3D.h"
#include "sound/Audio3D.h"
#include "terrain/Terrain3D.h"

namespace pixeler
{
  /**
   * @brief Результат перевірки перетину променя з 3D-об'єктом (Raycast).
   */
  struct RayHit3D
  {
    IGameObject3D* obj{nullptr};  // Знайдений об'єкт
    Vec3 point{};                 // Точка перетину у світових координатах
    float distance{0.0f};         // Відстань від початку променя
  };

  /**
   * @brief Базовий абстрактний клас 3D ігрової сцени.
   * Аналог IGameScene2D із 2D-рушія.
   */
  class IGameScene3D
  {
  public:
    explicit IGameScene3D(DataStream& stored_objs);
    virtual ~IGameScene3D() = 0;

    IGameScene3D(const IGameScene3D& rhs) = delete;
    IGameScene3D& operator=(const IGameScene3D& rhs) = delete;

    /**
     * @brief Оновлює стан сцени, об'єктів та виконує 3D-рендеринг кадру.
     * Викликається контекстом кожен кадр.
     */
    virtual void update() = 0;

    /**
     * @brief У задачі власника виконує функцію одразу, з інших задач
     * додає її до черги для виконання в update() поза паузою.
     *
     * @param task Функція для виконання в потоці сцени.
     * @param timeout_ms Максимальний час очікування вільного місця в черзі (мс).
     * @return true - Якщо функцію виконано або додано до черги. false - Якщо черга переповнена.
     */
    bool post(std::function<void()> task, unsigned long timeout_ms = 0);

    /**
     * @brief Повертає прапор завершення гри.
     *
     * @return true - Якщо гру потрібно завершити. false - Інакше.
     */
    bool isFinished() const;

    /**
     * @brief Повертає прапор готовності сцени до переходу на наступний рівень.
     *
     * @return true - Якщо сцена повинна бути змінена. false - Інакше.
     */
    bool isReleased() const;

    /**
     * @brief Повертає ідентифікатор наступної сцени.
     *
     * @return uint16_t Ідентифікатор сцени.
     */
    uint16_t getNextSceneID() const;

    /**
     * @brief Повертає список усіх об'єктів сцени із заданими ідентифікаторами типів.
     *
     * @param type_IDs Ідентифікатори типів.
     * @param exclude Об'єкт, який потрібно пропустити.
     * @return std::vector<IGameObject3D*> Знайдені об'єкти.
     */
    std::vector<IGameObject3D*> getObjByType(std::span<const uint16_t> type_IDs, const IGameObject3D* exclude = nullptr);

    /**
     * @brief Повертає список об'єктів заданих типів, що перетинаються зі світовим AABB.
     *
     * @param type_IDs Ідентифікатори типів.
     * @param box Світовий AABB.
     * @param exclude Об'єкт, який потрібно пропустити.
     * @return std::vector<IGameObject3D*> Знайдені об'єкти.
     */
    std::vector<IGameObject3D*> getObjByTypeInBox(std::span<const uint16_t> type_IDs, const AABB& box, const IGameObject3D* exclude = nullptr);

    /**
     * @brief Перевіряє наявність об'єкта заданого типу в межах AABB.
     *
     * @param type_IDs Ідентифікатори типів.
     * @param box Світовий AABB.
     * @param exclude Об'єкт, який потрібно пропустити.
     * @return true - Якщо об'єкт знайдено. false - Інакше.
     */
    bool hasObjByTypeInBox(std::span<const uint16_t> type_IDs, const AABB& box, const IGameObject3D* exclude = nullptr);

    /**
     * @brief Повертає список об'єктів заданих типів, що перетинаються зі сферою.
     *
     * @param type_IDs Ідентифікатори типів.
     * @param center Центр сфери.
     * @param radius Радіус сфери.
     * @param exclude Об'єкт, який потрібно пропустити.
     * @return std::vector<IGameObject3D*> Знайдені об'єкти.
     */
    std::vector<IGameObject3D*> getObjByTypeInSphere(std::span<const uint16_t> type_IDs, const Vec3& center, float radius, const IGameObject3D* exclude = nullptr);

    /**
     * @brief Перевіряє наявність об'єкта заданого типу у сфері.
     *
     * @param type_IDs Ідентифікатори типів.
     * @param center Центр сфери.
     * @param radius Радіус сфери.
     * @param exclude Об'єкт, який потрібно пропустити.
     * @return true - Якщо об'єкт знайдено. false - Інакше.
     */
    bool hasObjByTypeInSphere(std::span<const uint16_t> type_IDs, const Vec3& center, float radius, const IGameObject3D* exclude = nullptr);

    /**
     * @brief Перевіряє перетин AABB з будь-яким жорстким (is_rigid) об'єктом сцени.
     *
     * @param box Світовий AABB.
     * @param exclude Об'єкт, який потрібно пропустити.
     * @return true - Якщо є колізія. false - Інакше.
     */
    bool hasCollisionInBox(const AABB& box, const IGameObject3D* exclude = nullptr);

    /**
     * @brief Знаходить найближчий об'єкт на шляху променя (Raycast).
     *
     * @param origin Початкова точка променя.
     * @param dir Нормалізований напрямок променя.
     * @param max_dist Максимальна дальність перевірки.
     * @param[out] out_hit Інформація про найближче влучання.
     * @param type_IDs Фільтр типів об'єктів (порожній span — перевіряти всі типи).
     * @param rigid_only Якщо true, перевіряються лише об'єкти з is_rigid == true.
     * @param exclude Об'єкт, який потрібно пропустити.
     * @return true - Якщо промінь перетнув об'єкт. false - Інакше.
     */
    bool raycast(const Vec3& origin,
                 const Vec3& dir,
                 float max_dist,
                 RayHit3D& out_hit,
                 std::span<const uint16_t> type_IDs = {},
                 bool rigid_only = false,
                 const IGameObject3D* exclude = nullptr);

    /**
     * @brief Додає створений 3D-об'єкт до сцени (сцена бере на себе володіння).
     *
     * @param obj Посилання на об'єкт.
     */
    void addObject(IGameObject3D& obj);

    /**
     * @brief Створює новий 3D-об'єкт вказаного типу з унікальним ID.
     *
     * @tparam T Клас-спадкоємець IGameObject3D.
     * @tparam Args Додаткові аргументи конструктора об'єкта.
     * @param args Аргументи, що передаються після (id, scene, audio).
     * @return T* Вказівник на створений об'єкт.
     */
    template <typename T, typename... Args>
    T* createObject(Args&&... args)
    {
      return new T(++_obj_id_counter, *this, _sfx_player, std::forward<Args>(args)...);
    }

    /**
     * @brief Реєструє спільний шаблон мешів/матеріалів для вказаного типу об'єкта.
     *
     * @param type_id Ідентифікатор типу.
     * @param tmpl Шаблон ресурсів.
     * @return const MeshTemplate* Адреса зареєстрованого шаблону.
     */
    const MeshTemplate* registerMeshTemplate(uint16_t type_id, MeshTemplate&& tmpl);

    /**
     * @brief Повертає шаблон мешу за ідентифікатором типу. Викликає скидання МК, якщо не знайдено.
     *
     * @param type_id Ідентифікатор типу.
     * @return const MeshTemplate* Адреса шаблону.
     */
    const MeshTemplate* getMeshTemplate(uint16_t type_id) const;

    /**
     * @brief Шукає шаблон мешу без аварійної зупинки (повертає nullptr, якщо не зареєстровано).
     *
     * @param type_id Ідентифікатор типу.
     * @return const MeshTemplate* Адреса шаблону або nullptr.
     */
    const MeshTemplate* findMeshTemplate(uint16_t type_id) const;

    /**
     * @brief Повертає посилання на активну камеру сцени.
     *
     * @return Camera3D& Камера сцени.
     */
    Camera3D& getCamera();

    /**
     * @brief Повертає посилання на налаштування світла, неба та туману.
     *
     * @return Light3D& Параметри освітлення.
     */
    Light3D& getLight();

    /**
     * @brief Повертає посилання на 3D-рендерер сцени.
     *
     * @return Renderer3D& Рендерер.
     */
    Renderer3D& getRenderer();

    /**
     * @brief Повертає час (у секундах), що минув з попереднього кадру (обмежений зверху 0.1 с).
     * Використовуйте для фізики та руху, незалежних від FPS на ПК та ESP32-S3.
     *
     * @return float Дельта часу в секундах.
     */
    float getDeltaTime() const;

    /**
     * @brief Повертає посилання на 3D-ландшафт сцени.
     *
     * @return Terrain3D& Ландшафт сцени.
     */
    Terrain3D& getTerrain();

    /**
     * @brief Повертає посилання на менеджер просторового 3D-звуку сцени.
     *
     * @return Audio3D& Менеджер 3D-звуку.
     */
    Audio3D& getAudio3D();

#if ENGINE3D_DIAGNOSTICS_ENABLED
    /**
     * @brief Повертає посилання на об'єкт діагностики та профілювання сцени.
     *
     * @return Diagnostics3D& Діагностика сцени.
     */
    Diagnostics3D& getDiagnostics();
#endif

  protected:
    /**
     * @brief Обробник тригерів об'єктів сцени.
     *
     * @param trigg_id Ідентифікатор тригера.
     */
    virtual void onTriggered(uint16_t trigg_id);

    /**
     * @brief Хук, що викликається після оновлення всіх об'єктів і безпосередньо перед рендерингом кадру.
     * Зручно використовувати для синхронізації камери переслідування без затримки в 1 кадр.
     */
    virtual void onPreRender();

    /**
     * @brief Хук для подачі додаткової 3D-геометрії (наприклад, ландшафту) перед завершенням кадру.
     */
    virtual void onRenderExtra();

    /**
     * @brief Ініціює перехід до іншої сцени за її ідентифікатором.
     *
     * @param scene_id Ідентифікатор наступної сцени.
     */
    void openSceneByID(uint16_t scene_id);

    /**
     * @brief Обчислює загальний розмір серіалізованих даних усіх об'єктів сцени.
     *
     * @return size_t Розмір у байтах.
     */
    size_t calcObjectsSize() const;

    /**
     * @brief Серіалізує усі об'єкти сцени у потік DataStream.
     *
     * @param ds Потік даних.
     */
    void serializeObjects(DataStream& ds) const;

  private:
    void processPostedTasks();

  private:
#if ENGINE3D_DIAGNOSTICS_ENABLED
    Diagnostics3D _diagnostics{};
#endif

  protected:
    Terrain3D _terrain;
    Renderer3D _renderer;
    Camera3D _camera;
    Light3D _light;
    SfxPlayer _sfx_player;
    Audio3D _audio3d{_sfx_player};

  private:
    std::unordered_map<uint16_t, MeshTemplate> _mesh_templates;
    std::vector<IGameObject3D*> _game_objs;

  protected:
    DataStream& _stored_objs;
    IGameUI* _game_UI{nullptr};
    IGameMenu* _game_menu{nullptr};
    IGameObject3D* _main_obj{nullptr};

  private:
    TaskHandle_t _owner_task_handle{nullptr};
    QueueHandle_t _task_queue{nullptr};
    uint32_t _last_frame_us{0};
    uint32_t _obj_id_counter{0};
    float _delta_time{0.016f};

  protected:
    uint16_t _next_scene_ID{0};

    bool _is_paused{false};
    bool _is_released{false};
    bool _is_finished{false};
  };
}  // namespace pixeler
