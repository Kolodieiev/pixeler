/**
 * @file MapController.h
 * @brief Стан і керування viewport офлайн-мапи незалежно від інтерфейсу.
 */
#pragma once

#include "defines.h"

#if defined(CONFIG_IDF_TARGET_ESP32S3) || defined(CONFIG_IDF_TARGET_ESP32P4) || defined(CONFIG_IDF_TARGET_ESP32S31) || defined(__linux__)

#include "MapGenerator.h"

namespace pixeler
{
  class MapController final
  {
  public:
    enum class Mode : uint8_t
    {
      FOLLOW,
      BROWSE
    };

    enum class Layer : uint8_t
    {
      WATER,
      WATERWAY,
      LANDUSE,
      BUILDING,
      ROAD,
      RAILWAY,
      BOUNDARY,
      PLACE,
      HOUSENUMBER
    };

    enum class Coverage : uint8_t
    {
      AVAILABLE,
      OUTSIDE_BOUNDS,
      TILE_MISSING,
      NO_POSITION,
      ERROR
    };

    /**
     * @brief Створює контролер, який не володіє генератором.
     *
     * @param generator Генератор, що повинен існувати довше за контролер.
     */
    explicit MapController(MapGenerator& generator);

    /**
     * @brief Встановлює позицію і, в режимі FOLLOW, центрує viewport.
     *
     * @param latitude Широта WGS84 у градусах.
     * @param longitude Довгота WGS84 у градусах.
     * @return true Якщо координати допустимі. false - інакше.
     */
    bool setPosition(float latitude, float longitude);

    /**
     * @brief Скидає позицію та вмикає режим стеження за наступною позицією.
     */
    void clearPosition();

    /**
     * @brief Встановлює масштаб відображення від мінімального zoom архіву до Z17.
     *
     * @param zoom Рівень масштабу.
     * @return true Якщо масштаб допустимий. false - інакше.
     */
    bool setZoom(uint8_t zoom);

    /**
     * @brief Зсуває мапу в пікселях і перемикає контролер у режим BROWSE.
     *
     * @param dx Зсув зображення по горизонталі.
     * @param dy Зсув зображення по вертикалі.
     */
    void pan(int32_t dx, int32_t dy);

    /**
     * @brief Встановлює центр viewport у світових координатах Z17 та вмикає режим BROWSE.
     * Позиція GPS-маркера не змінюється.
     *
     * @param x Світова координата X.
     * @param y Світова координата Y.
     * @return true Якщо координати допустимі; false інакше.
     */
    bool setViewportCenter(uint32_t x, uint32_t y);

    /**
     * @brief Повертає viewport до позиції та вмикає режим FOLLOW.
     *
     * @return true Якщо позицію встановлено. false - інакше.
     */
    bool followPosition();

    /**
     * @brief Встановлює видимість шару та пов'язаних із ним підписів.
     *
     * @param layer Шар мапи.
     * @param visible Якщо true - шар відображається.
     * @return true Якщо шар допустимий. false - інакше.
     */
    bool setLayerVisible(Layer layer, bool visible);

    /**
     * @brief Перевіряє видимість шару мапи.
     *
     * @param layer Шар мапи.
     * @return true Якщо шар допустимий і увімкнений. false - інакше.
     */
    bool isLayerVisible(Layer layer) const;

    /**
     * @brief Перевіряє межі архіву та наявність тайла в центрі viewport.
     * Відсутній тайл може означати порожню область, а не помилку файлу.
     *
     * @param[out] error Детальний результат генератора у разі Coverage::ERROR.
     * @return Coverage Стан покриття центру viewport.
     */
    Coverage checkCoverage(MapGenerator::Result& error);

    /**
     * @brief Перевіряє покриття позиції маркера, незалежно від центру viewport.
     *
     * @param[out] error Детальний результат генератора у разі Coverage::ERROR.
     * @return Coverage Стан покриття позиції.
     */
    Coverage checkPositionCoverage(MapGenerator::Result& error);

    /**
     * @brief Повертає останні задані координати позиції у градусах WGS84.
     *
     * @param[out] latitude Широта.
     * @param[out] longitude Довгота.
     * @return true Якщо позицію задано. false - інакше.
     */
    bool getPosition(float& latitude, float& longitude) const;

    /**
     * @brief Повертає координати центру viewport у градусах WGS84.
     *
     * @param[out] latitude Широта.
     * @param[out] longitude Довгота.
     * @return true Якщо позицію задано. false - інакше.
     */
    bool getViewportCenter(float& latitude, float& longitude) const;

    /**
     * @brief Повертає генератор, який використовує контролер.
     *
     * @return MapGenerator&
     */
    MapGenerator& getGenerator() const;

    /**
     * @brief Повертає режим керування.
     *
     * @return Mode
     */
    Mode getMode() const;

    /**
     * @brief Перевіряє, чи задано позицію.
     *
     * @return true Якщо позицію задано. false - інакше.
     */
    bool hasPosition() const;

    /**
     * @brief Повертає поточний zoom відображення.
     *
     * @return uint8_t
     */
    uint8_t getZoom() const;

    /**
     * @brief Повертає лічильник змін стану.
     *
     * @return uint32_t
     */
    uint32_t getRevision() const;

    /**
     * @brief Повертає координату X центру на сітці світових пікселів Z17.
     *
     * @return uint32_t
     */
    uint32_t getCenterX() const;

    /**
     * @brief Повертає координату Y центру на сітці світових пікселів Z17.
     *
     * @return uint32_t
     */
    uint32_t getCenterY() const;

    /**
     * @brief Повертає координату X позиції на сітці світових пікселів Z17.
     *
     * @return uint32_t
     */
    uint32_t getPositionX() const;

    /**
     * @brief Повертає координату Y позиції на сітці світових пікселів Z17.
     *
     * @return uint32_t
     */
    uint32_t getPositionY() const;

  private:
    struct Coordinates
    {
      float latitude;
      float longitude;
    };

    /**
     * @brief Перетворює світові координати Z17 на градуси WGS84.
     *
     * @param x Світова координата X.
     * @param y Світова координата Y.
     * @return Широта і довгота у градусах.
     */
    static Coordinates worldToCoordinates(uint32_t x, uint32_t y);
    /**
     * @brief Перевіряє покриття точки у світових координатах Z17.
     *
     * @param x Світова координата X.
     * @param y Світова координата Y.
     * @param[out] error Результат генератора у разі помилки.
     * @return Coverage Стан покриття точки.
     */
    Coverage checkCoverageAt(uint32_t x, uint32_t y, MapGenerator::Result& error);

  private:
    MapGenerator* _generator;
    uint32_t _center_x{0};
    uint32_t _center_y{0};
    uint32_t _position_x{0};
    uint32_t _position_y{0};
    uint32_t _revision{0};
    float _latitude{0.0f};
    float _longitude{0.0f};
    uint16_t _visible_layers{0};
    Mode _mode{Mode::FOLLOW};
    uint8_t _zoom{6};
    bool _has_position{false};
  };
}  // namespace pixeler

#endif
