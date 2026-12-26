#pragma once

#include <cstdint>

#include "driver/graphics/DisplayWrapper.h"

namespace pixeler
{
  /**
   * @brief Режими відображення трикутників 3D-об'єкта.
   */
  enum RenderMode : uint8_t
  {
    RENDER_WIREFRAME = 0,   // Каркасний режим (тільки ребра)
    RENDER_UNLIT_COLOR,     // Суцільний колір без освітлення
    RENDER_FLAT_SHADED,     // Плоске затінення граней від джерела світла
    RENDER_TEXTURED_UNLIT,  // Текстура без освітлення
    RENDER_TEXTURED_FLAT,   // Текстура з плоским затіненням граней
    RENDER_GOURAUD_SHADED   // Плавне затінення Гуро (інтерполяція світла й туману між вершинами)
  };

  /**
   * @brief Опис матеріалу 3D-об'єкта (колір, текстура та параметри рендеру).
   * Текстура не належить матеріалу та не видаляється автоматично.
   */
  struct Material3D
  {
    const uint16_t* texture{nullptr};  // Вказівник на RGB565 текстуру (бажано розмір степені двійки)
    uint16_t color{COLOR_WHITE};       // Базовий колір у форматі RGB565
    uint16_t tex_w{0};                 // Ширина текстури в пікселях
    uint16_t tex_h{0};                 // Висота текстури в пікселях
    RenderMode mode{RENDER_FLAT_SHADED};
    bool double_sided{false};      // Якщо true, відсікання задніх граней вимкнено
    bool has_transparency{false};  // Якщо true, пікселі COLOR_TRANSPARENT пропускаються
    bool is_translucent{false};    // Якщо true, пікселі змішуються 50/50 із фоном (вода, скло)
  };
}  // namespace pixeler
