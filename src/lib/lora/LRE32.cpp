#include "LRE32.h"

#include <cstring>

static constexpr pixeler::ILoRa::AirDataRate LRE32_MIN_DATA_RATE{pixeler::ILoRa::AIR_DATA_RATE_0_3K};
static constexpr pixeler::ILoRa::AirDataRate LRE32_MAX_DATA_RATE{pixeler::ILoRa::AIR_DATA_RATE_19_2K};
static constexpr uint8_t LRE32_MAX_CHANNEL{31u};
static constexpr uint8_t LRE32_MAX_PACK_LEN{58u};

static constexpr uint8_t CMD_WRITE_PERM{0xC0u};
static constexpr uint8_t CMD_READ_REGS{0xC1u};
static constexpr uint8_t CMD_WRITE_TEMP{0xC2u};

static constexpr uint8_t UART_RATE_115200{7u};
static constexpr uint8_t UART_PARITY_8N1{0u};
static constexpr uint8_t IO_DRIVE_PUSH_PULL{1u};

namespace pixeler
{
  LRE32::LRE32(const UartPinConfig& pins)
      : ILoRaUart{pins, LRE32_MIN_DATA_RATE, LRE32_MAX_DATA_RATE, LRE32_MAX_PACK_LEN, LRE32_MAX_CHANNEL}
  {
  }

  void LRE32::setFecEnabled(bool enabled)
  {
    _fec_enabled = enabled;
  }

  bool LRE32::isFecEnabled() const
  {
    return _fec_enabled;
  }

  void LRE32::configShadowReg()
  {
    _shadow_regs[0] = CMD_WRITE_TEMP;
    _shadow_regs[1] = 0u;
    _shadow_regs[2] = 0u;

    // SPED: [7:6] parity, [5:3] UART baud, [2:0] air data rate
    _shadow_regs[3] = static_cast<uint8_t>((UART_PARITY_8N1 << 6) |
                                           (UART_RATE_115200 << 3) |
                                           (static_cast<uint8_t>(_air_data_rate) & 0x07u));

    // CHAN: [7:5] reserved (0), [4:0] channel (0..31 -> 410..441 МГц)
    _shadow_regs[4] = static_cast<uint8_t>(_channel & 0x1Fu);

    // OPTION: [7] fixed tx (0), [6] IO drive (1), [5:3] WOR (0), [2] FEC, [1:0] power
    const uint8_t fec_bit = _fec_enabled ? 1u : 0u;
    _shadow_regs[5] = static_cast<uint8_t>((IO_DRIVE_PUSH_PULL << 6) |
                                           (fec_bit << 2) |
                                           (static_cast<uint8_t>(_transmit_power) & 0x03u));
  }

  bool LRE32::writeRegisters(bool save_to_flash)
  {
    _shadow_regs[0] = save_to_flash ? CMD_WRITE_PERM : CMD_WRITE_TEMP;

    if (!waitWhileBusy())
      return false;

    if (_serial->write(_shadow_regs, sizeof(_shadow_regs)) != sizeof(_shadow_regs))
      return false;

    if (!waitResponse(sizeof(_shadow_regs)))
    {
      log_e("Помилка запису регістрів E32");
      return false;
    }

    uint8_t echo[sizeof(_shadow_regs)]{};
    if (_serial->readBytes(echo, sizeof(echo)) != sizeof(echo))
      return false;
    flushRx();

    const bool head_ok = (echo[0] == CMD_WRITE_PERM || echo[0] == CMD_WRITE_TEMP);
    return head_ok && std::memcmp(&echo[1], &_shadow_regs[1], sizeof(_shadow_regs) - 1u) == 0;
  }

  bool LRE32::readRegisters()
  {
    if (!waitWhileBusy())
      return false;

    const uint8_t cmd[3]{CMD_READ_REGS, CMD_READ_REGS, CMD_READ_REGS};
    if (_serial->write(cmd, sizeof(cmd)) != sizeof(cmd))
      return false;

    if (!waitResponse(sizeof(_shadow_regs)))
    {
      log_e("Помилка читання регістрів E32");
      return false;
    }

    if (_serial->readBytes(_shadow_regs, sizeof(_shadow_regs)) != sizeof(_shadow_regs))
      return false;
    return _shadow_regs[0] == CMD_WRITE_PERM || _shadow_regs[0] == CMD_WRITE_TEMP;
  }
}  // namespace pixeler
