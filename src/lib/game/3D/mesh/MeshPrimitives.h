#pragma once

#include <cstdint>

#include "Mesh3D.h"

namespace pixeler
{
  /**
   * @brief Генератор базових процедурних 3D-фігур для прототипування та простих об'єктів.
   */
  class MeshPrimitives
  {
  public:
    /**
     * @brief Створює куб із центром у (0, 0, 0) та коректними нормалями й UV.
     *
     * @param size Довжина ребра куба.
     * @return Mesh3D Згенерований меш куба.
     */
    static Mesh3D createCube(float size = 1.0f);

    /**
     * @brief Створює прямокутний паралелепіпед із центром у (0, 0, 0).
     *
     * @param width Розмір по осі X.
     * @param height Розмір по осі Y.
     * @param depth Розмір по осі Z.
     * @return Mesh3D Згенерований меш паралелепіпеда.
     */
    static Mesh3D createBox(float width, float height, float depth);

    /**
     * @brief Створює горизонтальну площину у площині XZ (y = 0) з нормаллю вгору (+Y).
     *
     * @param width Ширина по осі X.
     * @param depth Глибина по осі Z.
     * @param seg_x Кількість сегментів по X (>= 1).
     * @param seg_z Кількість сегментів по Z (>= 1).
     * @return Mesh3D Згенерований меш площини.
     */
    static Mesh3D createPlane(float width, float depth, uint16_t seg_x = 1, uint16_t seg_z = 1);

    /**
     * @brief Створює чотиригранну піраміду з основою на y = 0 та вершиною на y = height.
     *
     * @param base_size Ширина сторони основи.
     * @param height Висота піраміди.
     * @return Mesh3D Згенерований меш піраміди.
     */
    static Mesh3D createPyramid(float base_size, float height);

    /**
     * @brief Створює UV-сферу з центром у (0, 0, 0).
     *
     * @param radius Радіус сфери.
     * @param rings Кількість горизонтальних кілець (>= 3).
     * @param sectors Кількість вертикальних секторів (>= 3).
     * @return Mesh3D Згенерований меш сфери.
     */
    static Mesh3D createSphere(float radius, uint8_t rings = 8, uint8_t sectors = 12);
  };
}  // namespace pixeler
