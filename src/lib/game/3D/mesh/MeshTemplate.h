#pragma once

#include <vector>

#include "../math/AABB.h"
#include "Material3D.h"
#include "Mesh3D.h"

namespace pixeler
{
  /**
   * @brief Спільний шаблон ресурсів (мешів, матеріалів та колайдерів) для одного типу 3D-об'єкта.
   * Прямий аналог SpriteTemplate із 2D-рушія (патерн Flyweight).
   */
  struct MeshTemplate
  {
    std::vector<Mesh3D> mesh_variants;          // Варіанти 3D-мешів об'єкта
    std::vector<Material3D> material_variants;  // Варіанти матеріалів/текстур
    std::vector<AABB> collider_variants;        // Варіанти локальних боксів колізій
  };
}  // namespace pixeler
