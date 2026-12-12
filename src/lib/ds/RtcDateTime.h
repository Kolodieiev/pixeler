#pragma once
#include "defines.h"

namespace pixeler
{
  struct RtcDateTime
  {
    uint16_t year;
    uint8_t second;
    uint8_t minute;
    uint8_t hour;
    uint8_t day_of_month;
    uint8_t month;

    /**
     * @brief Порівнює всі поля дати й часу.
     *
     * @param date_time Дата й час для порівняння.
     * @return true Якщо всі поля однакові. false - інакше.
     */
    bool operator==(const RtcDateTime& date_time) const
    {
      if (this == &date_time)
        return true;

      return this->second == date_time.second &&
          this->minute == date_time.minute &&
          this->hour == date_time.hour &&
          this->day_of_month == date_time.day_of_month &&
          this->month == date_time.month &&
          this->year == date_time.year;
    }

    /**
     * @brief Порівнює всі поля дати й часу на відмінність.
     *
     * @param date_time Дата й час для порівняння.
     * @return true Якщо хоча б одне поле відрізняється. false - інакше.
     */
    bool operator!=(const RtcDateTime& date_time) const
    {
      return !(*this == date_time);
    }

    /**
     * @brief Обчислює день тижня за датою.
     *
     * @return День від 0 (понеділок) до 6 (неділя); 0 для недопустимих полів.
     */
    uint8_t dayOfWeek() const
    {
      if (year == 0u || month < 1u || month > 12u || day_of_month < 1u || day_of_month > 31u)
        return 0u;

      const uint8_t offsets[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
      const uint32_t adjusted_year = year - (month < 3u ? 1u : 0u);
      const uint32_t sunday_based = (adjusted_year + adjusted_year / 4u - adjusted_year / 100u +
                                     adjusted_year / 400u + offsets[month - 1u] + day_of_month) %
          7u;
      return (sunday_based + 6u) % 7u;
    }

    /**
     * @brief Форматує години й хвилини.
     *
     * @return Час у форматі HH:MM.
     */
    String timeToStr() const
    {
      String temp_str;

      if (hour < 10)
      {
        temp_str = "0";
        temp_str += hour;
      }
      else
      {
        temp_str = hour;
      }
      temp_str += ":";

      if (minute < 10)
        temp_str += "0";
      temp_str += minute;

      return temp_str;
    }

    /**
     * @brief Форматує дату.
     *
     * @return Дата у форматі DD.MM.рік; рік виводиться без доповнення нулями.
     */
    String dateToStr() const
    {
      String temp_str;

      if (day_of_month < 10)
      {
        temp_str = "0";
        temp_str += day_of_month;
      }
      else
      {
        temp_str = day_of_month;
      }
      temp_str += ".";

      if (month < 10)
        temp_str += "0";
      temp_str += month;
      temp_str += ".";

      temp_str += year;

      return temp_str;
    }
  };

}  // namespace pixeler
