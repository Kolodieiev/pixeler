#pragma once

#include "Material3D.h"
#include "Mesh3D.h"

namespace pixeler
{
  /**
   * @brief Поточний стан візуального відображення 3D-об'єкта.
   * Аналог SpriteState із 2D-рушія.
   */
  struct MeshState
  {
    const Mesh3D* mesh{nullptr};          // Активний 3D-меш із шаблону
    const Material3D* material{nullptr};  // Активний матеріал із шаблону
    bool is_visible{true};                // Чи відображати об'єкт на сцені
  };
}  // namespace pixeler
