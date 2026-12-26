#pragma once

#include <cmath>
#include <cstdint>

#include "../config.hpp"
#include "../math/Vec3.h"
#include "driver/graphics/DisplayWrapper.h"

namespace pixeler
{
  /**
   * @brief Динамічне точкове або направлене (прожектор / фара) джерело світла.
   */
  struct PointLight3D
  {
    Vec3 position{};                       // Позиція джерела у світових координатах
    Vec3 direction{0.0f, 0.0f, -1.0f};     // Нормалізований напрямок променя (для режиму прожектора)
    float radius{12.0f};                   // Радіус освітлення у світових одиницях
    float intensity{1.0f};                 // Яскравість джерела
    float spot_cos_outer{-1.0f};           // cos(outer_angle): <= -0.99 означає кругове 360° світло
    float spot_inv_range{0.0f};            // 1 / (cos_inner - cos_outer) для швидкого затухання на краю конуса
    uint32_t ignore_owner_id{0};           // ID об'єкта-власника (наприклад, машини), який не перекриває власну фару
    uint16_t color{COLOR_WHITE};           // Колір світла у форматі RGB565
    bool enabled{false};                   // Чи активне джерело
    bool cast_shadows{false};              // Чи перекривається промінь твердими об'єктами сцени (тіні)

    /**
     * @brief Налаштовує джерело як прожектор (фара, ліхтарик) із м'яким конусом світла.
     *
     * @param inner_deg Половина кута внутрішнього яскравого конуса в градусах (наприклад, 16°).
     * @param outer_deg Половина кута зовнішньої межі світла в градусах (наприклад, 34°).
     */
    void setSpotCone(float inner_deg, float outer_deg)
    {
      if (outer_deg < inner_deg)
        outer_deg = inner_deg;

      const float deg_to_rad = 0.0174532925f;
      const float cos_inner = cosf(inner_deg * deg_to_rad);
      const float cos_outer = cosf(outer_deg * deg_to_rad);
      const float range = cos_inner - cos_outer;

      spot_cos_outer = cos_outer;
      spot_inv_range = (range > 1e-4f) ? (1.0f / range) : 10000.0f;
    }

    /**
     * @brief Перемикає джерело у звичайний круговий режим (світить рівномірно на 360° як факел).
     */
    void setOmnidirectional()
    {
      spot_cos_outer = -1.0f;
      spot_inv_range = 0.0f;
    }
  };

  /**
   * @brief Налаштування глобального направленого освітлення, точкових джерел, фону неба та туману сцени.
   */
  struct Light3D
  {
    PointLight3D point_lights[config3d::MAX_POINT_LIGHTS]{};
    Vec3 direction{-0.4f, -0.8f, -0.4f};  // Напрямок променів сонця (зверху-вниз)
    float ambient{0.30f};                 // Фонове освітлення [0..1]
    float diffuse{0.70f};                 // Інтенсивність прямого світла [0..1]
    float fog_start{35.0f};               // Відстань початку туману
    float fog_end{100.0f};                // Відстань повного злиття з туманом
    uint16_t sky_top_color{0x44BF};       // Верхній колір градієнта неба (RGB565)
    uint16_t sky_bottom_color{0xBDF7};    // Колір горизонту / однотонного фону (RGB565)
    uint16_t fog_color{0xBDF7};           // Колір туману (RGB565)
    bool enable_fog{false};               // Увімкнути туман за відстанню
    bool enable_sky_gradient{true};       // Увімкнути вертикальний градієнт неба

    /**
     * @brief Додає кругове точкове джерело світла (360°) у перший вільний слот.
     *
     * @param pos Позиція джерела у світових координатах.
     * @param radius Радіус освітлення (> 0).
     * @param intensity Яскравість джерела.
     * @param color Колір світла у форматі RGB565 (за замовчуванням білий).
     * @return int8_t Індекс слота (0..MAX_POINT_LIGHTS-1) або -1, якщо всі слоти зайняті.
     */
    int8_t addPointLight(const Vec3& pos, float radius, float intensity = 1.0f, uint16_t color = COLOR_WHITE)
    {
      for (uint8_t i = 0; i < config3d::MAX_POINT_LIGHTS; ++i)
      {
        if (!point_lights[i].enabled)
        {
          point_lights[i].position = pos;
          point_lights[i].radius = radius;
          point_lights[i].intensity = intensity;
          point_lights[i].color = color;
          point_lights[i].setOmnidirectional();
          point_lights[i].ignore_owner_id = 0;
          point_lights[i].cast_shadows = false;
          point_lights[i].enabled = true;
          return static_cast<int8_t>(i);
        }
      }

      return -1;
    }

    /**
     * @brief Додає направлене джерело світла (прожектор / фара) у перший вільний слот.
     *
     * @param pos Позиція джерела у світових координатах.
     * @param dir Напрямок променя (нормалізується автоматично).
     * @param radius Дальність дії променя (> 0).
     * @param inner_deg Половина кута яскравого центру конуса в градусах.
     * @param outer_deg Половина кута зовнішньої межі світла в градусах.
     * @param intensity Яскравість джерела.
     * @param color Колір світла у форматі RGB565.
     * @return int8_t Індекс слота (0..MAX_POINT_LIGHTS-1) або -1, якщо всі слоти зайняті.
     */
    int8_t addSpotLight(const Vec3& pos,
                        const Vec3& dir,
                        float radius,
                        float inner_deg,
                        float outer_deg,
                        float intensity = 1.0f,
                        uint16_t color = COLOR_WHITE)
    {
      const int8_t idx = addPointLight(pos, radius, intensity, color);
      if (idx < 0)
        return -1;

      point_lights[idx].direction = dir.normalized();
      point_lights[idx].setSpotCone(inner_deg, outer_deg);
      return idx;
    }

    /**
     * @brief Вимикає всі точкові та направлені джерела світла.
     */
    void clearPointLights()
    {
      for (uint8_t i = 0; i < config3d::MAX_POINT_LIGHTS; ++i)
        point_lights[i].enabled = false;
    }
  };
}  // namespace pixeler
