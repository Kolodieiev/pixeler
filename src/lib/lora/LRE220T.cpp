#include "LRE220T.h"

#include <cstring>

static constexpr pixeler::ILoRa::AirDataRate LRE220_MIN_DATA_RATE{pixeler::ILoRa::AIR_DATA_RATE_2_4K};
static constexpr pixeler::ILoRa::AirDataRate LRE220_MAX_DATA_RATE{pixeler::ILoRa::AIR_DATA_RATE_62_5K};
static constexpr uint8_t LRE220_MAX_CHANNEL{83u};
static constexpr uint8_t LRE220_MAX_PACK_LEN{200u};

static constexpr uint8_t CMD_WRITE_PERM{0xC0u};
static constexpr uint8_t CMD_READ_REGS{0xC1u};
static constexpr uint8_t CMD_WRITE_TEMP{0xC2u};

static constexpr uint8_t UART_RATE_115200{7u};
static constexpr uint8_t UART_PARITY_8N1{0u};
static constexpr uint8_t WOR_CYCLE_DEFAULT{7u};

static constexpr uint8_t SUB_PACK_200B{0u};
static constexpr uint8_t SUB_PACK_128B{1u};
static constexpr uint8_t SUB_PACK_64B{2u};
static constexpr uint8_t SUB_PACK_32B{3u};
static constexpr size_t VERIFIABLE_REGS_COUNT{6u};

namespace pixeler
{
  LRE220T::LRE220T(const UartPinConfig& pins)
      : ILoRaUart{pins, LRE220_MIN_DATA_RATE, LRE220_MAX_DATA_RATE, LRE220_MAX_PACK_LEN, LRE220_MAX_CHANNEL}
  {
  }

  void LRE220T::setCryptKey(uint16_t key)
  {
    _crypt_key = key;
  }

  void LRE220T::setLbtEnabled(bool enabled)
  {
    _lbt_enabled = enabled;
  }

  uint8_t LRE220T::selectSubPacketCode() const
  {
    const uint8_t wire_len = calcWireLen(_packet_len);
    if (wire_len == 0 || wire_len > 128u)
      return SUB_PACK_200B;

    if (wire_len <= 32u)
      return SUB_PACK_32B;

    if (wire_len <= 64u)
      return SUB_PACK_64B;

    return SUB_PACK_128B;
  }

  void LRE220T::configShadowReg()
  {
    _shadow_regs[0] = 0u;
    _shadow_regs[1] = 0u;

    // REG0 (0x02): [7:5] UART baud, [4:3] parity, [2:0] air data rate
    _shadow_regs[2] = static_cast<uint8_t>((UART_RATE_115200 << 5) |
                                           (UART_PARITY_8N1 << 3) |
                                           (static_cast<uint8_t>(_air_data_rate) & 0x07u));

    // REG1 (0x03): [7:6] sub-packet, [5] RSSI ambient (0), [4:2] reserved (0), [1:0] power
    _shadow_regs[3] = static_cast<uint8_t>((selectSubPacketCode() << 6) |
                                           (static_cast<uint8_t>(_transmit_power) & 0x03u));

    // REG2 (0x04): channel (0..83 -> 410.125..493.125 МГц)
    _shadow_regs[4] = _channel;

    // REG3 (0x05): [7] RSSI byte (0), [6] fixed tx (0), [4] LBT, [2:0] WOR cycle
    const uint8_t lbt_bit = _lbt_enabled ? 1u : 0u;
    _shadow_regs[5] = static_cast<uint8_t>((lbt_bit << 4) | (WOR_CYCLE_DEFAULT & 0x07u));

    // CRYPT_H (0x06), CRYPT_L (0x07) — регістри лише для запису
    _shadow_regs[6] = static_cast<uint8_t>((_crypt_key >> 8) & 0xFFu);
    _shadow_regs[7] = static_cast<uint8_t>(_crypt_key & 0xFFu);
  }

  bool LRE220T::writeRegisters(bool save_to_flash)
  {
    if (!waitWhileBusy())
      return false;

    const uint8_t cmd[3]{save_to_flash ? CMD_WRITE_PERM : CMD_WRITE_TEMP, 0u, sizeof(_shadow_regs)};
    _serial->write(cmd, sizeof(cmd));
    _serial->write(_shadow_regs, sizeof(_shadow_regs));

    const size_t resp_len = sizeof(cmd) + sizeof(_shadow_regs);
    if (!waitResponse(resp_len))
    {
      log_e("Помилка запису регістрів E220T");
      return false;
    }

    uint8_t header[3]{};
    uint8_t echo[sizeof(_shadow_regs)]{};
    _serial->readBytes(header, sizeof(header));
    _serial->readBytes(echo, sizeof(echo));
    flushRx();

    // Регістри 0x06-0x07 (CRYPT) не читаються назад (завжди 0x00), тому звіряємо 0x00..0x05
    return header[0] == CMD_READ_REGS &&
        header[1] == 0u &&
        header[2] == sizeof(_shadow_regs) &&
        std::memcmp(echo, _shadow_regs, VERIFIABLE_REGS_COUNT) == 0;
  }

  bool LRE220T::readRegisters()
  {
    if (!waitWhileBusy())
      return false;

    const uint8_t cmd[3]{CMD_READ_REGS, 0u, sizeof(_shadow_regs)};
    _serial->write(cmd, sizeof(cmd));

    const size_t resp_len = sizeof(cmd) + sizeof(_shadow_regs);
    if (!waitResponse(resp_len))
    {
      log_e("Помилка читання регістрів E220T");
      return false;
    }

    uint8_t header[3]{};
    _serial->readBytes(header, sizeof(header));
    _serial->readBytes(_shadow_regs, sizeof(_shadow_regs));

    return header[0] == CMD_READ_REGS && header[1] == 0u && header[2] == sizeof(_shadow_regs);
  }
}  // namespace pixeler
