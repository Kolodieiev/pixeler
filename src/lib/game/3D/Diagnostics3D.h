#pragma once

#include "config.hpp"

#if ENGINE3D_DIAGNOSTICS_ENABLED
#include <cstdint>

#ifdef ARDUINO
#include <Arduino.h>
#else
#include <chrono>
#endif

namespace pixeler
{
  /**
   * @brief Повертає монотонний час у мікросекундах для вимірювання етапів 3D-кадру.
   *
   * @return uint32_t Молодші 32 біти монотонного часу в мікросекундах.
   */
  inline uint32_t diagnostic3DMicros()
  {
#ifdef ARDUINO
    return static_cast<uint32_t>(micros());
#else
    return static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::microseconds>(
                                     std::chrono::steady_clock::now().time_since_epoch())
                                     .count());
#endif
  }

  /**
   * @brief Клас профілювання та діагностики 3D-рушія.
   * Повністю виключається з компіляції при ENGINE3D_DIAGNOSTICS_ENABLED == 0.
   */
  class Diagnostics3D
  {
  public:
    /**
     * @brief Вимірювання тривалості етапів кадру (сума за період у мікросекундах).
     */
    struct Timings
    {
      uint32_t frame_total_us{0};
      uint32_t frame_max_us{0};
      uint32_t scene_update_us{0};
      uint32_t terrain_submit_us{0};
      uint32_t objects_submit_us{0};
      uint32_t tile_clear_us{0};
      uint32_t raster_us{0};
      uint32_t blit_us{0};
      uint32_t ui_us{0};
      uint32_t point_light_us{0};
      uint32_t water_us{0};
      uint32_t anim_us{0};
      uint32_t audio_us{0};
      uint32_t shadow_submit_us{0};
      uint32_t raycast_us{0};
      uint32_t query_us{0};
      uint32_t terrain_query_us{0};
    };

    /**
     * @brief Лічильники геометрії та відсікання (сума за період).
     */
    struct Geometry
    {
      uint32_t meshes_submitted{0};
      uint32_t meshes_frustum_culled{0};
      uint32_t meshes_distance_culled{0};
      uint32_t meshes_occluded{0};
      uint32_t meshes_lod_downgraded{0};
      uint32_t billboards_submitted{0};
      uint32_t tris_input{0};
      uint32_t tris_near_culled{0};
      uint32_t tris_near_clipped{0};
      uint32_t tris_backface_culled{0};
      uint32_t tris_screen_culled{0};
      uint32_t tris_rendered{0};
      uint32_t tris_overflow{0};
      uint32_t point_light_tris{0};
      uint32_t point_lights_active{0};
      uint32_t sound_sources_active{0};
    };

    /**
     * @brief Лічильники тайлів, біннінгу та пікселів (сума за період).
     */
    struct Raster
    {
      uint32_t tiles_total{0};
      uint32_t tiles_active{0};
      uint32_t bins_used{0};
      uint32_t bins_overflow{0};
      uint32_t pixels_tested{0};
      uint32_t pixels_z_passed{0};
      uint32_t pixels_textured{0};
      uint32_t pixels_flat{0};
      uint32_t pixels_translucent{0};
    };

    /**
     * @brief Лічильники фізики, рейкастингу та просторових запитів (сума за період).
     */
    struct Physics
    {
      uint32_t raycasts{0};
      uint32_t raycast_hits{0};
      uint32_t spatial_queries{0};
      uint32_t shadow_casters{0};
      uint32_t terrain_probes{0};
    };

    /**
     * @brief Знімок використання пам'яті та стану сцени.
     */
    struct Memory
    {
      uint32_t sram_bytes{0};
      uint32_t pool_bytes{0};
      uint32_t active_objects{0};
    };

    /**
     * @brief Починає вимірювання нового кадру.
     */
    void beginFrame();

    /**
     * @brief Завершує вимірювання кадру та за потреби виводить періодичний звіт у журнал.
     *
     * @param now_ms Поточний час у мілісекундах (millis()).
     * @param sram_bytes Поточний обсяг внутрішньої SRAM рендерера.
     * @param pool_bytes Поточний обсяг пулів рендерера (PSRAM/SRAM).
     * @param active_objects Кількість активних об'єктів на сцені.
     */
    void endFrame(uint32_t now_ms, uint32_t sram_bytes, uint32_t pool_bytes, uint32_t active_objects);

    /**
     * @brief Примусово виводить накопичений звіт у журнал та скидає лічильники періоду.
     *
     * @param elapsed_ms Тривалість виміряного періоду в мілісекундах.
     */
    void report(uint32_t elapsed_ms);

    /**
     * @brief Скидає всі накопичені лічильники.
     */
    void reset();

    Timings timings{};
    Geometry geometry{};
    Raster raster{};
    Physics physics{};
    Memory memory{};

  private:
    uint32_t _period_start_ms{0};
    uint32_t _frame_start_us{0};
    uint32_t _frame_count{0};
  };
}  // namespace pixeler
#endif  // ENGINE3D_DIAGNOSTICS_ENABLED
