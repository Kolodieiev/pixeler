#pragma once
#include "../IBmp.h"

namespace pixeler
{
  class BMP180 : public IBmp
  {
  public:
    enum Oversampling : uint8_t
    {
      ULTRA_LOW_POWER = 0,
      STANDARD,
      HIGH_RESOLUTION,
      ULTRA_HIGH_RESOLUTION
    };

    /**
     * @brief Ініціалізує BMP180 і зчитує калібрувальні коефіцієнти.
     *
     * @param bus Вказівник на шину I2C (nullptr — шина за замовчуванням, порт 0).
     * @return true Якщо датчик ініціалізовано. false - інакше.
     */
    bool begin(I2C_Bus* bus = nullptr) override;

    /**
     * @brief Встановлює режим вимірювання тиску.
     *
     * @param oversampling Режим передискретизації.
     * @return true Якщо режим встановлено. false - якщо значення недопустиме.
     */
    bool setOversampling(Oversampling oversampling);

    /**
     * @brief Виконує послідовне вимірювання температури й тиску.
     *
     * @param[out] sample Результат вимірювання.
     * @return true Якщо вимірювання виконано. false - інакше.
     */
    bool read(BmpSample& sample) const override;

  private:
    /**
     * @brief Перевіряє, чи завершено поточне вимірювання.
     *
     * @return true Якщо датчик готовий. false - якщо він зайнятий або читання стану не вдалося.
     */
    bool isReady() const;

    I2C_Bus* _i2c{nullptr};
    int16_t _ac1{0};
    int16_t _ac2{0};
    int16_t _ac3{0};
    uint16_t _ac4{0};
    uint16_t _ac5{0};
    uint16_t _ac6{0};
    int16_t _b1{0};
    int16_t _b2{0};
    int16_t _mc{0};
    int16_t _md{0};
    Oversampling _oversampling{STANDARD};
    bool _is_inited{false};
  };
}  // namespace pixeler
