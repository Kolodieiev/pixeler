#pragma once

#include <cstdint>
#include <vector>

#include "../math/Mat4.h"
#include "../math/Vec3.h"
#include "../mesh/Material3D.h"
#include "../mesh/Mesh3D.h"
#include "../render/Renderer3D.h"

namespace pixeler
{
  /**
   * @brief 3D-ландшафт на основі карти висот (Heightmap), розбитий на чанки для Frustum Culling.
   * Забезпечує швидке O(1) обчислення висоти та нормалі поверхні в будь-якій точці (x, z).
   */
  class Terrain3D
  {
  public:
    Terrain3D() = default;
    ~Terrain3D();

    Terrain3D(const Terrain3D&) = delete;
    Terrain3D& operator=(const Terrain3D&) = delete;

    /**
     * @brief Будує 3D-ландшафт із масиву висот типу float (розміром grid_w * grid_d).
     * Ландшафт центрується навколо (0, 0) у площині XZ.
     *
     * @param heights Масив висот вершин сітки.
     * @param grid_w Кількість вершин по осі X (>= 2).
     * @param grid_d Кількість вершин по осі Z (>= 2).
     * @param cell_size Розмір однієї клітинки сітки у світових одиницях.
     * @param chunk_cells Кількість клітинок на сторону одного чанка (за замовчуванням 8).
     * @return true - Якщо ландшафт успішно побудовано. false - Інакше.
     */
    bool buildFromFloats(const float* heights,
                         uint16_t grid_w,
                         uint16_t grid_d,
                         float cell_size,
                         uint16_t chunk_cells = 8);

    /**
     * @brief Будує 3D-ландшафт із компактної 8-бітної карти висот (0..255 -> 0..max_height).
     *
     * @param heightmap Масив значень 0..255 розміром grid_w * grid_d.
     * @param grid_w Кількість вершин по осі X (>= 2).
     * @param grid_d Кількість вершин по осі Z (>= 2).
     * @param cell_size Розмір однієї клітинки сітки.
     * @param max_height Максимальна висота (відповідає значенню 255).
     * @param chunk_cells Кількість клітинок на сторону одного чанка.
     * @return true - Якщо ландшафт успішно побудовано. false - Інакше.
     */
    bool buildFromBytes(const uint8_t* heightmap,
                        uint16_t grid_w,
                        uint16_t grid_d,
                        float cell_size,
                        float max_height,
                        uint16_t chunk_cells = 8);

    /**
     * @brief Виділяє сітку висот у PSRAM/RAM для прямого процедурного заповнення без стекових масивів.
     * Після заповнення масиву getMutableHeights() викличте rebuildChunks().
     *
     * @param grid_w Кількість вершин по осі X (>= 2).
     * @param grid_d Кількість вершин по осі Z (>= 2).
     * @param cell_size Розмір однієї клітинки сітки у світових одиницях.
     * @return true - Якщо пам'ять успішно виділено. false - Інакше.
     */
    bool allocateGrid(uint16_t grid_w, uint16_t grid_d, float cell_size);

    /**
     * @brief Повертає змінюваний вказівник на масив висот (grid_w * grid_d) для процедурної генерації.
     *
     * @return float* Вказівник на масив висот або nullptr.
     */
    float* getMutableHeights();

    /**
     * @brief Перебудовує 3D-чанки ландшафту за поточним масивом висот.
     *
     * @param chunk_cells Кількість клітинок на сторону одного чанка.
     * @return true - Якщо чанки успішно побудовано. false - Інакше.
     */
    bool rebuildChunks(uint16_t chunk_cells = 8);

    /**
     * @brief Звільняє пам'ять карти висот та всіх чанків.
     */
    void clear();

    /**
     * @brief Встановлює матеріал (колір або текстуру) для відображення ландшафту.
     *
     * @param material Параметри матеріалу.
     */
    void setMaterial(const Material3D& material);

    /**
     * @brief Повертає поточний матеріал ландшафту.
     *
     * @return Material3D& Посилання на матеріал.
     */
    Material3D& getMaterial();

    /**
     * @brief Подає всі чанки ландшафту до рендерера (невидимі відсікаються автоматично).
     *
     * @param renderer Активний 3D-рендерер.
     */
    void render(Renderer3D& renderer) const;

    /**
     * @brief Обчислює точну висоту поверхні Y у світових координатах (x, z) за O(1).
     *
     * @param world_x Світова координата X.
     * @param world_z Світова координата Z.
     * @return float Висота поверхні Y (0.0f, якщо точка поза межами ландшафту).
     */
    float getHeightAt(float world_x, float world_z) const;

    /**
     * @brief Обчислює нормаль поверхні у точці (x, z) для коректного нахилу об'єктів на схилах.
     *
     * @param world_x Світова координата X.
     * @param world_z Світова координата Z.
     * @return Vec3 Нормалізований вектор нормалі поверхні.
     */
    Vec3 getNormalAt(float world_x, float world_z) const;

    /**
     * @brief Перевіряє, чи не перевищує крутизна схилу в точці (x, z) допустимий кут max_slope_deg.
     *
     * @param world_x Світова координата X.
     * @param world_z Світова координата Z.
     * @param max_slope_deg Максимально допустимий кут нахилу в градусах (0..89).
     * @return true - Якщо поверхня прохідна. false - Якщо схил занадто крутий.
     */
    bool isWalkable(float world_x, float world_z, float max_slope_deg) const;

    /**
     * @brief Перевіряє, чи може об'єкт перейти з from_pos у точку (to_x, to_z) з урахуванням обмеження підйому.
     * Спуск униз дозволяється завжди, щоб об'єкт не застрягав на крутих схилах.
     *
     * @param from_pos Поточна світова позиція об'єкта.
     * @param to_x Цільова координата X.
     * @param to_z Цільова координата Z.
     * @param max_slope_deg Максимальний кут підйому в градусах (<= 0 — без обмеження).
     * @return true - Якщо перехід дозволено. false - Якщо підйом занадто крутий.
     */
    bool canClimb(const Vec3& from_pos, float to_x, float to_z, float max_slope_deg) const;

    /**
     * @brief Перевіряє, чи знаходиться точка (x, z) у межах ландшафту.
     *
     * @param world_x Світова координата X.
     * @param world_z Світова координата Z.
     * @return true - Якщо точка в межах ландшафту. false - Інакше.
     */
    bool isInside(float world_x, float world_z) const;

    /**
     * @brief Обмежує координати X та Z точки межами ландшафту з урахуванням відступу від краю.
     *
     * @param[in,out] pos Позиція об'єкта.
     * @param margin Відступ від краю ландшафту (>= 0).
     */
    void clampToBounds(Vec3& pos, float margin = 0.0f) const;

    /**
     * @brief Перевіряє швидким покроковим обходом сітки (heightmap ray-march), чи перекриває рельєф промінь від origin до origin + delta.
     *
     * @param origin Початкова точка променя у світових координатах (позиція джерела світла або камери).
     * @param delta Вектор від origin до цільової точки (target - origin).
     * @param dist Довжина вектора delta.
     * @param height_bias Допуск по висоті (більший допуск — консервативніша перевірка без хибних перекриттів).
     * @return true - Якщо рельєф перекриває промінь. false - Інакше.
     */
    bool isRayOccluded(const Vec3& origin, const Vec3& delta, float dist, float height_bias = 0.08f) const;

    /**
     * @brief Повертає загальну ширину ландшафту по осі X у світових одиницях.
     *
     * @return float Ширина ландшафту.
     */
    float getWorldWidth() const;

    /**
     * @brief Повертає загальну глибину ландшафту по осі Z у світових одиницях.
     *
     * @return float Глибина ландшафту.
     */
    float getWorldDepth() const;

  private:
    bool buildChunks(uint16_t chunk_cells);
    float getGridHeight(uint16_t gx, uint16_t gz) const;

  private:
    std::vector<Mesh3D> _chunks;
    Material3D _material{};
    Mat4 _identity_mat{};
    float* _heights{nullptr};
    float _cell_size{1.0f};
    float _inv_cell_size{1.0f};
    float _origin_x{0.0f};
    float _origin_z{0.0f};
    float _max_height{0.0f};
    uint16_t _grid_w{0};
    uint16_t _grid_d{0};
  };
}  // namespace pixeler
