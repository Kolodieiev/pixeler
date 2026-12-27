#pragma once

#include <cstdint>

namespace pixeler
{
  class AmrDecoder
  {
  public:
    AmrDecoder() = default;
    ~AmrDecoder();
    AmrDecoder(const AmrDecoder&) = delete;
    AmrDecoder& operator=(const AmrDecoder&) = delete;

    /**
     * @brief Створює або скидає стан декодера AMR-NB.
     *
     * @return true після ініціалізації, false при нестачі пам'яті.
     */
    bool init();

    /**
     * @brief Декодує один перевірений кадр AMR-NB у 160 моносемплів.
     *
     * @param data Кадр разом із заголовком.
     * @param size Кількість доступних байтів.
     * @param[out] samples Буфер щонайменше на 160 семплів.
     * @return Кількість спожитих байтів або нуль за некоректного кадру.
     */
    uint32_t decode(const uint8_t* data, uint32_t size, int16_t* samples);

  private:
    void* _state{nullptr};
  };
}
