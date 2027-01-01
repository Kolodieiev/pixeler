/**
 * @file I2cSlaveLink.h
 * @brief Контролер I2C Slave із чергами команд/фреймів та рівневим керуванням піном переривання INT.
 */
#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>

#include "bus/I2C_Bus.h"
#include "protocol/LoraWtProtocol.h"

class I2cSlaveLink
{
public:
  struct IncomingCommand
  {
    uint8_t data[lora_wt::WT_I2C_BUFFER_SIZE];
    uint8_t len;
  };

  I2cSlaveLink() = default;
  ~I2cSlaveLink();

  I2cSlaveLink(const I2cSlaveLink&) = delete;
  I2cSlaveLink& operator=(const I2cSlaveLink&) = delete;
  I2cSlaveLink(I2cSlaveLink&&) = delete;
  I2cSlaveLink& operator=(I2cSlaveLink&&) = delete;

  /**
   * @brief Ініціалізує I2C у режимі Slave та пін переривання INT.
   *
   * @param bus_num Номер шини I2C (0 або 1).
   * @param sda_pin Пін SDA.
   * @param scl_pin Пін SCL.
   * @param int_pin Вихідний пін INT для сповіщення основної плати.
   * @param slave_addr Адреса веденого пристрою.
   * @return true - Якщо ініціалізацію виконано успішно.
   * @return false - Інакше.
   */
  bool begin(uint8_t bus_num, int8_t sda_pin, int8_t scl_pin, int8_t int_pin, uint8_t slave_addr);

  /**
   * @brief Завершує роботу шини I2C Slave та скидає пін INT у LOW.
   */
  void end();

  /**
   * @brief Забирає найстарішу вхідну команду від основної плати.
   *
   * @param[out] out_cmd Структура для збереження команди.
   * @return true - Якщо команду отримано.
   * @return false - Якщо черга порожня.
   */
  bool popCommand(IncomingCommand& out_cmd);

  /**
   * @brief Додає фрейм у вихідну чергу до основної плати та піднімає пін INT.
   * Поле crc8 обчислюється автоматично.
   *
   * @param frame Фрейм для передачі.
   */
  void pushFrame(lora_wt::I2cSlaveFrame frame);

  /**
   * @brief Повертає стан ініціалізації каналу I2C Slave.
   *
   * @return true - Якщо канал активний.
   * @return false - Інакше.
   */
  bool isInited() const;

private:
  static constexpr uint8_t RX_QUEUE_CAP{4u};
  static constexpr uint8_t TX_QUEUE_CAP{8u};

  static void onReceiveThunk(int num_bytes);
  static void onRequestThunk();

  void handleReceive(int num_bytes);
  void handleRequest();
  void setIntLevel(bool high) const;

  static I2cSlaveLink* _active_instance;

  portMUX_TYPE _lock = portMUX_INITIALIZER_UNLOCKED;
  pixeler::I2C_Bus* _i2c{nullptr};
  IncomingCommand _rx_queue[RX_QUEUE_CAP]{};
  lora_wt::I2cSlaveFrame _tx_queue[TX_QUEUE_CAP]{};
  uint8_t _rx_head{0u};
  uint8_t _rx_tail{0u};
  uint8_t _rx_count{0u};
  uint8_t _tx_head{0u};
  uint8_t _tx_tail{0u};
  uint8_t _tx_count{0u};
  int8_t _int_pin{-1};
  bool _int_pin_valid{false};
  bool _is_inited{false};
};
