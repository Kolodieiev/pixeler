#pragma once

#include <cstdio>

#include "IResLoader.h"
#include "ImageResource.h"

struct jpeg_draw_tag;

namespace pixeler
{
  class JpegLoader : public IResLoader
  {
  public:
    /**
     * @brief Завантажує baseline або progressive JPEG у буфер RGB565.
     *
     * @param path Шлях до файлу без точки монтування.
     * @param name Необов'язкове ім'я ресурсу.
     * @return ImageResource* Завантажений ресурс або nullptr у разі помилки.
     */
    ImageResource* load(const char* path, const char* name = nullptr) override;

    /**
     * @brief Декодує baseline або progressive JPEG з ділянки файлу, змінюючи позицію читання.
     *
     * @param file Відкритий файл.
     * @param offset Початок JPEG у файлі.
     * @param length Розмір JPEG у байтах.
     * @param[out] width Ширина декодованого зображення.
     * @param[out] height Висота декодованого зображення.
     * @param psram_only Чи дозволено виділяти пікселі лише в PSRAM.
     * @return Буфер RGB565 для звільнення через free() або nullptr у разі помилки.
     */
    static uint16_t* decode(FILE* file, size_t offset, size_t length, uint16_t& width, uint16_t& height, bool psram_only);

  private:
    /**
     * @brief Копіює декодований блок пікселів у буфер зображення.
     *
     * @param block Декодований блок і контекст зображення.
     * @return int 1 у разі успіху, 0 у разі помилки.
     */
    static int drawBlock(jpeg_draw_tag* block);
  };
}  // namespace pixeler
