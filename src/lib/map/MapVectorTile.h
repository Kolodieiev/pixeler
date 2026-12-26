/**
 * @file MapVectorTile.h
 * @brief Доступ до шарів, атрибутів і геометрії векторного MVT-тайла.
 * @details Зрізи посилаються на вихідний буфер і дійсні лише протягом його життя.
 */
#pragma once

#include <sdkconfig.h>

#if defined(CONFIG_IDF_TARGET_ESP32S3) || defined(CONFIG_IDF_TARGET_ESP32P4) || defined(CONFIG_IDF_TARGET_ESP32S31)

#include <stddef.h>
#include <stdint.h>

namespace pixeler
{
  class MapVectorTile final
  {
  public:
    struct Slice
    {
      const uint8_t* data{nullptr};
      size_t size{0};
    };

    struct Layer
    {
      Slice data;
      Slice name;
      const Slice* value_index{nullptr};
      size_t value_count{0};
      size_t keys_pos{0};
      size_t values_pos{0};
      uint32_t extent{4096};
      bool has_keys{false};
      bool has_values{false};
    };

    struct Feature
    {
      Slice tags;
      Slice geometry;
      uint32_t type{0};
    };

    enum class Status : uint8_t
    {
      OK,
      END,
      INVALID
    };

    class Geometry final
    {
    public:
      enum class Command : uint8_t
      {
        MOVE_TO = 1,
        LINE_TO = 2,
        CLOSE_PATH = 7
      };

      /**
       * @brief Створює читач геометрії без копіювання даних.
       *
       * @param geometry Зріз геометрії.
       */
      explicit Geometry(Slice geometry);
      /**
       * @brief Повертає наступну команду геометрії та поточну координату тайла.
       *
       * @param[out] command Тип команди.
       * @param[out] x Горизонтальна координата.
       * @param[out] y Вертикальна координата.
       * @return Status Результат читання команди.
       */
      Status next(Command& command, int32_t& x, int32_t& y);

    private:
      Slice _data;
      size_t _pos{0};
      int32_t _x{0};
      int32_t _y{0};
      uint32_t _remaining{0};
      uint8_t _command{0};
      bool _invalid{false};
    };

    /**
     * @brief Створює читач тайла без копіювання даних.
     *
     * @param data Зріз даних тайла.
     */
    explicit MapVectorTile(Slice data);
    /**
     * @brief Послідовно читає шари тайла без копіювання їхніх даних.
     *
     * @param[in,out] cursor Позиція читання; перед першим викликом дорівнює нулю.
     * @param[out] layer Прочитаний шар.
     * @return Status Результат читання.
     */
    Status nextLayer(size_t& cursor, Layer& layer) const;

    /**
     * @brief Послідовно читає об'єкти шару без копіювання їхніх даних.
     *
     * @param layer Шар тайла.
     * @param[in,out] cursor Позиція читання; перед першим викликом дорівнює нулю.
     * @param[out] feature Прочитаний об'єкт.
     * @return Status Результат читання.
     */
    static Status nextFeature(const Layer& layer, size_t& cursor, Feature& feature);

    /**
     * @brief Створює необов'язковий індекс значень шару в буфері виклику.
     * Якщо буфер замалий або індекс неможливо побудувати, використовується звичайний пошук.
     * Буфер і дані тайла повинні залишатися дійсними під час використання шару;
     * повторне використання буфера робить попередній індекс недійсним.
     *
     * @param[in,out] layer Шар тайла.
     * @param buffer Буфер індексу.
     * @param capacity Кількість елементів буфера.
     */
    static void indexValues(Layer& layer, Slice* buffer, size_t capacity);

    /**
     * @brief Знаходить рядковий атрибут об'єкта.
     *
     * @param layer Шар тайла.
     * @param feature Об'єкт шару.
     * @param key Назва атрибута.
     * @param[out] value Зріз рядка в даних тайла; нуль-термінатор не гарантовано.
     * @return Status END, якщо ключ відсутній або значення має інший тип.
     */
    static Status getString(const Layer& layer, const Feature& feature, const char* key, Slice& value);

    /**
     * @brief Знаходить цілий числовий атрибут об'єкта.
     *
     * @param layer Шар тайла.
     * @param feature Об'єкт шару.
     * @param key Назва атрибута.
     * @param[out] value Значення атрибута.
     * @return Status Результат пошуку.
     */
    static Status getInteger(const Layer& layer, const Feature& feature, const char* key, int64_t& value);

    /**
     * @brief Порівнює зріз з нуль-термінованим рядком.
     *
     * @param value Зріз даних.
     * @param text Рядок для порівняння.
     * @return true Якщо значення збігаються. false - інакше.
     */
    static bool equals(Slice value, const char* text);

  private:
    struct Field
    {
      Slice bytes;
      uint64_t number{0};
      uint32_t id{0};
      uint8_t wire{0};
    };

    /**
     * @brief Зчитує число varint зі зрізу.
     *
     * @param data Вхідні дані.
     * @param[in,out] pos Позиція читання.
     * @param[out] value Прочитане число.
     * @return true Якщо число прочитано; false якщо дані некоректні.
     */
    static bool varint(Slice data, size_t& pos, uint64_t& value);
    /**
     * @brief Зчитує одне поле protobuf зі зрізу.
     *
     * @param data Вхідні дані.
     * @param[in,out] pos Позиція читання.
     * @param[out] result Прочитане поле.
     * @return Status Результат читання.
     */
    static Status field(Slice data, size_t& pos, Field& result);
    /**
     * @brief Знаходить закодоване значення атрибута об'єкта.
     *
     * @param layer Шар тайла.
     * @param feature Об'єкт шару.
     * @param key Назва атрибута.
     * @param[out] encoded_value Зріз закодованого значення.
     * @return Status Результат пошуку.
     */
    static Status attribute(const Layer& layer, const Feature& feature, const char* key, Slice& encoded_value);

  private:
    Slice _data;
  };
}  // namespace pixeler

#endif
