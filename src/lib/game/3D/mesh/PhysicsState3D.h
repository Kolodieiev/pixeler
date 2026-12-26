#pragma once

#include <cstdint>

namespace pixeler
{
  /**
   * @brief Опис стану фізичних властивостей 3D-об'єкта.
   */
  struct PhysicsState3D
  {
    float collider_radius{0.0f};      // Якщо > 0, для колізій використовується сферичний колайдер замість AABB
    float max_slope_deg{45.0f};       // Максимальний кут підйому по рельєфу в градусах (0 = без обмеження)
    uint16_t collision_layer{1};      // Бітова маска шару, до якого належить об'єкт
    uint16_t collision_mask{0xFFFF};  // Бітова маска шарів, з якими об'єкт взаємодіє
    bool is_rigid{false};             // Чи має об'єкт тверде тіло
  };
}  // namespace pixeler
