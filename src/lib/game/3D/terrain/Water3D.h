#pragma once

#include <cstdint>

#include "../Diagnostics3D.h"
#include "../math/Mat4.h"
#include "../math/Vec3.h"
#include "../mesh/Material3D.h"
#include "../mesh/Mesh3D.h"
#include "../render/Renderer3D.h"

namespace pixeler
{
  /**
   * @brief Анімована напівпрозора водна поверхня в стилі Tomb Raider (PS1).
   * Підтримує живі синусоїдальні хвилі з Gouraud-відблисками від світла та опціональну прокрутку текстури.
   */
  class Water3D
  {
  public:
    Water3D() = default;
    ~Water3D() = default;

    /**
     * @brief Створює прямокутну сітку водної поверхні в заданих координатах світу.
     *
     * @param center_x Центр водойми по X.
     * @param center_z Центр водойми по Z.
     * @param width Ширина водойми по X у світових одиницях.
     * @param depth Довжина водойми по Z у світових одиницях.
     * @param water_level Базова висота поверхні води по Y.
     * @param cells_x Кількість клітинок хвиль по X (рекомендовано 8..16).
     * @param cells_z Кількість клітинок хвиль по Z (рекомендовано 8..16).
     * @return true - Якщо сітку успішно створено. false - Інакше.
     */
    bool create(float center_x,
                float center_z,
                float width,
                float depth,
                float water_level,
                uint16_t cells_x = 10,
                uint16_t cells_z = 10);

    /**
     * @brief Створює вертикальний водоспад із плавним вигином зверху та стікаючими вниз хвилями.
     *
     * @param top_center Верхній центр водоспаду у світових координатах.
     * @param width Ширина потоку по горизонталі.
     * @param height Висота падіння води вниз по Y.
     * @param yaw_deg Поворот водоспаду навколо осі Y у градусах (0° — обличчям уздовж +Z).
     * @param cells_x Кількість сегментів по ширині (рекомендовано 4..8).
     * @param cells_y Кількість сегментів по висоті (рекомендовано 6..10).
     * @return true - Якщо сітку водоспаду успішно створено. false - Інакше.
     */
    bool createWaterfall(const Vec3& top_center,
                         float width,
                         float height,
                         float yaw_deg = 0.0f,
                         uint16_t cells_x = 6,
                         uint16_t cells_y = 8);

    /**
     * @brief Задає вектор течії води (одиниць/с), яка візуально рухає хвилі та фізично зносить об'єкти.
     *
     * @param flow Вектор швидкості течії у світових координатах (напр. {2.5f, 0.0f, 0.0f}).
     */
    void setFlowVelocity(const Vec3& flow);

    /**
     * @brief Повертає вектор течії в заданій точці (якщо точка під водою) або нульовий вектор на суші.
     *
     * @param pos Світова позиція персонажа/об'єкта.
     * @return Vec3 Вектор швидкості течії (помножте на dt і додайте до позиції).
     */
    Vec3 getFlowAt(const Vec3& pos) const;

    /**
     * @brief Налаштовує параметри анімації хвиль.
     *
     * @param amplitude Амплітуда коливань по Y у світових одиницях.
     * @param frequency Просторова частота хвиль.
     * @param speed Швидкість руху хвиль (рад/с).
     */
    void setWaveParams(float amplitude, float frequency, float speed);

    /**
     * @brief Встановлює матеріал води (колір, текстура, режим рендеру, напівпрозорість).
     *
     * @param material Матеріал водної поверхні.
     */
    void setMaterial(const Material3D& material);

    /**
     * @brief Повертає посилання на поточний матеріал води.
     *
     * @return Material3D& Посилання на матеріал.
     */
    Material3D& getMaterial();

    /**
     * @brief Вмикає плавну прокрутку UV-координат (для текстурованої води).
     *
     * @param scroll_u Швидкість прокрутки по U (одиниць/с).
     * @param scroll_v Швидкість прокрутки по V (одиниць/с).
     */
    void setUvScroll(float scroll_u, float scroll_v);

    /**
     * @brief Оновлює висоту й нормалі хвиль та прокрутку UV.
     * Якщо передати camera, вода поза кадром не витрачає CPU на перерахунок хвиль, а далека оновлюється рідше (LOD).
     *
     * @param dt Час кадру в секундах (getDeltaTime()).
     * @param diag Опціональний вказівник на Diagnostics3D для профілювання часу оновлення води.
     * @param camera Опціональний вказівник на активну камеру для Frustum/Distance LOD хвиль.
     */
#if ENGINE3D_DIAGNOSTICS_ENABLED
    void update(float dt, Diagnostics3D* diag = nullptr, const Camera3D* camera = nullptr);
#else
    void update(float dt, const Camera3D* camera = nullptr);
#endif

    /**
     * @brief Подає водну поверхню до рендерера.
     *
     * @param renderer Активний 3D-рендерер.
     */
    void render(Renderer3D& renderer) const;

    /**
     * @brief Обчислює поточну висоту хвилі в точці (world_x, world_z).
     *
     * @param world_x Координата X у світі.
     * @param world_z Координата Z у світі.
     * @return float Поточна висота поверхні води по Y.
     */
    float getWaveHeightAt(float world_x, float world_z) const;

    /**
     * @brief Перевіряє, чи точка знаходиться в межах водойми нижче поверхні води.
     *
     * @param pos Світова позиція точки.
     * @return true - Якщо точка під водою. false - Інакше.
     */
    bool isUnderwater(const Vec3& pos) const;

    /**
     * @brief Повертає базовий рівень води по Y.
     *
     * @return float Висота водного дзеркала.
     */
    float getWaterLevel() const;

    /**
     * @brief Перевіряє, чи ініціалізована водна поверхня.
     *
     * @return true - Якщо сітка готова. false - Інакше.
     */
    bool isValid() const;

  private:
    Mesh3D _mesh{};
    Mesh3D _lod_mesh{};
    Mat4 _identity_mat{Mat4::identity()};
    Material3D _material{};

    Vec3 _flow_velocity{};
    Vec3 _wf_top_center{};
    Vec3 _wf_right{1.0f, 0.0f, 0.0f};
    Vec3 _wf_forward{0.0f, 0.0f, 1.0f};
    float _min_x{0.0f};
    float _max_x{0.0f};
    float _min_z{0.0f};
    float _max_z{0.0f};
    float _water_level{0.0f};
    float _wf_width{0.0f};
    float _wf_height{0.0f};
    float _wave_amp{0.14f};
    float _wave_freq{0.65f};
    float _wave_speed{2.4f};
    float _uv_scroll_u{0.0f};
    float _uv_scroll_v{0.0f};
    float _uv_offset_u{0.0f};
    float _uv_offset_v{0.0f};
    float _time{0.0f};
    uint16_t _verts_x{0};
    uint16_t _verts_z{0};
    bool _is_waterfall{false};
    bool _use_lod{false};
  };
}  // namespace pixeler
