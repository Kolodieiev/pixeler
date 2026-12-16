#pragma once
#include "defines.h"
//
#include <array>
#include <span>
#include <vector>
//
#include "../sound/SfxPlayer.h"
#include "driver/graphics/DisplayWrapper.h"
#include "driver/input/Input.h"
#include "manager/ResManager.h"

//
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

#include <functional>
#include <new>

#include "../ui/IGameMenu.h"
#include "../ui/IGameUI.h"
#include "IGameObject2D.h"
#include "sprite/SpriteTemplate.h"
#include "terrain/Terrain2D.h"
#include "terrain/TerrainLoader2D.h"

namespace pixeler
{
  class IGameScene2D
  {
  public:
    IGameScene2D(DataStream& stored_objs);
    virtual ~IGameScene2D() = 0;

    /**
     * @brief Забезпечує оновлення стану гри.
     * Викликається контекстом кожен кадр.
     *
     */
    virtual void update() = 0;

    IGameScene2D(const IGameScene2D& rhs) = delete;
    IGameScene2D& operator=(const IGameScene2D& rhs) = delete;

    /**
     * @brief У задачі власника виконує функцію одразу, з інших задач
     * додає її до черги для виконання в update() поза паузою.
     * Перед знищенням сцени забороніть нові виклики post() і дочекайтеся
     * завершення активних обробників та задач, які звертаються до сцени.
     * Невиконані функції з черги видаляються разом зі сценою.
     *
     * @param task Функція без аргументів та повернення результату,
     * яка повинна бути виконана в потоці UI
     * @param timeout_ms Максимальний час очікування(мілісекунд) вільного місця в черзі,
     * за замовчуванням - неблокуючий виклик
     * @return true - функцію виконано або додано до черги; false - у черзі забракло місця
     */
    bool post(std::function<void()> task, unsigned long timeout_ms = 0);

    /**
     * @brief Повертає стан прапора, який вказує на те, чи повинна бути завершена гра.
     * Зазвичай, викликається керуючим контекстом.
     *
     * @return true - Якщо гра повинна бути завершена. false - Інакше.
     */
    bool isFinished() const;

    /**
     * @brief Повертає стан прапора, який вказує на те, чи повинен бути зміненений поточний ігровий рівень.
     * Зазвичай, викликається керуючим контекстом.
     *
     * @return true - Якщо ігровий рівень повинен бути змінений. false - Інакше.
     */
    bool isReleased() const;

    /**
     * @brief Повертає ідентифікатор ігрового рівня, який повинен бути запущений наступним.
     * Зазвичай, викликається керуючим контекстом.
     *
     * @return uint16_t
     */
    uint16_t getNextSceneID() const;

    /**
     * @brief Повертає список усіх об'єктів на сцені з заданими ідентифікаторами класів.
     *
     * @param type_IDs Ідентифікатори типу.
     * @param exclude Вказівник на об'єкт, який буде пропущено під час вибірки.
     * @return std::vector<IGameObject*>
     */
    std::vector<IGameObject2D*> getObjByType(std::span<const uint16_t> type_IDs, const IGameObject2D* exclude = nullptr);

    /**
     * @brief Повертає список усіх об'єктів, що знаходяться в указаній точці і мають відповідний ідентифікатор класу.
     *
     * @param type_IDs Ідентифікатори типу.
     * @param x Координата точки.
     * @param y Координата точки.
     * @param exclude Вказівник на об'єкт, який буде пропущено під час вибірки.
     * @return std::vector<IGameObject*>
     */
    std::vector<IGameObject2D*> getObjByTypeAt(std::span<const uint16_t> type_IDs, uint16_t x, uint16_t y, const IGameObject2D* exclude = nullptr);

    /**
     * @brief Знаходить перший об'єкт заданого типу у вказаній точці.
     *
     * @param type_IDs Ідентифікатори типів.
     * @param x Координата точки.
     * @param y Координата точки.
     * @param exclude Об'єкт, який потрібно пропустити.
     * @return Вказівник на об'єкт або nullptr, якщо його не знайдено. Сцена залишається власником об'єкта.
     */
    IGameObject2D* findObjByTypeAt(std::span<const uint16_t> type_IDs, uint16_t x, uint16_t y, const IGameObject2D* exclude = nullptr);

    /**
     * @brief Повертає список усіх об'єктів, що пересікаються з заданим прямокутним і мають відповідний ідентифікатор класу.
     *
     * @param type_IDs Ідентифікатори типу.
     * @param x Координата верхнього лівого кута прямокутника.
     * @param y Координата верхнього лівого кута прямокутника.
     * @param width Ширина прямокутника.
     * @param height Висота прямокутника.
     * @param exclude Вказівник на об'єкт, який буде пропущено під час вибірки.
     * @return std::vector<IGameObject*>
     */
    std::vector<IGameObject2D*> getObjByTypeInRect(std::span<const uint16_t> type_IDs,
                                                   uint16_t x,
                                                   uint16_t y,
                                                   uint16_t width,
                                                   uint16_t height,
                                                   const IGameObject2D* exclude = nullptr);

    /**
     * @brief Перевіряє наявність об'єкта заданого типу в прямокутнику.
     *
     * @param type_IDs Ідентифікатори типів.
     * @param x Координата лівого краю.
     * @param y Координата верхнього краю.
     * @param width Ширина прямокутника.
     * @param height Висота прямокутника.
     * @param exclude Об'єкт, який потрібно пропустити.
     * @return true - Якщо об'єкт знайдено. false - Інакше.
     */
    bool hasObjByTypeInRect(std::span<const uint16_t> type_IDs, uint16_t x, uint16_t y, uint16_t width, uint16_t height, const IGameObject2D* exclude = nullptr);

    /**
     * @brief Повертає список усіх об'єктів, що пересікаються з заданим колом і мають відповідний ідентифікатор класу.
     *
     * @param type_IDs Ідентифікатори типу.
     * @param x Координата центральної точки кола.
     * @param y Координата центральної точки кола.
     * @param radius Радіус кола, що обмежує вибірку.
     * @param exclude Вказівник на об'єкт, який буде пропущено під час вибірки.
     * @return std::vector<IGameObject*>
     */
    std::vector<IGameObject2D*> getObjByTypeInCircle(std::span<const uint16_t> type_IDs, uint16_t x, uint16_t y, uint16_t radius, const IGameObject2D* exclude = nullptr);

    /**
     * @brief Перевіряє наявність об'єкта заданого типу в колі.
     *
     * @param type_IDs Ідентифікатори типів.
     * @param x Координата центра кола.
     * @param y Координата центра кола.
     * @param radius Радіус кола.
     * @param exclude Об'єкт, який потрібно пропустити.
     * @return true - Якщо об'єкт знайдено. false - Інакше.
     */
    bool hasObjByTypeInCircle(std::span<const uint16_t> type_IDs, uint16_t x, uint16_t y, uint16_t radius, const IGameObject2D* exclude = nullptr);

    /**
     * @brief Перевіряє чи є у вказаних координатах будь-який об'єкт з твердим тілом.
     *
     * @param exclude
     * @param x Координата.
     * @param y Координата.
     * @return true - Якщо об'єкт матиме пересічення.
     * @return false - Інакше.
     */
    bool hasCollisionAt(uint16_t x, uint16_t y, const IGameObject2D* exclude = nullptr);

    /**
     * @brief Перевіряє перетин прямокутника з жорсткими тілами об'єктів, без перевірки поверхні.
     *
     * @param x Координата лівого краю.
     * @param y Координата верхнього краю.
     * @param width Ширина прямокутника.
     * @param height Висота прямокутника.
     * @param exclude Об'єкт, який потрібно пропустити.
     * @return true - Якщо є перетин. false - Інакше.
     */
    bool hasCollisionInRect(uint16_t x, uint16_t y, uint16_t width, uint16_t height, const IGameObject2D* exclude = nullptr);

    /**
     * @brief Перевіряє, чи може об'єкт з вказаним спрайтом бути переміщеним в указані координати ігрового рівня.
     *
     * @param caller Об'єкт, для якого буде виконана перевірка.
     * @param x_to Х-координата точки, куди повинне виконуватися переміщення.
     * @param y_to Y-координата точки, куди повинне виконуватися переміщення.
     * @return true - Якщо об'єкт має право переміщуватися в указану точку.
     * @return false - Інакше.
     */
    bool canPass(const IGameObject2D& caller, uint16_t x_to, uint16_t y_to);

    /**
     * @brief Додає ігровий об'єкт до контейнера об'єктів сцени.
     *
     * @param obj Адреса ігрового об'єкта.
     */
    void addObject(IGameObject2D& obj);

    /**
     * @brief Створює об'єкт вказаного типу.
     *
     * @tparam T Тип об'єкта, який потрібно створити.
     * @return T* Вказівник на створений об'єкт.
     */
    template <typename T>
    T* createObject()
    {
      T* obj = new (std::nothrow) T(++_obj_id_counter, *this, _sfx_player);
      if (!obj)
      {
        log_e("Не вдалося виділити пам'ять для ігрового об'єкта");
        esp_restart();
      }

      return obj;
    }

    /**
     * @brief Реєструє шаблон спрайта для вказаного типу ігрового об'єкта.
     * Викликається один раз при завантаженні рівня/сцени, до появи ігрових об'єктів цього типу.
     *
     * @param type_IDs Ідентифікатор типу об'єкта
     * @param tmpl Заповнений шаблон спрайта
     * @return Адреса зареєстрованого шаблону. Викликає скидання МК, якщо шаблон для вказаного типу було зареєстровано раніше
     */
    const SpriteTemplate* registerSpriteTemplate(uint16_t type_IDs, SpriteTemplate&& tmpl);

    /**
     * @brief Повертає шаблон спрайта за ідентифікатором типу об'єкта.
     *
     * @param type_IDs Ідентифікатор типу об'єкта
     * @return Адреса шаблону. Викликає скидання МК, якщо шаблон не було зареєстровано для вказаного типу
     */
    const SpriteTemplate* getSpriteTemplate(uint16_t type_IDs) const;

  protected:
    /**
     * @brief Якщо не перевантажено, слугує заглушкою для тригерів об'єктів.
     * Інакше буде викликано у об'єкта спадкоємця.
     *
     * @param id Ідентифікатор тригера.
     */
    virtual void onTriggered(uint16_t trigg_id);

    /**
     * @brief Піднімає прапор, який вказує, що поточний ігровий рівень повинен бути змінений.
     * Встановлює ідентифікатро ігрового рівня, який повинен бути створений наступним.
     *
     * @param scene_ID Ідентифікатор ігрового рівня, що повинен бути створений наступним.
     */
    void openSceneByID(uint16_t scene_ID);

    /**
     * @brief Повертає загальний розмір даних ігрових об'єктів, які можуть бути серіалізовані.
     *
     * @return size_t
     */
    size_t calcObjectsSize() const;

    /**
     * @brief Записує усі об'єкти на сцені в DataStream.
     *
     * @param ds Об'єкт DataStream, куди будуть серіалізовані об'єкти сцени
     */
    void serializeObjects(DataStream& ds) const;

  private:
    void processPostedTasks();

  protected:
    Terrain2D _terrain;     // Самий нижній шар сцени
    SfxPlayer _sfx_player;  // Плеєр звукових ефектів
  private:
    std::unordered_map<uint16_t, SpriteTemplate> _sprite_templates;  // Мапа зв'язування шаблонів спрайтів з типами ігрових об'єктів

  private:
    std::vector<IGameObject2D*> _game_objs;  // Список усіх ігрових об'єктів на сцені, які повинні взаємодіяти один з одним
    std::vector<IGameObject2D*> _view_objs;  // Кешований буфер видимих об'єктів для рендеру кадру

  protected:
    DataStream& _stored_objs;           // Контейнер для перенесення відбитків об'єктів до наступної сцени
    IGameUI* _game_UI{nullptr};         // Шар ігрового UI. Тут можуть виводитися графічні елементи інтерфейса
    IGameMenu* _game_menu{nullptr};     // Шар ігрового меню, якщо в ньому є необхідність
    IGameObject2D* _main_obj{nullptr};  // Об'єкт, за яким завжди слідує камера

  private:
    TaskHandle_t _owner_task_handle{nullptr};
    QueueHandle_t _task_queue{nullptr};

    uint32_t _obj_id_counter{0};  // Глобальний лічильник ідентифікаторів об'єктів

  protected:
    uint16_t _next_scene_ID{0};  // Ідентифікатор наступної сцени

    bool _is_paused{false};    // Прапор встановлення сцени на паузу
    bool _is_released{false};  // Прапор, який вказує, що поточна сцена готова звільнити своє місце для наступної сцени
    bool _is_finished{false};  // Прапор, який повідомляє керуючому контексту, що гру завершено
  };
}  // namespace pixeler
