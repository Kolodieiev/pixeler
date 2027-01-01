/**
 * @file WtAudioPlayer.h
 * @brief Декодер Codec2 із персональними налаштуваннями та виводом звуку через I2S.
 */
#pragma once

#include <stdint.h>

#include "LoraWtProtocol.h"
#include "WtProfile.h"
#include "lib/audio/codec2/codec2.h"
#include "lib/audio/filter/filter.h"

class WtAudioPlayer
{
public:
  WtAudioPlayer() = default;
  ~WtAudioPlayer();

  WtAudioPlayer(const WtAudioPlayer&) = delete;
  WtAudioPlayer& operator=(const WtAudioPlayer&) = delete;
  WtAudioPlayer(WtAudioPlayer&&) = delete;
  WtAudioPlayer& operator=(WtAudioPlayer&&) = delete;

  /**
   * @brief Ініціалізує вихід I2S та фільтри відтворення.
   *
   * @param settings Персональні налаштування декодера.
   * @return true - Якщо аудіовихід успішно ініціалізовано.
   * @return false - Інакше.
   */
  bool begin(const WtDecoderSettings& settings);

  /**
   * @brief Зупиняє аудіовихід та звільняє ресурси декодера.
   */
  void end();

  /**
   * @brief Оновлює персональні параметри декодера та вихідного звуку.
   *
   * @param settings Нові налаштування декодера.
   */
  void applySettings(const WtDecoderSettings& settings);

  /**
   * @brief Декодує отриманий по I2C пакет кадрів Codec2 та відтворює його через I2S.
   *
   * @param mode Режим кодека в пакеті.
   * @param frames_data Сирі кадри Codec2.
   * @param data_len Довжина даних у байтах.
   */
  void decodeAndPlay(lora_wt::CodecMode mode, const uint8_t* frames_data, uint8_t data_len);

  /**
   * @brief Очищує DMA-буфер I2S після завершення прийому, щоб уникнути повторення останнього кадру.
   */
  void tick();

  /**
   * @brief Повертає стан ініціалізації аудіоплеєра.
   *
   * @return true - Якщо аудіовихід готовий до роботи.
   * @return false - Інакше.
   */
  bool isInited() const;

private:
  static constexpr size_t MAX_SAMPLES_8K{320u};
  static constexpr size_t MAX_SAMPLES_16K{MAX_SAMPLES_8K * 2u};

  bool ensureCodec(lora_wt::CodecMode mode);
  void applyCodecPostFilter();
  void destroyCodec();

  LowPassFilter _out_lpf;
  WtDecoderSettings _settings;
  CODEC2* _codec2{nullptr};
  uint32_t _last_play_ms{0u};
  int16_t _pcm_8k[MAX_SAMPLES_8K]{};
  int16_t _pcm_16k[MAX_SAMPLES_16K]{};
  int16_t _prev_sample{0};
  uint16_t _samples_per_frame{320u};
  lora_wt::CodecMode _codec_mode{lora_wt::CODEC_1200};
  bool _i2s_inited{false};
  bool _audio_active{false};
};
