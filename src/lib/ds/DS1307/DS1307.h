#pragma once

#include "../IRtc.h"

namespace pixeler
{
  class DS1307 : public IRtc
  {
  public:
    enum Output : uint8_t
    {
      OUTPUT_LOW,
      OUTPUT_HIGH,
      OUTPUT_1_HZ,
      OUTPUT_4096_HZ,
      OUTPUT_8192_HZ,
      OUTPUT_32768_HZ
    };

    /**
     * @brief Зчитує дату й час DS1307.
     *
     * @param[out] date_time Прочитані дата й час.
     * @return true Якщо дату й час прочитано та вони коректні. false - інакше.
     */
    bool getDateTime(RtcDateTime& date_time) const override;

    /**
     * @brief Записує дату й час, не змінюючи стан генератора.
     *
     * @param date_time Дата й час у діапазоні 2000–2099 років.
     * @return true Якщо дату й час записано. false - інакше.
     */
    bool setDateTime(const RtcDateTime& date_time) const override;

    /**
     * @brief Зчитує стан генератора годинника.
     *
     * @param[out] running true, якщо генератор увімкнений.
     * @return true Якщо стан прочитано. false - інакше.
     */
    bool isRunning(bool& running) const;

    /**
     * @brief Вмикає або зупиняє генератор годинника.
     *
     * @param enabled true для ввімкнення, false для зупинки.
     * @return true Якщо стан встановлено. false - інакше.
     */
    bool setRunning(bool enabled) const;

    /**
     * @brief Налаштовує вихід SQW/OUT.
     *
     * @param output Рівень або частота вихідного сигналу.
     * @return true Якщо налаштування записано. false - інакше.
     */
    bool setOutput(Output output) const;

    /**
     * @brief Зчитує дані з 56-байтової пам'яті DS1307.
     *
     * @param offset Зміщення від початку пам'яті.
     * @param[out] data Буфер для прочитаних даних.
     * @param size Кількість байтів.
     * @return true Якщо дані прочитано. false - інакше.
     */
    bool readRam(uint8_t offset, void* data, uint8_t size) const;

    /**
     * @brief Записує дані до 56-байтової пам'яті DS1307.
     *
     * @param offset Зміщення від початку пам'яті.
     * @param data Буфер із даними для запису.
     * @param size Кількість байтів.
     * @return true Якщо дані записано. false - інакше.
     */
    bool writeRam(uint8_t offset, const void* data, uint8_t size) const;
  };
}  // namespace pixeler
