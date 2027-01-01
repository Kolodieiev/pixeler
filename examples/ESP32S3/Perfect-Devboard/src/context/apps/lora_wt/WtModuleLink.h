/**
 * @file WtModuleLink.h
 * @brief I2C Master клієнт для взаємодії з модулем рації ESP32 по шині I2C та піну INT.
 */
#pragma once

#include <Arduino.h>

#include <functional>

#include "LoraWtProtocol.h"
#include "WtProfile.h"
#include "bus/I2C_Bus.h"

struct WtI2cConfig
{
  uint8_t port{0u};
  uint8_t sda{PIN_I2C_SDA};
  uint8_t scl{PIN_I2C_SCL};
  uint8_t int_pin{PIN_I2C_INT};
};

struct WtModuleStatus
{
  uint32_t remote_config_hash{0u};
  int16_t last_rssi{0};
  int8_t last_snr{0};
  lora_wt::LoraHardwareType lora_type{lora_wt::LORA_HW_UNKNOWN};
  uint8_t max_channel{83u};
  uint8_t min_air_rate{0u};
  uint8_t max_air_rate{7u};
  lora_wt::ConfigResultCode last_cfg_result{lora_wt::CFG_OK};
  bool connected{false};
  bool lora_hw_ok{false};
  bool remote_configured{false};
  bool tx_active{false};
  bool rx_active{false};
  bool mic_ok{false};
};

class WtModuleLink
{
public:
  using AudioHandler = std::function<void(lora_wt::CodecMode mode, const uint8_t* data, uint8_t len)>;

  WtModuleLink() = default;
  ~WtModuleLink();

  WtModuleLink(const WtModuleLink&) = delete;
  WtModuleLink& operator=(const WtModuleLink&) = delete;
  WtModuleLink(WtModuleLink&&) = delete;
  WtModuleLink& operator=(WtModuleLink&&) = delete;

  /**
   * @brief Завантажує налаштування I2C та піна INT із SettingsManager.
   *
   * @param[out] out_cfg Зчитана конфігурація.
   */
  static void loadI2cConfig(WtI2cConfig& out_cfg);

  /**
   * @brief Зберігає налаштування I2C та піна INT у SettingsManager.
   *
   * @param cfg Конфігурація для збереження.
   * @return true - Якщо збереження виконано успішно.
   * @return false - Інакше.
   */
  static bool saveI2cConfig(const WtI2cConfig& cfg);

  /**
   * @brief Ініціалізує шину I2C Master та вхідний пін INT.
   *
   * @param cfg Конфігурація порту та пінів.
   * @return true - Якщо шину успішно ініціалізовано.
   * @return false - Інакше.
   */
  bool begin(const WtI2cConfig& cfg);

  /**
   * @brief Звільняє шину I2C Master.
   */
  void end();

  /**
   * @brief Задає обробник вхідних аудіопакетів Codec2 від модуля.
   *
   * @param handler Функція зворотного виклику.
   */
  void setAudioHandler(AudioHandler handler);

  /**
   * @brief Встановлює активний профіль для автоматичної синхронізації з модулем.
   *
   * @param profile Активний профіль зв'язку.
   */
  void setActiveProfile(const WtProfile& profile);

  /**
   * @brief Скидає активний профіль і переводить модуль у режим сну.
   */
  void clearActiveProfile();

  /**
   * @brief Виконує цикл опитування піна INT, читання фреймів, періодичний пінг та автосинхронізацію.
   *
   * @param[out] out_read_frame Необов'язковий прапор: true, якщо під час виклику успішно прочитано хоча б один фрейм.
   * @return true - Якщо стан модуля змінився і варто оновити UI.
   * @return false - Інакше.
   */
  bool poll(bool* out_read_frame = nullptr);

  /**
   * @brief Примусово надсилає запит PING та ініціює повторну перевірку синхронізації.
   */
  void forceSync();

  /**
   * @brief Повертає актуальний стан підключеного модуля.
   *
   * @return Константне посилання на структуру стану.
   */
  const WtModuleStatus& getStatus() const;

  /**
   * @brief Повертає стан ініціалізації шини I2C.
   *
   * @return true - Якщо шина активна.
   * @return false - Інакше.
   */
  bool isBusReady() const;

  /**
   * @brief Повертає текстову назву апаратного модуля LoRa.
   *
   * @param type Тип модуля.
   * @return Назва модуля.
   */
  static const char* loraTypeToStr(lora_wt::LoraHardwareType type);

private:
  bool sendSimpleCmd(lora_wt::MasterCmd cmd);
  bool sendConfigNow();
  bool readOneFrame();
  bool handleFrame(const lora_wt::I2cSlaveFrame& frame);

  AudioHandler _audio_handler;
  WtProfile _active_profile;
  WtModuleStatus _status;
  pixeler::I2C_Bus* _i2c{nullptr};

  uint32_t _active_profile_hash{0u};
  uint32_t _last_exchange_ms{0u};
  uint32_t _last_ping_ms{0u};
  uint32_t _last_cfg_attempt_ms{0u};
  uint32_t _last_audio_ms{0u};

  WtI2cConfig _cfg;
  uint8_t _i2c_err_streak{0u};
  bool _bus_ready{false};
  bool _has_active_profile{false};
  bool _cfg_sync_needed{false};
  bool _cfg_permanent_err{false};
};
