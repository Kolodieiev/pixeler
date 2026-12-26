#pragma once

#include <cstdint>
#include <functional>
#include <vector>

#include "../IGameObject3D.h"
#include "../IGameScene3D.h"
#include "Material3D.h"
#include "Mesh3D.h"

namespace pixeler
{
#pragma pack(push, 1)
  /**
   * @brief Бінарний опис точкового або направленого (Spot) джерела світла у файлі .p3s.
   */
  struct P3SPointLight
  {
    float pos[3];        // Позиція джерела у світі
    float dir[3];        // Напрямок променя (для прожектора Spot)
    float radius;        // Дальність дії світла
    float intensity;     // Яскравість джерела
    float inner_deg;     // Внутрішній кут конуса в градусах
    float outer_deg;     // Зовнішній кут конуса в градусах (<= 0 — кругове 360° світло)
    uint16_t color_565;  // Колір світла RGB565
    uint8_t flags;       // bit0: cast_shadows
  };

  /**
   * @brief Бінарний опис просторового 3D-джерела звуку у файлі .p3s.
   */
  struct P3SSoundSource
  {
    float pos[3];         // Позиція джерела звуку у світі
    float min_dist;       // Радіус повної гучності
    float max_dist;       // Максимальна дальність чутності
    uint16_t sound_idx;   // Індекс аудіофайлу в таблиці звуків (0xFFFF = немає)
    uint8_t max_volume;   // Гучність [0..100]
    uint8_t flags;        // bit0: loop, bit1: enable_pan
  };

  /**
   * @brief Бінарний заголовок файлу 3D-сцени .p3s (Pixeler 3D Scene), згенерованого з Blender/Blockbench.
   */
  struct P3SHeader
  {
    char magic[4];                // "P3S4"
    uint16_t mesh_count;          // Кількість унікальних файлів мешів у таблиці
    uint16_t tex_count;           // Кількість унікальних файлів текстур у таблиці
    uint16_t sound_file_count;    // Кількість унікальних аудіофайлів у таблиці
    uint16_t object_count;        // Кількість об'єктів на сцені
    uint8_t point_light_cnt;      // Кількість точкових джерел світла (0..MAX_POINT_LIGHTS)
    uint8_t sound_src_cnt;        // Кількість 3D-джерел звуку (0..MAX_SOUND_SOURCES)
    float cam_pos[3];             // Початкова позиція камери
    float cam_rot[3];             // Початкові кути камери (pitch, yaw, roll)
    float cam_fov;                // Вертикальний FOV камери
    float light_dir[3];           // Напрямок променів сонця
    float light_ambient;          // Фонове освітлення
    float light_diffuse;          // Пряме освітлення
    uint16_t sky_top_color;       // Верхній колір неба RGB565
    uint16_t sky_bot_color;       // Нижній колір неба RGB565
    uint16_t fog_color;           // Колір туману RGB565
    float fog_start;              // Початок туману
    float fog_end;                // Кінець туману
    uint8_t enable_fog;           // 1 = туман увімкнено
    uint8_t enable_sky_grad;      // 1 = градієнт неба увімкнено
    P3SPointLight point_lights[config3d::MAX_POINT_LIGHTS];
    P3SSoundSource sound_sources[config3d::MAX_SOUND_SOURCES];
  };

  /**
   * @brief Бінарний опис одного екземпляра об'єкта всередині .p3s сцени.
   */
  struct P3SObjectDesc
  {
    uint16_t type_id;      // Кастомний type_id із Blender (Custom Properties)
    uint16_t mesh_idx;     // Індекс мешу в таблиці (0xFFFF = без мешу, наприклад Empty)
    uint16_t tex_idx;      // Індекс текстури в таблиці (0xFFFF = без текстури)
    uint16_t color_565;    // Базовий колір матеріалу RGB565
    uint16_t trigger_id;   // Ідентифікатор тригера (0 = немає)
    uint8_t render_mode;   // Значення RenderMode
    uint8_t flags;         // bit0: is_rigid, bit1: double_sided, bit2: has_transparency, bit3: is_translucent
    float pos[3];          // Позиція у світі
    float rot[3];          // Поворот (градуси: pitch, yaw, roll)
    float scale[3];        // Масштаб по осях
    float collider_radius; // Радіус сферичного колайдера (> 0 — сфера, 0 — AABB)
  };
#pragma pack(pop)

  /**
   * @brief Готовий клас статичного 3D-об'єкта (декорації, будівлі, дерева), що не потребує власної логіки.
   */
  class StaticObject3D : public IGameObject3D
  {
  public:
    StaticObject3D(uint32_t id, IGameScene3D& scene, SfxPlayer& audio, uint16_t type_id = 0);
    ~StaticObject3D() override = default;

    /**
     * @brief Напряму задає меш, матеріал та фізичний стан статичного об'єкта.
     *
     * @param mesh Вказівник на спільний меш.
     * @param material Копія матеріалу об'єкта.
     * @param is_rigid Чи є об'єкт твердим тілом.
     */
    void configure(const Mesh3D* mesh, const Material3D& material, bool is_rigid, float collider_radius = 0.0f);

    size_t getDataSize() const override;
    void serialize(DataStream& ds) const override;
    void deserialize(DataStream& ds) override;

  protected:
    void __update() override;

  private:
    Material3D _owned_material{};
  };

  /**
   * @brief Завантажувач цілих 3D-сцен формату .p3s (експортованих із Blender/Blockbench).
   * Володіє завантаженими мешами та ID текстур у ResManager і звільняє їх у деструкторі.
   */
  class SceneLoader3D
  {
  public:
    using ObjectFactoryFn = std::function<IGameObject3D*(const P3SObjectDesc& desc,
                                                         const Mesh3D* mesh,
                                                         const Material3D& material)>;

    SceneLoader3D() = default;
    ~SceneLoader3D();

    SceneLoader3D(const SceneLoader3D&) = delete;
    SceneLoader3D& operator=(const SceneLoader3D&) = delete;

    /**
     * @brief Завантажує 3D-сцену з файлу .p3s, налаштовує камеру/світло та створює об'єкти у сцені.
     *
     * @param p3s_path Шлях до файлу сцени .p3s.
     * @param assets_dir Базова директорія, де лежать .p3m меші та .bmp текстури (зі слешем наприкінці або без).
     * @param scene Цільова ігрова сцена IGameScene3D.
     * @param factory Опціональна фабрика для інтерактивних об'єктів. Якщо повертає nullptr,
     * створюється стандартний StaticObject3D (якщо в об'єкта є меш).
     * @return true - Якщо сцену успішно завантажено. false - Інакше.
     */
    bool loadScene(const char* p3s_path,
                   const char* assets_dir,
                   IGameScene3D& scene,
                   ObjectFactoryFn factory = nullptr);

    /**
     * @brief Звільняє всі завантажені меші та видаляє текстури з ResManager.
     */
    void clear();

  private:
    struct LoadedTexture
    {
      const uint16_t* data{nullptr};
      uint32_t res_id{0};
      uint16_t width{0};
      uint16_t height{0};
    };

    struct LoadedSound
    {
      const uint8_t* data{nullptr};
      uint32_t length{0};
      uint32_t res_id{0};
    };

    std::vector<Mesh3D> _meshes;
    std::vector<LoadedTexture> _textures;
    std::vector<LoadedSound> _sounds;
  };
}  // namespace pixeler
