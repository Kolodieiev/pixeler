/**
 * @file WtProfile.h
 * @brief Модель профілю радіозв'язку, персональних налаштувань декодера та їх збереження на SD.
 */
#pragma once

#include <Arduino.h>

#include <vector>

#include "LoraWtProtocol.h"
#include "lib/lora/ILoRa.h"

struct WtProfile
{
  String name;
  uint8_t key[lora_wt::WT_AES_KEY_SIZE]{};
  uint8_t channel{23u};
  uint8_t air_data_rate{static_cast<uint8_t>(pixeler::ILoRa::AIR_DATA_RATE_9_6K)};
  uint8_t tx_power{static_cast<uint8_t>(pixeler::ILoRa::TR_POWER_MAX)};
  lora_wt::CodecMode codec_mode{lora_wt::CODEC_1200};
  bool encrypted{true};

  /**
   * @brief Обчислює 32-бітний хеш параметрів передачі та ключа для синхронізації з модулем.
   *
   * @return Ненульовий 32-бітний хеш конфігурації.
   */
  uint32_t calcConfigHash() const;
};

struct WtDecoderSettings
{
  float lpc_beta{0.2f};
  float lpc_gamma{0.5f};
  int16_t volume_db{0};
  bool lpc_post_filter{true};
  bool bass_boost{true};
  bool output_lpf{true};
};

class WtProfileStore
{
public:
  /**
   * @brief Перевіряє існування каталогу профілів та створює його за потреби.
   *
   * @return true - Якщо каталог доступний.
   * @return false - Інакше.
   */
  static bool ensureDir();

  /**
   * @brief Повертає відсортований список імен збережених профілів (без розширення).
   *
   * @return Вектор імен профілів.
   */
  static std::vector<String> listProfiles();

  /**
   * @brief Завантажує профіль із SD-карти за іменем.
   *
   * @param name Ім'я профілю без розширення.
   * @param[out] out_profile Завантажений профіль.
   * @return true - Якщо профіль успішно прочитано та перевірено.
   * @return false - Інакше.
   */
  static bool load(const String& name, WtProfile& out_profile);

  /**
   * @brief Зберігає профіль на SD-карту.
   *
   * @param profile Профіль для збереження.
   * @return true - Якщо файл успішно записано.
   * @return false - Інакше.
   */
  static bool save(const WtProfile& profile);

  /**
   * @brief Безпечно затирає та видаляє файл профілю з SD-карти.
   *
   * @param name Ім'я профілю без розширення.
   * @return true - Якщо файл успішно видалено.
   * @return false - Інакше.
   */
  static bool remove(const String& name);

  /**
   * @brief Формує шлях до файлу профілю без точки монтування.
   *
   * @param name Ім'я профілю без розширення.
   * @return Шлях вигляду "/lora_wt/profiles/<name>.wt".
   */
  static String buildPath(const String& name);

  /**
   * @brief Перевіряє коректність імені профілю для файлової системи.
   *
   * @param name Ім'я профілю.
   * @return true - Якщо ім'я допустиме.
   * @return false - Інакше.
   */
  static bool isValidName(const String& name);

  /**
   * @brief Серіалізує профіль у текстовий формат.
   *
   * @param profile Профіль для серіалізації.
   * @return Текстове представлення профілю.
   */
  static String serialize(const WtProfile& profile);

  /**
   * @brief Десеріалізує та валідує профіль із текстового формату.
   *
   * @param text Текстовий вміст файлу профілю.
   * @param[out] out_profile Розпізнаний профіль.
   * @return true - Якщо формат і всі поля коректні.
   * @return false - Інакше.
   */
  static bool deserialize(const String& text, WtProfile& out_profile);

  /**
   * @brief Завантажує персональні налаштування декодера із SettingsManager.
   *
   * @param[out] out_settings Налаштування декодера.
   */
  static void loadDecoderSettings(WtDecoderSettings& out_settings);

  /**
   * @brief Зберігає персональні налаштування декодера у SettingsManager.
   *
   * @param settings Налаштування декодера.
   * @return true - Якщо збережено успішно.
   * @return false - Інакше.
   */
  static bool saveDecoderSettings(const WtDecoderSettings& settings);

  /**
   * @brief Завантажує ім'я останнього активного профілю.
   *
   * @return Ім'я профілю або порожній рядок.
   */
  static String loadActiveProfileName();

  /**
   * @brief Зберігає ім'я активного профілю.
   *
   * @param name Ім'я профілю (або порожній рядок для скидання).
   */
  static void saveActiveProfileName(const String& name);

  /**
   * @brief Повертає текстову назву швидкості передачі в ефірі.
   *
   * @param air_rate Значення ILoRa::AirDataRate.
   * @return Рядок вигляду "9.6k".
   */
  static const char* airRateToStr(uint8_t air_rate);

  /**
   * @brief Повертає текстову назву рівня потужності передавача.
   *
   * @param tx_power Значення ILoRa::TransmitPower.
   * @return Рядок назви потужності.
   */
  static const char* txPowerToStr(uint8_t tx_power);

  /**
   * @brief Повертає текстову назву режиму Codec2.
   *
   * @param mode Режим кодека.
   * @return Рядок вигляду "1200".
   */
  static const char* codecModeToStr(lora_wt::CodecMode mode);

  /**
   * @brief Перевіряє, чи достатня швидкість у ефірі для обраного режиму Codec2.
   *
   * @param air_rate Значення ILoRa::AirDataRate.
   * @param mode Режим кодека.
   * @param encrypted Чи увімкнено AES-256.
   * @return true - Якщо пропускної здатності достатньо для мовлення в реальному часі.
   * @return false - Якщо можливі затримки або втрати пакетів.
   */
  static bool isAirRateSufficient(uint8_t air_rate, lora_wt::CodecMode mode, bool encrypted);
};
