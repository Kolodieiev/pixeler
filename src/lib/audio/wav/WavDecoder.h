#pragma once

#include <cstdint>

namespace pixeler
{
  struct WavInfo
  {
    uint32_t data_offset{0};
    uint32_t data_size{0};
    uint32_t sample_rate{0};
    uint16_t format{0};
    uint16_t channels{0};
    uint16_t bits{0};
    uint16_t block_align{0};
  };

  class WavDecoder
  {
  public:
    /**
     * @brief Читає RIFF/WAVE з пам'яті та перевіряє підтримуваний формат.
     *
     * @param data Байти файла.
     * @param size Кількість доступних байтів.
     * @param[out] info Формат і діапазон семплів.
     * @return true для підтримуваного WAV, false для пошкоджених чи непідтримуваних даних.
     */
    static bool parse(const uint8_t* data, uint32_t size, WavInfo& info);

    /**
     * @brief Перетворює один перевірений PCM або float семпл у діапазон [-1, 1].
     *
     * @param data Початок семпла.
     * @param format Код формату WAV.
     * @param bits Кількість бітів у семплі.
     * @return Нормалізоване значення семпла.
     */
    static float sample(const uint8_t* data, uint16_t format, uint16_t bits);
  };
}
