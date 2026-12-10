#pragma once

#include "IResLoader.h"
#include "ImageResource.h"

struct jpeg_file_tag;
struct jpeg_draw_tag;

namespace pixeler
{
  class JpegLoader : public IResLoader
  {
  public:
    /**
     * @brief Завантажує baseline JPEG у буфер RGB565.
     *
     * @param path Шлях до файлу без точки монтування.
     * @param name Необов'язкове ім'я ресурсу.
     * @return ImageResource* Завантажений ресурс або nullptr у разі помилки.
     */
    ImageResource* load(const char* path, const char* name = nullptr) override;

  private:
    /**
     * @brief Читає дані відкритого JPEG-файлу.
     *
     * @param file Стан файлу декодера.
     * @param[out] buffer Буфер для прочитаних байтів.
     * @param length Максимальна кількість байтів.
     * @return int32_t Кількість прочитаних байтів.
     */
    static int32_t readFile(jpeg_file_tag* file, uint8_t* buffer, int32_t length);

    /**
     * @brief Переміщує позицію читання JPEG-файлу.
     *
     * @param file Стан файлу декодера.
     * @param position Нова позиція від початку файлу.
     * @return int32_t Нова позиція або -1 у разі помилки.
     */
    static int32_t seekFile(jpeg_file_tag* file, int32_t position);

    /**
     * @brief Копіює декодований блок пікселів у буфер зображення.
     *
     * @param block Декодований блок і контекст зображення.
     * @return int 1 у разі успіху, 0 у разі помилки.
     */
    static int drawBlock(jpeg_draw_tag* block);
  };
}  // namespace pixeler
