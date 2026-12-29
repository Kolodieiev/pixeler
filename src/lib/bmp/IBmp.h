#pragma once
#include <stdint.h>

namespace pixeler
{
  class I2C_Bus;

  struct BmpSample
  {
    float temperature_c;
    float pressure_pa;
  };

  class IBmp
  {
  public:
    virtual ~IBmp() = default;

    /**
     * @brief Ініціалізує датчик і зчитує його калібрувальні коефіцієнти.
     *
     * @param bus Вказівник на шину I2C (nullptr — шина за замовчуванням, порт 0).
     * @return true Якщо датчик ініціалізовано. false - інакше.
     */
    virtual bool begin(I2C_Bus* bus = nullptr) = 0;

    /**
     * @brief Виконує вимірювання температури й атмосферного тиску.
     *
     * @param[out] sample Температура в градусах Цельсія та тиск у паскалях.
     * @return true Якщо вимірювання виконано. false - інакше.
     */
    virtual bool read(BmpSample& sample) const = 0;
  };
}  // namespace pixeler
