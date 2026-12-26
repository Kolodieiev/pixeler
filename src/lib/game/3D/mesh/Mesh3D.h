#pragma once

#include <cstdint>

#include "../math/AABB.h"
#include "Vertex3D.h"

namespace pixeler
{
  /**
   * @brief Контейнер 3D-геометрії (масив вершин, індексів трикутників та локальних меж).
   * Підтримує як зовнішні статичні масиви (Flash/PROGMEM), так і динамічні буфери (PSRAM/RAM).
   */
  class Mesh3D
  {
  public:
    Mesh3D() = default;
    ~Mesh3D();

    Mesh3D(const Mesh3D&) = delete;
    Mesh3D& operator=(const Mesh3D&) = delete;

    Mesh3D(Mesh3D&& other) noexcept;
    Mesh3D& operator=(Mesh3D&& other) noexcept;

    /**
     * @brief Прив'язує зовнішні статичні масиви вершин та індексів без копіювання.
     * Пам'ять за цими вказівниками не буде звільнена в деструкторі.
     *
     * @param vertices Вказівник на масив вершин.
     * @param vertex_count Кількість вершин.
     * @param indices Вказівник на масив індексів (кратно 3).
     * @param index_count Кількість індексів.
     */
    void setExternal(const Vertex3D* vertices, uint16_t vertex_count, const uint16_t* indices, uint16_t index_count);

    /**
     * @brief Виділяє власні буфери вершин та індексів у PSRAM (або RAM як fallback).
     *
     * @param vertex_count Кількість вершин.
     * @param index_count Кількість індексів.
     * @return true - Якщо пам'ять успішно виділено. false - Інакше.
     */
    bool allocate(uint16_t vertex_count, uint16_t index_count);

    /**
     * @brief Копіює вершини та індекси у власні буфери (PSRAM/RAM) і обчислює межі.
     *
     * @param vertices Вхідний масив вершин.
     * @param vertex_count Кількість вершин.
     * @param indices Вхідний масив індексів.
     * @param index_count Кількість індексів.
     * @return true - Якщо дані успішно скопійовано. false - Інакше.
     */
    bool copyFrom(const Vertex3D* vertices, uint16_t vertex_count, const uint16_t* indices, uint16_t index_count);

    /**
     * @brief Звільняє власні буфери та скидає стан мешу.
     */
    void clear();

    /**
     * @brief Перераховує локальний AABB та радіус охоплюючої сфери за поточними вершинами.
     */
    void recalculateBounds();

    /**
     * @brief Перераховує нормалі вершин на основі геометрії трикутників.
     * Працює лише для мешів із власними (не зовнішніми) буферами.
     */
    void recalculateNormals();

    /**
     * @brief Повертає вказівник на масив вершин (тільки для читання).
     *
     * @return const Vertex3D* Вказівник на вершини або nullptr.
     */
    const Vertex3D* getVertices() const;

    /**
     * @brief Повертає змінюваний вказівник на вершини (лише для власного буфера).
     *
     * @return Vertex3D* Вказівник на вершини або nullptr, якщо буфер зовнішній.
     */
    Vertex3D* getMutableVertices();

    /**
     * @brief Повертає вказівник на масив індексів (тільки для читання).
     *
     * @return const uint16_t* Вказівник на індекси або nullptr.
     */
    const uint16_t* getIndices() const;

    /**
     * @brief Повертає змінюваний вказівник на індекси (лише для власного буфера).
     *
     * @return uint16_t* Вказівник на індекси або nullptr, якщо буфер зовнішній.
     */
    uint16_t* getMutableIndices();

    /**
     * @brief Повертає кількість вершин у меші.
     *
     * @return uint16_t Кількість вершин.
     */
    uint16_t getVertexCount() const;

    /**
     * @brief Повертає кількість індексів у меші.
     *
     * @return uint16_t Кількість індексів.
     */
    uint16_t getIndexCount() const;

    /**
     * @brief Повертає кількість трикутників у меші.
     *
     * @return uint16_t Кількість трикутників.
     */
    uint16_t getTriangleCount() const;

    /**
     * @brief Повертає локальний обмежуючий паралелепіпед мешу.
     *
     * @return const AABB& Локальний AABB.
     */
    const AABB& getLocalBounds() const;

    /**
     * @brief Повертає радіус сфери від локального початку координат, що охоплює весь меш.
     *
     * @return float Радіус охоплюючої сфери.
     */
    float getBoundingRadius() const;

    /**
     * @brief Перевіряє, чи містить меш коректні дані для відмальовки.
     *
     * @return true - Якщо меш має вершини та хоча б один трикутник. false - Інакше.
     */
    bool isValid() const;

  private:
    const Vertex3D* _vertices{nullptr};
    const uint16_t* _indices{nullptr};
    Vertex3D* _owned_vertices{nullptr};
    uint16_t* _owned_indices{nullptr};
    AABB _local_bounds{};
    float _bounding_radius{0.0f};
    uint16_t _vertex_count{0};
    uint16_t _index_count{0};
  };
}  // namespace pixeler
