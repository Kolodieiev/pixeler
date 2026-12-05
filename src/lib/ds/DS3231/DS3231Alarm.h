#pragma once

#include "DS3231.h"

namespace pixeler
{
  struct DS3231AlarmTime
  {
    uint8_t hour;
    uint8_t minute;
  };

  class DS3231Alarm
  {
  public:
    /**
     * @brief Зчитує стан переривання будильника 2.
     *
     * @param[out] enabled true, якщо переривання ввімкнено.
     * @return true Якщо стан прочитано. false - інакше.
     */
    bool isEnabled(bool& enabled) const;

    /**
     * @brief Зчитує прапорець спрацювання будильника 2.
     *
     * @param[out] alarmed true, якщо будильник спрацював.
     * @return true Якщо прапорець прочитано. false - інакше.
     */
    bool isAlarmed(bool& alarmed) const;

    /**
     * @brief Встановлює щоденне спрацювання будильника 2 за годинами й хвилинами.
     *
     * @param alarm_time Час спрацювання у 24-годинному форматі.
     * @return true Якщо час записано. false - інакше.
     */
    bool setAlarmData(const DS3231AlarmTime& alarm_time) const;

    /**
     * @brief Зчитує час будильника 2.
     *
     * @param[out] alarm_time Прочитаний час.
     * @return true Якщо час прочитано та він коректний. false - інакше.
     */
    bool getAlarmTime(DS3231AlarmTime& alarm_time) const;

    /**
     * @brief Вмикає переривання будильника 2.
     *
     * @param enable_without_external_power Вмикає BBSQW для роботи виходу від резервного живлення.
     * @return true Якщо налаштування записано. false - інакше.
     */
    bool enable(bool enable_without_external_power) const;

    /**
     * @brief Вимикає переривання будильника 2.
     *
     * @return true Якщо налаштування записано. false - інакше.
     */
    bool disable() const;

    /**
     * @brief Скидає прапорець спрацювання будильника 2.
     *
     * @return true Якщо прапорець скинуто. false - інакше.
     */
    bool procAlarm() const;

  private:
    const uint8_t REG_ALARMTWO = 0x0B;
    const uint8_t REG_ALARMTWO_SIZE = 3;

    // control bits
    const uint8_t DS3231_CNTRL_BIT_A2IE = 1;

    // status bits
    const uint8_t DS3231_A1F = 0;
    const uint8_t DS3231_A2F = 1;
    const uint8_t DS3231_AIFMASK = (_BV(DS3231_A1F) | _BV(DS3231_A2F));
  };
}  // namespace pixeler
