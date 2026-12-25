#pragma once

#include "../math/Vec2.h"
#include "../math/Vec3.h"

namespace pixeler
{
  /**
   * @brief Опис однієї вершини 3D-мешу (позиція, нормаль та текстурні UV-координати).
   */
  struct Vertex3D
  {
    Vec3 pos{};
    Vec3 normal{0.0f, 1.0f, 0.0f};
    Vec2 uv{};
  };
}  // namespace pixeler
