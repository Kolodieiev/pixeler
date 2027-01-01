/**
 * @file LoraWtProtocol.h
 * @brief Спільний бінарний протокол обміну I2C та формату радіопакетів цифрової рації LoRa.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace lora_wt
{
  static constexpr uint8_t WT_I2C_ADDR{0x37u};
  static constexpr uint32_t WT_I2C_FREQ_HZ{100000u};
  static constexpr size_t WT_I2C_BUFFER_SIZE{128u};

  static constexpr uint8_t WT_AES_KEY_SIZE{32u};
  static constexpr uint8_t WT_AES_OVERHEAD{28u};  // 12 байт IV + 16 байт TAG
  static constexpr uint8_t WT_MAX_AUDIO_BYTES{18u};
  static constexpr uint8_t WT_MAX_RADIO_PACKET{6u + WT_AES_OVERHEAD + WT_MAX_AUDIO_BYTES};  // 52 байти (<= 54 Б LRE32)
  static constexpr uint32_t WT_OPEN_KEY_ID{0x50585754u};                                    // "PXWT" для відкритої передачі

  static constexpr uint8_t WT_I2C_SLAVE_PAYLOAD_MAX{29u};
  static constexpr uint8_t WT_I2C_SLAVE_FRAME_SIZE{32u};

  enum LoraHardwareType : uint8_t
  {
    LORA_HW_UNKNOWN = 0,
    LORA_HW_E22M = 1,
    LORA_HW_E220T = 2,
    LORA_HW_E32 = 3
  };

  enum CodecMode : uint8_t
  {
    CODEC_1200 = 0,
    CODEC_1300 = 1,
    CODEC_1400 = 2,
    CODEC_1600 = 3,
    CODEC_2400 = 4,
    CODEC_3200 = 5,
    CODEC_700C = 6,
    CODEC_MODE_COUNT = 7
  };

  enum MasterCmd : uint8_t
  {
    CMD_PING = 0x01u,
    CMD_SET_CONFIG = 0x02u,
    CMD_CLEAR_CONFIG = 0x03u
  };

  enum SlaveMsgType : uint8_t
  {
    MSG_NONE = 0x00u,
    MSG_PONG = 0x10u,
    MSG_CONFIG_RESULT = 0x11u,
    MSG_RX_AUDIO = 0x20u,
    MSG_TX_STATE = 0x21u
  };

  enum ConfigResultCode : uint8_t
  {
    CFG_OK = 0u,
    CFG_ERR_LORA_HW = 1u,
    CFG_ERR_LORA_APPLY = 2u,
    CFG_ERR_CODEC = 3u,
    CFG_ERR_INVALID_PARAM = 4u
  };

  enum StatusFlags : uint8_t
  {
    STATUS_LORA_OK = 1u << 0,
    STATUS_CONFIGURED = 1u << 1,
    STATUS_TX_ACTIVE = 1u << 2,
    STATUS_MIC_OK = 1u << 3
  };

#pragma pack(push, 1)
  struct I2cSimpleCmd
  {
    uint8_t cmd;
    uint8_t crc8;
  };

  struct I2cConfigCmd
  {
    uint8_t cmd;
    uint8_t channel;
    uint8_t air_data_rate;
    uint8_t tx_power;
    uint8_t codec_mode;
    uint8_t encrypted;
    uint8_t key[WT_AES_KEY_SIZE];
    uint32_t config_hash;
    uint8_t crc8;
  };

  struct I2cSlaveFrame
  {
    uint8_t msg_type;
    uint8_t payload_len;
    uint8_t payload[WT_I2C_SLAVE_PAYLOAD_MAX];
    uint8_t crc8;
  };

  struct PongPayload
  {
    uint8_t lora_type;
    uint8_t max_channel;
    uint8_t min_air_rate;
    uint8_t max_air_rate;
    uint8_t status_flags;
    int16_t last_rssi;
    int8_t last_snr;
    uint32_t active_config_hash;
  };

  struct ConfigResultPayload
  {
    uint8_t result_code;
    uint8_t reserved;
    uint32_t applied_config_hash;
  };

  struct RxAudioPayload
  {
    uint8_t codec_mode;
    uint8_t seq;
    int16_t rssi;
    int8_t snr;
    uint8_t frames_data[WT_MAX_AUDIO_BYTES];
  };

  struct TxStatePayload
  {
    uint8_t is_tx_active;
  };

  struct RadioPacketHeader
  {
    uint32_t key_id;
    uint8_t flags;
    uint8_t seq;
  };
#pragma pack(pop)

  static_assert(sizeof(I2cSlaveFrame) == WT_I2C_SLAVE_FRAME_SIZE, "I2cSlaveFrame must be 32 bytes");
  static_assert(sizeof(PongPayload) <= WT_I2C_SLAVE_PAYLOAD_MAX, "PongPayload exceeds frame");
  static_assert(sizeof(ConfigResultPayload) <= WT_I2C_SLAVE_PAYLOAD_MAX, "ConfigResultPayload exceeds frame");
  static_assert(sizeof(RxAudioPayload) <= WT_I2C_SLAVE_PAYLOAD_MAX, "RxAudioPayload exceeds frame");
  static_assert(sizeof(I2cConfigCmd) <= WT_I2C_BUFFER_SIZE, "I2cConfigCmd exceeds I2C buffer");

  /**
   * @brief Обчислює CRC-8 (поліном 0x07) для буфера даних.
   *
   * @param data Вказівник на дані.
   * @param len Кількість байтів.
   * @return Контрольна сума CRC-8.
   */
  inline uint8_t calcCrc8(const uint8_t* data, size_t len)
  {
    uint8_t crc{0u};
    for (size_t i{0u}; i < len; ++i)
    {
      crc ^= data[i];
      for (uint8_t bit{0u}; bit < 8u; ++bit)
        crc = (crc & 0x80u) ? static_cast<uint8_t>((crc << 1) ^ 0x07u) : static_cast<uint8_t>(crc << 1);
    }

    return crc;
  }

  /**
   * @brief Обчислює 32-бітний хеш FNV-1a для довільного буфера.
   *
   * @param data Вказівник на дані.
   * @param len Кількість байтів.
   * @return 32-бітний хеш.
   */
  inline uint32_t calcFnv1a32(const uint8_t* data, size_t len)
  {
    uint32_t hash{2166136261u};
    for (size_t i{0u}; i < len; ++i)
    {
      hash ^= data[i];
      hash *= 16777619u;
    }

    return hash;
  }

  /**
   * @brief Обчислює відкритий 32-бітний ідентифікатор ключа AES-256.
   *
   * @param key 32-байтний ключ AES-256.
   * @return Відкритий ідентифікатор ключа, відмінний від WT_OPEN_KEY_ID.
   */
  inline uint32_t calcKeyId(const uint8_t* key)
  {
    uint32_t id = calcFnv1a32(key, WT_AES_KEY_SIZE);
    if (id == WT_OPEN_KEY_ID || id == 0u)
      id ^= 0xA5A5A5A5u;

    return id;
  }

  /**
   * @brief Повертає кількість байтів в одному кадрі Codec2 для заданого режиму.
   *
   * @param mode Режим кодека.
   * @return Розмір одного кадру в байтах.
   */
  inline uint8_t getCodecFrameBytes(CodecMode mode)
  {
    switch (mode)
    {
      case CODEC_1200:
      case CODEC_2400:
        return 6u;
      case CODEC_1300:
      case CODEC_1400:
        return 7u;
      case CODEC_1600:
      case CODEC_3200:
        return 8u;
      case CODEC_700C:
        return 4u;
      default:
        return 6u;
    }
  }

  /**
   * @brief Повертає оптимальну кількість кадрів Codec2 в одному радіопакеті.
   * Розраховано так, щоб пакет з AES-256-GCM (28 Б) і заголовком (6 Б) вміщувався в 54 байти LRE32.
   *
   * @param mode Режим кодека.
   * @return Кількість кадрів у пакеті.
   */
  inline uint8_t getFramesPerPacket(CodecMode mode)
  {
    switch (mode)
    {
      case CODEC_1200:
      case CODEC_2400:
        return 3u;  // 18 байт (52 Б з AES)
      case CODEC_1300:
      case CODEC_1400:
        return 2u;  // 14 байт (48 Б з AES)
      case CODEC_1600:
      case CODEC_3200:
        return 2u;  // 16 байт (50 Б з AES)
      case CODEC_700C:
        return 4u;  // 16 байт (160 мс, 50 Б з AES)
      default:
        return 3u;
    }
  }

  /**
   * @brief Перетворює перелік CodecMode у константу бібліотеки libcodec2.
   *
   * @param mode Режим кодека протоколу.
   * @return Ідентифікатор режиму CODEC2_MODE_*.
   */
  inline int toLibCodec2Mode(CodecMode mode)
  {
    switch (mode)
    {
      case CODEC_1200:
        return 5;  // CODEC2_MODE_1200
      case CODEC_1300:
        return 4;  // CODEC2_MODE_1300
      case CODEC_1400:
        return 3;  // CODEC2_MODE_1400
      case CODEC_1600:
        return 2;  // CODEC2_MODE_1600
      case CODEC_2400:
        return 1;  // CODEC2_MODE_2400
      case CODEC_3200:
        return 0;  // CODEC2_MODE_3200
      case CODEC_700C:
        return 8;  // CODEC2_MODE_700C
      default:
        return 5;
    }
  }

  /**
   * @brief Формує байт прапорів радіопакета.
   *
   * @param encrypted Чи зашифровано пакет.
   * @param mode Режим кодека.
   * @param frame_count Кількість кадрів у пакеті.
   * @return Упакований байт прапорів.
   */
  inline uint8_t packRadioFlags(bool encrypted, CodecMode mode, uint8_t frame_count)
  {
    return static_cast<uint8_t>((encrypted ? 1u : 0u) |
                                ((static_cast<uint8_t>(mode) & 0x07u) << 1) |
                                ((frame_count & 0x0Fu) << 4));
  }

  /**
   * @brief Обчислює частоту каналу в кГц для сімейства E22/E220/E32.
   *
   * @param channel Номер каналу.
   * @param lora_type Тип модуля LoRa.
   * @return Частота в кГц (напр. 433125 = 433.125 МГц).
   */
  inline uint32_t channelToFreqKhz(uint8_t channel, LoraHardwareType lora_type)
  {
    if (lora_type == LORA_HW_E32)
      return 410000u + static_cast<uint32_t>(channel) * 1000u;

    return 410125u + static_cast<uint32_t>(channel) * 1000u;
  }
}  // namespace lora_wt
