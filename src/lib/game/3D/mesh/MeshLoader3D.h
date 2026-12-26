#pragma once

#include <cstdint>

#include "Mesh3D.h"

namespace pixeler
{
#pragma pack(push, 1)
  /**
   * @brief Бінарний заголовок файлу формату .p3m (Pixeler 3D Mesh).
   */
  struct P3MHeader
  {
    char magic[4];          // "P3M1"
    uint16_t vertex_count;  // Кількість вершин (Vertex3D)
    uint16_t index_count;   // Кількість індексів (uint16_t)
  };
#pragma pack(pop)

  /**
   * @brief Завантажувач 3D-моделей у бінарному форматі .p3m та текстовому Wavefront .obj.
   */
  class MeshLoader3D
  {
  public:
    /**
     * @brief Завантажує 3D-меш із файлу, автоматично визначаючи формат за розширенням (.p3m або .obj).
     *
     * @param path Шлях до файлу моделі.
     * @param[out] out_mesh Цільовий об'єкт Mesh3D.
     * @return true - Якщо модель успішно завантажено. false - Інакше.
     */
    static bool load(const char* path, Mesh3D& out_mesh);

    /**
     * @brief Завантажує компактний бінарний меш формату .p3m.
     *
     * @param path Шлях до .p3m файлу.
     * @param[out] out_mesh Цільовий об'єкт Mesh3D.
     * @return true - Якщо модель успішно завантажено. false - Інакше.
     */
    static bool loadP3M(const char* path, Mesh3D& out_mesh);

    /**
     * @brief Завантажує текстову 3D-модель формату Wavefront .obj (підтримує v, vt, vn, f і quads).
     *
     * @param path Шлях до .obj файлу.
     * @param[out] out_mesh Цільовий об'єкт Mesh3D.
     * @return true - Якщо модель успішно завантажено. false - Інакше.
     */
    static bool loadOBJ(const char* path, Mesh3D& out_mesh);
  };
}  // namespace pixeler
