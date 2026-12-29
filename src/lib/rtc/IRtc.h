#pragma once

#include "RtcDateTime.h"

namespace pixeler
{
  class I2C_Bus;

  class IRtc
  {
  public:
    virtual ~IRtc() = default;

    /**
     * @brief Ініціалізує шину та перевіряє з'єднання з годинником.
     * Для DS1307 частота спільної шини I2C не повинна перевищувати 100 кГц.
     *
     * @param bus Вказівник на шину I2C (nullptr — шина за замовчуванням, порт 0).
     * @return true Якщо годинник доступний. false - інакше.
     */
    bool begin(I2C_Bus* bus = nullptr);

    /**
     * @brief Перевіряє з'єднання з годинником.
     *
     * @return true Якщо годинник відповідає. false - інакше.
     */
    bool isConnected() const;

    /**
     * @brief Зчитує дату й час годинника.
     *
     * @param[out] date_time Прочитані дата й час.
     * @return true Якщо дату й час прочитано та вони мають допустимі значення. false - інакше.
     */
    virtual bool getDateTime(RtcDateTime& date_time) const = 0;

    /**
     * @brief Встановлює дату й час годинника.
     *
     * @param date_time Дата й час для запису.
     * @return true Якщо дату й час встановлено. false - інакше.
     */
    virtual bool setDateTime(const RtcDateTime& date_time) const = 0;

  protected:
    /**
     * @brief Зчитує спільні регістри дати й часу.
     *
     * @param[out] date_time Прочитані дата й час.
     * @param has_century Вказує на наявність біта століття в регістрі місяця.
     * @return true Якщо дату й час прочитано та вони коректні. false - інакше.
     */
    bool readDateTime(RtcDateTime& date_time, bool has_century) const;

    /**
     * @brief Записує спільні регістри дати й часу.
     *
     * @param date_time Дата й час для запису.
     * @param has_century Вказує на наявність біта століття в регістрі місяця.
     * @param seconds_flags Прапорці для регістра секунд.
     * @return true Якщо дату й час записано. false - інакше.
     */
    bool writeDateTime(const RtcDateTime& date_time, bool has_century, uint8_t seconds_flags) const;

    I2C_Bus* _i2c{nullptr};
  };
}  // namespace pixeler
