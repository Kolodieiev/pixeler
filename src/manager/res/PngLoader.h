#pragma once

#include <cstdio>

#include "IResLoader.h"
#include "ImageResource.h"

struct png_draw_tag;

namespace pixeler
{
  class PngLoader : public IResLoader
  {
  public:
    /**
     * @brief Завантажує PNG у RGB565. Повністю прозорі пікселі отримують
     * COLOR_TRANSPARENT, напівпрозорі змішуються з чорним тлом.
     *
     * @param path Шлях до файлу без точки монтування.
     * @param name Необов'язкове ім'я ресурсу.
     * @return Завантажений ресурс або nullptr у разі помилки.
     */
    ImageResource* load(const char* path, const char* name = nullptr) override;

    /**
     * @brief Декодує PNG з ділянки файлу, змінюючи позицію читання.
     *
     * @param file Відкритий файл.
     * @param offset Початок PNG у файлі.
     * @param length Розмір PNG у байтах.
     * @param[out] width Ширина зображення або 0 у разі помилки.
     * @param[out] height Висота зображення або 0 у разі помилки.
     * @param psram_only Чи дозволено виділяти пікселі лише в PSRAM.
     * @return Буфер RGB565 для звільнення через free() або nullptr у разі помилки.
     */
    static uint16_t* decode(FILE* file, size_t offset, size_t length, uint16_t& width, uint16_t& height, bool psram_only);

    /**
     * @brief Декодує PNG з пам'яті у готовий буфер RGB565.
     *
     * @param data Байти PNG.
     * @param length Розмір PNG у байтах.
     * @param[out] pixels Буфер на width × height пікселів.
     * @param width Очікувана ширина.
     * @param height Очікувана висота.
     * @return true після декодування всіх рядків, false за помилки чи невідповідності розміру.
     */
    static bool decodeMemory(uint8_t* data, size_t length, uint16_t* pixels, uint16_t width, uint16_t height);

  private:
    /**
     * @brief Перетворює черговий рядок PNG безпосередньо в кінцевий буфер.
     *
     * @param row Дані рядка та контекст зображення.
     * @return 1 для продовження або 0 у разі помилки.
     */
    static int drawRow(png_draw_tag* row);
  };
}  // namespace pixeler
