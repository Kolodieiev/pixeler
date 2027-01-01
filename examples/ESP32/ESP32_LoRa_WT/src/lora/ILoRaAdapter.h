/**
 * @file ILoRaAdapter.h
 * @brief Єдиний інтерфейс адаптера LoRa для прошивки плати-модуля.
 */
#pragma once

#include <stdint.h>

#include "lib/lora/ILoRa.h"
#include "protocol/LoraWtProtocol.h"

class ILoRaAdapter
{
public:
  virtual ~ILoRaAdapter() = default;

  ILoRaAdapter(const ILoRaAdapter&) = delete;
  ILoRaAdapter& operator=(const ILoRaAdapter&) = delete;
  ILoRaAdapter(ILoRaAdapter&&) = delete;
  ILoRaAdapter& operator=(ILoRaAdapter&&) = delete;

  /**
   * @brief Ініціалізує апаратний модуль LoRa та перевіряє зв'язок із ним.
   *
   * @return true - Якщо модуль ініціалізовано успішно.
   * @return false - Інакше.
   */
  virtual bool init() = 0;

  /**
   * @brief Завершує роботу модуля та переводить його в режим сну.
   */
  virtual void end() = 0;

  /**
   * @brief Застосовує параметри радіоканалу та переводить модуль у режим прийому/передачі.
   *
   * @param channel Номер радіоканалу.
   * @param air_rate Швидкість передачі в ефірі.
   * @param tx_power Рівень потужності передавача.
   * @return true - Якщо параметри успішно застосовано.
   * @return false - Інакше.
   */
  virtual bool applyRadioConfig(uint8_t channel,
                                pixeler::ILoRa::AirDataRate air_rate,
                                pixeler::ILoRa::TransmitPower tx_power) = 0;

  /**
   * @brief Переводить модуль у робочий режим або в режим сну.
   *
   * @param active true - MODE_NORMAL, false - MODE_SLEEP.
   */
  virtual void setActive(bool active) = 0;

  /**
   * @brief Надсилає радіопакет.
   *
   * @param data Буфер із даними.
   * @param len Кількість байтів.
   * @return true - Якщо пакет передано успішно.
   * @return false - Інакше.
   */
  virtual bool sendPacket(const uint8_t* data, uint8_t len) = 0;

  /**
   * @brief Перевіряє наявність прийнятого пакета.
   *
   * @return true - Якщо пакет готовий до зчитування.
   * @return false - Інакше.
   */
  virtual bool packetAvailable() = 0;

  /**
   * @brief Зчитує прийнятий пакет у буфер.
   *
   * @param[out] out_buff Вихідний буфер.
   * @param max_len Розмір буфера в байтах.
   * @return Кількість зчитаних байтів або 0.
   */
  virtual uint8_t readPacket(uint8_t* out_buff, uint8_t max_len) = 0;

  /**
   * @brief Очищує буфер приймача.
   */
  virtual void flushRx() = 0;

  /**
   * @brief Повертає тип апаратного модуля LoRa.
   *
   * @return Ідентифікатор типу модуля.
   */
  virtual lora_wt::LoraHardwareType getHardwareType() const = 0;

  /**
   * @brief Повертає максимально підтримуваний номер каналу.
   *
   * @return Номер максимального каналу.
   */
  virtual uint8_t getMaxChannel() const = 0;

  /**
   * @brief Повертає мінімальну підтримувану швидкість у ефірі.
   *
   * @return Мінімальне значення AirDataRate.
   */
  virtual uint8_t getMinAirRate() const = 0;

  /**
   * @brief Повертає максимальну підтримувану швидкість у ефірі.
   *
   * @return Максимальне значення AirDataRate.
   */
  virtual uint8_t getMaxAirRate() const = 0;

  /**
   * @brief Повертає RSSI останнього прийнятого пакета (дБм).
   *
   * @return Значення RSSI.
   */
  virtual int16_t getLastRssi() const = 0;

  /**
   * @brief Повертає SNR останнього прийнятого пакета (дБ).
   *
   * @return Значення SNR.
   */
  virtual int8_t getLastSnr() const = 0;

  /**
   * @brief Повертає стан готовності апаратного модуля.
   *
   * @return true - Якщо модуль ініціалізовано.
   * @return false - Інакше.
   */
  virtual bool isHardwareOk() const = 0;

protected:
  ILoRaAdapter() = default;
};
