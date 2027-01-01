#pragma once

#include "context/IContext.h"
#include "i2c/I2cSlaveLink.h"
#include "lib/audio/codec2/codec2.h"
#include "lib/audio/filter/filter.h"
#include "lora/ILoRaAdapter.h"
#include "protocol/LoraWtProtocol.h"

class MainContext final : public pixeler::IContext
{
public:
  MainContext();
  ~MainContext() override;

protected:
  bool loop() override;
  void update() override;

private:
  static constexpr size_t MAX_CODEC_SAMPLES_8K{320u};
  static constexpr size_t MAX_CODEC_SAMPLES_16K{MAX_CODEC_SAMPLES_8K * 2u};

  /**
   * @brief Обробляє накопичені команди від основної плати по I2C.
   */
  void processCommands();

  /**
   * @brief Формує та відправляє відповідь PONG зі статусом модуля.
   */
  void sendPong();

  /**
   * @brief Застосовує конфігурацію радіоканалу, кодека та шифрування.
   *
   * @param cmd Структура команди конфігурації.
   */
  void handleSetConfig(const lora_wt::I2cConfigCmd& cmd);

  /**
   * @brief Скидає активну конфігурацію та переводить радіомодуль у режим сну.
   */
  void handleClearConfig();

  /**
   * @brief Відправляє результат застосування конфігурації на основну плату.
   *
   * @param code Код результату.
   * @param applied_hash Хеш застосованої конфігурації (0 у разі помилки).
   */
  void sendConfigResult(lora_wt::ConfigResultCode code, uint32_t applied_hash);

  /**
   * @brief Повідомляє основну плату про зміну стану передачі PTT.
   *
   * @param tx_active true - передача активна, false - прийом/очікування.
   */
  void sendTxState(bool tx_active);

  /**
   * @brief Опитує кнопку PTT з антидребезгом та перемикає стан TX.
   */
  void updatePttState();

  /**
   * @brief Зчитує звук із мікрофона, фільтрує, кодує Codec2, шифрує та надсилає в ефір.
   */
  void processTxStep();

  /**
   * @brief Перевіряє вхідні радіопакети, фільтрує за key_id, дешифрує та передає по I2C.
   */
  void processRxStep();

  /**
   * @brief Відправляє сформований буфер кадрів Codec2 у ефір (з опційним AES-256-GCM).
   *
   * @param frame_count Кількість кадрів у буфері _tx_codec_buf.
   */
  void transmitAudioPacket(uint8_t frame_count);

  /**
   * @brief Звільняє ресурси поточного екземпляра Codec2.
   */
  void destroyCodec();

  I2cSlaveLink _i2c_link;
  HighPassFilter _hpf;
  LowPassFilter _lpf;
  SimpleAGC _agc;

  ILoRaAdapter* _lora{nullptr};
  CODEC2* _codec2{nullptr};

  uint32_t _active_config_hash{0u};
  uint32_t _key_id{lora_wt::WT_OPEN_KEY_ID};
  uint32_t _ptt_change_ms{0u};

  int16_t _pcm_16k_buf[MAX_CODEC_SAMPLES_16K]{};
  int16_t _pcm_8k_buf[MAX_CODEC_SAMPLES_8K]{};
  uint8_t _aes_key[lora_wt::WT_AES_KEY_SIZE]{};
  uint8_t _tx_codec_buf[lora_wt::WT_MAX_AUDIO_BYTES]{};

  uint16_t _codec_samples_8k{320u};
  lora_wt::CodecMode _codec_mode{lora_wt::CODEC_1200};
  uint8_t _codec_frame_bytes{6u};
  uint8_t _frames_per_packet{3u};
  uint8_t _tx_frames_collected{0u};
  uint8_t _tx_seq{0u};

  bool _lora_hw_ok{false};
  bool _mic_ok{false};
  bool _is_configured{false};
  bool _encrypted{false};
  bool _is_tx_active{false};
  bool _ptt_raw_prev{false};
};
