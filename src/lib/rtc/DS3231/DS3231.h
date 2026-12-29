#pragma once
#include "./DS3231ComnConst.h"
#include "bus/I2C_Bus.h"
#include "defines.h"
#include "../IRtc.h"

namespace pixeler
{
  class DS3231 : public IRtc
  {
  public:
    /**
     * @brief Ініціалізує шину та перевіряє з'єднання з годинником.
     *
     * @param bus Вказівник на шину I2C (nullptr — шина за замовчуванням, порт 0).
     * @return true Якщо годинник доступний. false - інакше.
     */
    bool begin(I2C_Bus* bus = nullptr);

    /**
     * @brief Перевіряє прапорець зупинки генератора.
     *
     * @param[out] valid true, якщо прапорець не встановлено.
     * @return true Якщо прапорець прочитано. false - інакше.
     */
    bool isDateTimeValid(bool& valid) const;

    /**
     * @brief Перевіряє, чи дозволено роботу генератора від резервного живлення.
     *
     * @param[out] enabled true, якщо роботу дозволено.
     * @return true Якщо налаштування прочитано. false - інакше.
     */
    bool isBatteryOscillatorEnabled(bool& enabled) const;

    /**
     * @brief Дозволяє роботу генератора від резервного живлення.
     *
     * @return true Якщо налаштування записано. false - інакше.
     */
    bool enable() const;

    /**
     * @brief Забороняє роботу генератора від резервного живлення.
     *
     * @return true Якщо налаштування записано. false - інакше.
     */
    bool disable() const;

    /**
     * @brief Записує дату й час і скидає прапорець зупинки генератора.
     * Після запису дати прапорець скидається окремою транзакцією.
     * Корекція високосного року мікросхемою гарантована до 2100 року.
     *
     * @param date_time Дата й час у діапазоні 2000–2199 років.
     * @return true Якщо дату, час і прапорець записано. false - інакше.
     */
    bool setDateTime(const RtcDateTime& date_time) const override;

    /**
     * @brief Перевіряє з'єднання з годинником.
     *
     * @return true Якщо годинник відповідає. false - інакше.
     */
    bool isConnected() const;

    /**
     * @brief Зчитує дату й час DS3231.
     *
     * @param[out] date_time Прочитані дата й час.
     * @return true Якщо дату й час прочитано та вони коректні. false - інакше.
     */
    bool getDateTime(RtcDateTime& date_time) const override;

    /**
     * @brief Зчитує температуру вбудованого датчика.
     *
     * @param[out] temperature Температура у градусах Цельсія.
     * @return true Якщо температуру прочитано. false - інакше.
     */
    bool getTemperature(float& temperature) const;

    /**
     * @brief Обчислює день тижня для заданої дати.
     *
     * @param year Рік.
     * @param month Місяць від 1 до 12.
     * @param day_of_month День місяця.
     * @return День тижня від 1 (понеділок) до 7 (неділя).
     */
    uint8_t dayOfWeek(uint16_t year, uint8_t month, uint8_t day_of_month) const;

    /**
     * @brief Перетворює значення __DATE__ і __TIME__ на дату й час.
     *
     * @param date Значення у форматі __DATE__.
     * @param time Значення у форматі __TIME__.
     * @return Дата й час компіляції.
     */
    RtcDateTime compiledToRtcDateTime(const char* date, const char* time) const;

  private:
    /**
     * @brief Змінює стан генератора від резервного живлення.
     *
     * @param enabled true для дозволу роботи, false для заборони.
     * @return true Якщо налаштування записано. false - інакше.
     */
    bool setBatteryOscillatorEnabled(bool enabled) const;
  };
}  // namespace pixeler
