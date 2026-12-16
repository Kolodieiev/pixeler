#pragma once

#include "ImageResource.h"
#include "manager/FileManager.h"

namespace pixeler
{
  struct ImageFile
  {
    FILE* file;
    int32_t offset;
    bool failed{false};

    /**
     * @brief Завантажує окремий файл зображення у форматі RGB565.
     *
     * @param path Шлях до файлу.
     * @param name Необов'язкове ім'я ресурсу.
     * @param decode Декодер вмісту файлу.
     * @return Ресурс або nullptr у разі помилки.
     */
    static ImageResource* load(const char* path, const char* name,
                               uint16_t* (*decode)(FILE*, size_t, size_t, uint16_t&, uint16_t&, bool))
    {
      struct stat file_stat;
      if (!_fs.readStat(file_stat, path) || file_stat.st_size <= 0 || file_stat.st_size > INT32_MAX)
        return nullptr;

      FILE* file = _fs.openFile(path, "rb");
      if (!file)
        return nullptr;

      uint16_t width, height;
      uint16_t* pixels = decode(file, 0, file_stat.st_size, width, height, false);
      if (!_fs.closeFile(file))
        log_e("Не вдалося закрити файл зображення: %s", path);
      if (!pixels)
        return nullptr;

      const size_t size = static_cast<size_t>(width) * height * sizeof(uint16_t);
      return new ImageResource(name ? name : path, pixels, size, width, height);
    }

    /**
     * @brief Читає лише в межах зображення, навіть якщо воно вкладене в аудіофайл.
     *
     * @param[in,out] source Стан файлу декодера.
     * @param[out] buffer Буфер для прочитаних байтів.
     * @param length Максимальна кількість байтів.
     * @return Кількість прочитаних байтів.
     */
    template <typename T>
    static int32_t read(T* source, uint8_t* buffer, int32_t length)
    {
      ImageFile* context = static_cast<ImageFile*>(source->fHandle);
      const int32_t remaining = source->iSize - source->iPos;
      if (remaining <= 0 || length <= 0)
        return 0;

      if (length > remaining)
        length = remaining;

      const size_t bytes = _fs.readFromFile(context->file, buffer, length);
      if (bytes != static_cast<size_t>(length))
        context->failed = true;

      source->iPos += bytes;
      return bytes;
    }

    /**
     * @brief Змінює позицію читання відносно початку зображення.
     *
     * @param[in,out] source Стан файлу декодера.
     * @param position Нова позиція.
     * @return Нова позиція або -1 у разі помилки.
     */
    template <typename T>
    static int32_t seek(T* source, int32_t position)
    {
      ImageFile* context = static_cast<ImageFile*>(source->fHandle);
      if (position < 0 || position > source->iSize || !_fs.seekPos(context->file, context->offset + position))
      {
        context->failed = true;
        return -1;
      }

      source->iPos = position;
      return position;
    }
  };
}  // namespace pixeler
