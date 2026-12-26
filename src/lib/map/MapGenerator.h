/**
 * @file MapGenerator.h
 * @brief Читання векторних тайлів із архіву PMTiles на карті пам'яті.
 */
#pragma once

#include "defines.h"

#if defined(CONFIG_IDF_TARGET_ESP32S3) || defined(CONFIG_IDF_TARGET_ESP32P4) || defined(CONFIG_IDF_TARGET_ESP32S31) || defined(__linux__)

#include <Arduino.h>
#include <stdio.h>

namespace pixeler
{
  class MapGenerator final
  {
  public:
    enum class Result : uint8_t
    {
      OK,
      NOT_OPEN,
      NOT_FOUND,
      INVALID_ARGUMENT,
      INVALID_ARCHIVE,
      UNSUPPORTED,
      IO_ERROR,
      NO_MEMORY,
      TOO_LARGE,
      BUSY
    };

    struct Tile
    {
      const uint8_t* data{nullptr};
      size_t size{0};
      uint32_t x{0};
      uint32_t y{0};
      uint8_t zoom{0};
    };

    struct Bounds
    {
      int32_t min_longitude;
      int32_t min_latitude;
      int32_t max_longitude;
      int32_t max_latitude;
    };

    MapGenerator() = default;
    ~MapGenerator();
    MapGenerator(const MapGenerator&) = delete;
    MapGenerator& operator=(const MapGenerator&) = delete;

    /**
     * @brief Відкриває архів PMTiles v3 на змонтованій карті пам'яті.
     * Попередній архів і завантажений тайл закриваються.
     * Одним екземпляром потрібно користуватися послідовно з одного контексту.
     * Індекси та обмежений кеш тайлів зберігаються в PSRAM.
     *
     * @param path Шлях до файлу без точки монтування.
     * @return Result Результат відкриття архіву.
     */
    Result open(const char* path);

    /**
     * @brief Закриває архів і звільняє кешований тайл.
     *
     */
    void close();

    /**
     * @brief Завантажує розпакований MVT-тайл у PSRAM або повторно використовує кешований.
     * Одночасно може бути отриманий лише один тайл. Вказівник і дані чинні до releaseTile(), close() або open().
     *
     * @param zoom Рівень масштабу тайла в архіві.
     * @param x Номер стовпця тайла.
     * @param y Номер рядка тайла у схемі XYZ.
     * @param[out] tile Вказівник на тайл або nullptr у разі помилки.
     * @return Result Результат завантаження.
     */
    Result acquireTile(uint8_t zoom, uint32_t x, uint32_t y, const Tile*& tile);

    /**
     * @brief Завершує використання тайла і робить його вказівники недійсними.
     * Дані можуть залишатися в кеші до наступного запиту або закриття архіву.
     *
     */
    void releaseTile();

    /**
     * @brief Звільняє кеш тайлів і дочірнього індексу, не закриваючи архів та його кореневий індекс.
     *
     * @return true Якщо кеш очищено. false - якщо тайл зараз використовується.
     */
    bool clearCache();

    /**
     * @brief Повертає мінімальний рівень масштабу відкритого архіву.
     *
     * @return uint8_t
     */
    uint8_t getMinZoom() const;

    /**
     * @brief Повертає максимальний рівень масштабу відкритого архіву.
     *
     * @return uint8_t
     */
    uint8_t getMaxZoom() const;

    /**
     * @brief Повертає прямокутні межі відкритого архіву у градусах, помножених на 10 000 000.
     *
     * @param[out] bounds Межі архіву.
     * @return true Якщо архів відкрито. false - інакше.
     */
    bool getBounds(Bounds& bounds) const;

    /**
     * @brief Шукає тайл поблизу центру меж архіву або перший доступний тайл.
     *
     * @param zoom Рівень масштабу тайла в архіві.
     * @param[out] latitude Широта точки всередині тайла та меж архіву.
     * @param[out] longitude Довгота точки всередині тайла та меж архіву.
     * @return Result Результат пошуку.
     */
    Result getFirstTilePosition(uint8_t zoom, float& latitude, float& longitude);

    /**
     * @brief Перевіряє, чи відкрито архів.
     *
     * @return true Якщо архів відкрито. false - інакше.
     */
    bool isOpen() const;

    /**
     * @brief Повертає лічильник змін відкритого архіву.
     *
     * @return uint32_t
     */
    uint32_t getRevision() const;

  private:
    struct CacheEntry
    {
      Tile tile;
      CacheEntry* next{nullptr};
    };

    /**
     * @brief Зчитує діапазон із відкритого архіву.
     *
     * @param offset Зміщення у файлі.
     * @param[out] buffer Буфер для даних.
     * @param size Кількість байтів.
     * @return Result Результат читання.
     */
    Result readAt(uint32_t offset, void* buffer, size_t size);
    /**
     * @brief Перевіряє заголовок PMTiles і зберігає параметри архіву.
     *
     * @param header Буфер повного заголовка PMTiles.
     * @return Result Результат перевірки.
     */
    Result parseHeader(const uint8_t* header);
    /**
     * @brief Зчитує та за потреби розпаковує секцію архіву.
     *
     * @param offset Зміщення секції у файлі.
     * @param size Розмір секції у файлі.
     * @param compression Тип стиснення.
     * @param[out] data Виділений буфер або nullptr у разі помилки.
     * @param[out] data_size Розмір даних у буфері.
     * @return Result Результат читання.
     */
    Result readSection(uint32_t offset, uint32_t size, uint8_t compression, uint8_t*& data, size_t& data_size);
    /**
     * @brief Знаходить розташування тайла в архіві за ідентифікатором.
     *
     * @param id Ідентифікатор тайла.
     * @param[out] offset Зміщення даних тайла.
     * @param[out] size Розмір даних тайла.
     * @return Result Результат пошуку.
     */
    Result findTile(uint32_t id, uint32_t& offset, uint32_t& size);

    /**
     * @brief Шукає перший ідентифікатор тайла в діапазоні індексу.
     *
     * @param dir_offset Зміщення каталогу у файлі.
     * @param dir_size Розмір стисненого каталогу.
     * @param depth Глибина вкладеності каталогу.
     * @param first_id Перший ідентифікатор шуканого діапазону.
     * @param last_id Останній ідентифікатор шуканого діапазону.
     * @param[out] id Знайдений ідентифікатор тайла.
     * @return Result Результат пошуку.
     */
    Result findFirstTile(uint32_t dir_offset, uint32_t dir_size, uint8_t depth, uint32_t first_id, uint32_t last_id, uint32_t& id);
    /**
     * @brief Зчитує ціле число varint із буфера архіву.
     *
     * @param data Буфер даних.
     * @param size Розмір буфера.
     * @param[in,out] pos Позиція читання.
     * @param[out] value Прочитане число.
     * @return true Якщо число прочитано; false якщо дані некоректні.
     */
    static bool readVarint(const uint8_t* data, size_t size, size_t& pos, uint64_t& value);
    /**
     * @brief Обчислює ідентифікатор тайла PMTiles.
     *
     * @param zoom Масштаб тайла.
     * @param x Номер стовпця.
     * @param y Номер рядка.
     * @return Ідентифікатор тайла.
     */
    static uint32_t tileId(uint8_t zoom, uint32_t x, uint32_t y);
    /**
     * @brief Видаляє найдавніше використаний тайл із кешу.
     *
     * @return true Якщо тайл видалено; false якщо кеш порожній.
     */
    bool evictTile();

  private:
    FILE* _file{nullptr};
    CacheEntry* _cache{nullptr};
    uint8_t* _root_data{nullptr};
    uint8_t* _leaf_data{nullptr};
    size_t _root_data_size{0};
    size_t _leaf_data_size{0};
    size_t _cache_size{0};
    Bounds _bounds{};
    uint32_t _file_size{0};
    uint32_t _root_offset{0};
    uint32_t _root_size{0};
    uint32_t _leaf_offset{0};
    uint32_t _leaf_size{0};
    uint32_t _cached_leaf_offset{0};
    uint32_t _cached_leaf_size{0};
    uint32_t _tiles_offset{0};
    uint32_t _tiles_size{0};
    uint32_t _revision{0};
    uint8_t _internal_compression{0};
    uint8_t _tile_compression{0};
    uint8_t _min_zoom{0};
    uint8_t _max_zoom{0};
    uint8_t _cache_count{0};
    bool _is_acquired{false};
  };
}  // namespace pixeler

#endif
