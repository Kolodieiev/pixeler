/**
 * @file I2C_Bus.h
 * @brief Абстакція над бібліотекою I2C
 * @details Загортає стандартні виклики I2C в зручніші методи, задля уникнення дублювання коду.
 */

#pragma once
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include <vector>

#include "defines.h"
#include "i2c_config.h"

class TwoWire;

namespace pixeler
{
  class I2C_Bus
  {
  public:
    enum I2C_MODE : uint8_t
    {
      I2C_MODE_MASTER = 0,
      I2C_MODE_SLAVE
    };

    /**
     * @brief Повертає екземпляр шини I2C для вказаного номера контролера (0 - Wire, 1 - Wire1).
     *
     * @param bus_num Номер контролера I2C (0 або 1).
     * @return I2C_Bus* - Вказівник на об'єкт шини.
     * @return nullptr - Якщо номер контролера не підтримується.
     */
    static I2C_Bus* getBus(uint8_t bus_num);

    /**
     * @brief Ініціалізує шину I2C з явно вказаними пінами та частотою або збільшує лічильник користувачів.
     * Якщо шина вже ініціалізована з іншими пінами або в іншому режимі — повертає false.
     * Якщо запитано іншу частоту в режимі master — встановлює меншу з частот.
     *
     * @param sda_pin Номер піна SDA. Повинен бути >= 0.
     * @param scl_pin Номер піна SCL. Повинен бути >= 0 і відмінним від sda_pin.
     * @param freq Бажана частота шини I2C у Гц (0 — частота за замовчуванням).
     * @param mode Режим, в якому буде працювати пристрій.
     * @param slave_addr Адреса веденого пристрою для режиму I2C_MODE_SLAVE.
     * @param receive_callback Обробник вхідних даних для режиму I2C_MODE_SLAVE.
     * @param request_callback Обробник запитів даних для режиму I2C_MODE_SLAVE.
     * @return true - Якщо ініціалізацію виконано успішно або шина вже активна з тими самими пінами.
     * @return false - Інакше.
     */
    bool begin(int8_t sda_pin, int8_t scl_pin, uint32_t freq = 0u, I2C_MODE mode = I2C_MODE_MASTER, uint8_t slave_addr = 0, void (*receive_callback)(int) = nullptr, void (*request_callback)() = nullptr);

    /**
     * @brief Зменшує лічильник користувачів шини I2C та деініціалізує її, коли лічильник досягає 0.
     *
     */
    void end();

    /**
     * @brief Перевіряє, чи є з'єднання з I2C-пристроєм за вказаною адресою.
     *
     * @param addr Адреса I2C-пристрою.
     * @return true - Якщо з'єднання наявне.
     * @return false - Інакше.
     */
    bool hasConnect(uint8_t addr) const;

    /**
     * @brief Записує дані до I2C-пристрою за вказаною адресою.
     *
     * @param addr Адреса I2C-пристрою.
     * @param data_buff Буфер з даними.
     * @param data_size Розмір даних.
     * @return true - Якщо дані було успішно записано.
     * @return false - Інакше.
     */
    bool write(uint8_t addr, const void* data_buff, size_t data_size) const;

    /**
     * @brief Записує дані до 8-бітного регістра I2C-пристрою за вказаними адресами.
     *
     * @param addr Адреса I2C-пристрою.
     * @param data_buff Буфер з даними.
     * @param reg Адреса регістра.
     * @param data_size Розмір даних.
     * @return true - Якщо дані було успішно записано.
     * @return false - Інакше.
     */
    bool writeRegister8(uint8_t addr, uint8_t reg, const void* data_buff, size_t data_size) const;

    /**
     * @brief Записує дані до 16-бітного регістра I2C-пристрою за вказаними адресами.
     *
     * @param addr Адреса I2C-пристрою.
     * @param data_buff Буфер з даними.
     * @param reg Адреса регістра.
     * @param data_size Розмір даних.
     * @return true - Якщо дані було успішно записано.
     * @return false - Інакше.
     */
    bool writeRegister16(uint8_t addr, uint16_t reg, const void* data_buff, size_t data_size) const;

    /**
     * @brief Читає дані з 8-бітного регістра I2C-пристрою за вказаними адресами.
     *
     * @param addr Адреса I2C-пристрою.
     * @param reg Адреса регістра.
     * @param out_data_buff Буфер для вхідних даних.
     * @param data_size Розмір даних.
     * @return true - Якщо дані було успішно прочитано.
     * @return false - Інакше.
     */
    bool readRegister8(uint8_t addr, uint8_t reg, void* out_data_buff, uint8_t data_size = 1) const;

    /**
     * @brief Читає 8-бітний регістр із повторним START між записом адреси та читанням.
     *
     * @param addr Адреса I2C-пристрою.
     * @param reg Адреса регістра.
     * @param[out] out_data_buff Буфер для прочитаних даних.
     * @param data_size Кількість байтів для читання.
     * @return true Якщо всі дані прочитано. false - інакше.
     */
    bool readRegister8RepeatedStart(uint8_t addr, uint8_t reg, void* out_data_buff, uint8_t data_size = 1) const;

    /**
     * @brief Читає дані з 16-бітного регістра I2C-пристрою за вказаними адресами.
     *
     * @param addr Адреса I2C-пристрою.
     * @param reg Адреса регістра.
     * @param out_data_buff Буфер для вхідних даних.
     * @param data_size Розмір даних.
     * @return true - Якщо дані було успішно прочитано.
     * @return false - Інакше.
     */
    bool readRegister16(uint8_t addr, uint16_t reg, void* out_data_buff, uint8_t data_size = 1) const;

    /**
     * @brief Читає дані з I2C-пристрою за вказаною адресою.
     *
     * @param addr Адреса I2C-пристрою.
     * @param out_data_buff Буфер для вхідних даних.
     * @param data_size Розмір даних.
     * @return true - Якщо дані було успішно прочитано.
     * @return false - Інакше.
     */
    bool read(uint8_t addr, void* out_data_buff, uint8_t data_size) const;

    /**
     * @brief Розпочинає безперервне пересилання даних до I2C-пристрою за вказаною адресою.
     * Транзакцію необхідно завершити викликом endTransmission() з того самого завдання.
     *
     * @param addr Адреса I2C-пристрою.
     */
    void beginTransmission(uint8_t addr) const;

    /**
     * @brief Завершує поточне безперервне пересилання даних до I2C-пристрою.
     *
     * @return true - Якщо транзакція виконана успішно.
     * @return false - Інакше.
     */
    bool endTransmission() const;

    /**
     * @brief Надсилає буфер даних до поточної відкритої транзакції з I2C-пристроєм.
     *
     * @param data_buff Буфер з даними.
     * @param data_size Розмір даних.
     * @return true - Якщо всі дані було успішно записано.
     * @return false - Інакше.
     */
    bool send(const void* data_buff, size_t data_size = 1) const;

    /**
     * @brief Читає дані з відкритої транзакції з I2C-пристроєм.
     *
     * @param out_data_buff Буфер, до якого будуть записані прочитані дані.
     * @param data_size Розмір очікуваних даних.
     * @return true - Якщо всі дані було успішно прочитано.
     * @return false - Інакше.
     */
    bool receive(void* out_data_buff, size_t data_size = 1) const;

    /**
     * @brief Повертає стан ініціалізації шини I2C.
     *
     * @return true - Якщо шина була ініціалізована.
     * @return false - Інакше.
     */
    bool isInited() const;

    /**
     * @brief Сканує активну шину I2C у режимі master.
     *
     * @return Адреси пристроїв, що відповіли, або порожній список, якщо шина недоступна.
     */
    std::vector<uint8_t> scanBus() const;

    /**
     * @brief Сканує шину з тимчасовими параметрами та відновлює її попередній стан.
     *
     * @param sda Пін даних.
     * @param scl Пін тактування.
     * @param frequency Частота в герцах.
     * @param[out] addresses Адреси пристроїв, що відповіли.
     * @return true Якщо сканування та відновлення успішні, false у разі помилки.
     */
    bool scanBus(int sda, int scl, uint32_t frequency, std::vector<uint8_t>& addresses);

    /**
     * @brief Збільшує буфери до вказаного мінімального розміру.
     *
     * @param buffer_size Мінімальний розмір буферів у байтах.
     */
    void setBufferSize(size_t buffer_size);

    /**
     * @brief Забезпечує мінімальний розмір буферів без їх зменшення.
     * Збільшення неможливе в активному slave-режимі або під час відкритої транзакції.
     *
     * @param buffer_size Мінімальний розмір буферів у байтах.
     * @return true Якщо розмір буферів достатній. false - інакше.
     */
    bool ensureBufferSize(size_t buffer_size);

    /**
     * @brief Явно змінює розмір буферів до ініціалізації або після end().
     *
     * @param buffer_size Новий розмір буферів у байтах.
     * @return true Якщо розмір встановлено. false - інакше.
     */
    bool resizeBuffer(size_t buffer_size);

    /**
     * @brief Повертає налаштований розмір буферів.
     *
     * @return Розмір буферів у байтах або 0, якщо розмір не встановлено чи блокування недоступне.
     */
    size_t getBufferSize() const;

    ~I2C_Bus();

    I2C_Bus(const I2C_Bus&) = delete;
    I2C_Bus& operator=(const I2C_Bus&) = delete;

    I2C_Bus(I2C_Bus&&) = delete;
    I2C_Bus& operator=(I2C_Bus&&) = delete;

  private:
    friend class I2C_BusGuard;

    explicit I2C_Bus(uint8_t bus_num);

    static constexpr uint8_t MAX_BUS_COUNT = 2u;
    static I2C_Bus* _buses[MAX_BUS_COUNT];

    TwoWire* _wire{nullptr};
    size_t _buffer_size{0u};
    SemaphoreHandle_t _mutex{nullptr};
    mutable TaskHandle_t _transaction_owner{nullptr};
    uint32_t _freq{0u};
    uint32_t _ref_count{0u};
    uint8_t _bus_num{0u};
    uint8_t _slave_addr{0u};
    int8_t _sda_pin{-1};
    int8_t _scl_pin{-1};
    I2C_MODE _mode{I2C_MODE_MASTER};
    bool _is_inited{false};
    bool _needs_cleanup{false};
  };
}  // namespace pixeler
