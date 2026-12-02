/**
 * @file MapInflate.h
 * @brief Розпакування gzip-даних мапи в PSRAM.
 */
#pragma once

#include <sdkconfig.h>

#if defined(CONFIG_IDF_TARGET_ESP32S3) || defined(CONFIG_IDF_TARGET_ESP32P4)

#include <stddef.h>
#include <stdint.h>

namespace pixeler
{
  class MapInflate final
  {
  public:
    enum class Result : uint8_t
    {
      OK,
      INVALID_DATA,
      TOO_LARGE,
      NO_MEMORY
    };

    /**
     * @brief Розпаковує один gzip-потік у PSRAM.
     * Успішно повернутий буфер належить викликачеві та звільняється через free().
     *
     * @param input Вхідний gzip-потік.
     * @param input_size Розмір вхідного потоку в байтах.
     * @param max_output_size Максимальний допустимий розмір розпакованих даних.
     * @param[out] output Вказівник на розпаковані дані або nullptr у разі помилки.
     * @param[out] output_size Розмір розпакованих даних.
     * @return Result Результат декомпресії.
     */
    static Result decompress(const uint8_t* input, size_t input_size, size_t max_output_size, uint8_t*& output, size_t& output_size);

  private:
    static void* allocate(void* opaque, unsigned int count, unsigned int size);
    static void release(void* opaque, void* address);
  };
}  // namespace pixeler

#endif
