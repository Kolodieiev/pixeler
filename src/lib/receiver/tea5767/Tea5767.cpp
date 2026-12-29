#include "Tea5767.h"

#include "bus/I2C_Bus.h"
#include <string.h>

static constexpr uint8_t TEA5767_ADDR = 0x60;
static constexpr uint32_t TEA5767_IF_KHZ = 225u;
static constexpr uint32_t TEA5767_MIN_KHZ = 76000u;
static constexpr uint32_t TEA5767_MAX_KHZ = 108000u;

namespace pixeler
{
  bool Tea5767::begin(Clock clock, uint32_t frequency_khz, I2C_Bus* bus)
  {
    if (clock != CLOCK_32768_HZ && clock != CLOCK_13_MHZ && clock != CLOCK_6_5_MHZ)
      return false;
    if (frequency_khz < TEA5767_MIN_KHZ || frequency_khz > TEA5767_MAX_KHZ)
      return false;
    _i2c = bus ? bus : I2C_Bus::getBus(0);
    if (!_i2c || (!_i2c->isInited() && !_i2c->begin(PIN_I2C_SDA, PIN_I2C_SCL)))
      return false;

    const uint32_t reference_hz = clock == CLOCK_32768_HZ ? 32768u : 50000u;
    const uint32_t pll = ((frequency_khz + TEA5767_IF_KHZ) * 4000u + reference_hz / 2u) / reference_hz;
    const uint8_t control[5] = {
        static_cast<uint8_t>(pll >> 8),
        static_cast<uint8_t>(pll),
        0x10u,
        static_cast<uint8_t>(0x0Eu | (clock == CLOCK_32768_HZ ? 0x10u : 0u)),
        static_cast<uint8_t>(clock == CLOCK_6_5_MHZ ? 0x80u : 0u)};

    _is_inited = false;
    if (!writeControl(control))
      return false;

    _reference_hz = reference_hz;
    _is_inited = true;
    return true;
  }

  bool Tea5767::writeControl(const uint8_t* control)
  {
    if (!_i2c || !_i2c->write(TEA5767_ADDR, control, sizeof(_control)))
    {
      _is_inited = false;
      return false;
    }

    memcpy(_control, control, sizeof(_control));
    return true;
  }

  bool Tea5767::configure(const Settings& settings)
  {
    if (!_is_inited)
      return false;

    uint8_t data[5];
    if (!_i2c || !_i2c->read(TEA5767_ADDR, data, sizeof(data)))
      return false;

    uint8_t control[5];
    memcpy(control, _control, sizeof(control));

    uint32_t pll = (static_cast<uint32_t>(data[0] & 0x3Fu) << 8) | data[1];
    if (settings.high_side_injection != ((_control[2] & 0x10u) != 0))
    {
      const uint32_t offset = (TEA5767_IF_KHZ * 8000u + _reference_hz / 2u) / _reference_hz;
      if (settings.high_side_injection)
        pll += offset;
      else if (pll >= offset)
        pll -= offset;
      else
        return false;
      if (pll > 0x3FFFu)
        return false;
    }
    control[0] = static_cast<uint8_t>((pll >> 8) | (settings.mute ? 0x80u : 0u));
    control[1] = static_cast<uint8_t>(pll);
    control[2] = static_cast<uint8_t>((control[2] & 0xE0u) |
                                      (settings.high_side_injection ? 0x10u : 0u) |
                                      (settings.mono ? 0x08u : 0u) |
                                      (settings.mute_right ? 0x04u : 0u) |
                                      (settings.mute_left ? 0x02u : 0u) |
                                      (settings.port1 ? 0x01u : 0u));
    control[3] = static_cast<uint8_t>((control[3] & 0x10u) |
                                      (settings.port2 ? 0x80u : 0u) |
                                      (settings.standby ? 0x40u : 0u) |
                                      (settings.japan_band ? 0x20u : 0u) |
                                      (settings.soft_mute ? 0x08u : 0u) |
                                      (settings.high_cut ? 0x04u : 0u) |
                                      (settings.stereo_noise_cancelling ? 0x02u : 0u) |
                                      (settings.search_indicator ? 0x01u : 0u));
    control[4] = static_cast<uint8_t>((control[4] & 0x80u) | (settings.de_emphasis_75us ? 0x40u : 0u));
    return writeControl(control);
  }

  bool Tea5767::tune(uint32_t frequency_khz)
  {
    if (!_is_inited || frequency_khz < TEA5767_MIN_KHZ || frequency_khz > TEA5767_MAX_KHZ)
      return false;

    const uint32_t oscillator_khz = (_control[2] & 0x10u) ? frequency_khz + TEA5767_IF_KHZ : frequency_khz - TEA5767_IF_KHZ;
    const uint32_t pll = (oscillator_khz * 4000u + _reference_hz / 2u) / _reference_hz;
    uint8_t control[5];
    memcpy(control, _control, sizeof(control));
    control[0] = static_cast<uint8_t>((control[0] & 0x80u) | (pll >> 8));
    control[1] = static_cast<uint8_t>(pll);
    return writeControl(control);
  }

  bool Tea5767::search(bool upwards, SearchLevel level)
  {
    if (!_is_inited || level < SEARCH_LOW || level > SEARCH_HIGH)
      return false;

    uint8_t data[5];
    if (!_i2c || !_i2c->read(TEA5767_ADDR, data, sizeof(data)))
      return false;

    uint8_t control[5];
    memcpy(control, _control, sizeof(control));
    control[0] = static_cast<uint8_t>((control[0] & 0x80u) | 0x40u | (data[0] & 0x3Fu));
    control[1] = data[1];
    control[2] = static_cast<uint8_t>((control[2] & 0x1Fu) | (upwards ? 0x80u : 0u) | (static_cast<uint8_t>(level) << 5));
    return writeControl(control);
  }

  bool Tea5767::stopSearch()
  {
    if (!_is_inited)
      return false;

    uint8_t data[5];
    if (!_i2c || !_i2c->read(TEA5767_ADDR, data, sizeof(data)))
      return false;

    uint8_t control[5];
    memcpy(control, _control, sizeof(control));
    control[0] = static_cast<uint8_t>((control[0] & 0x80u) | (data[0] & 0x3Fu));
    control[1] = data[1];
    return writeControl(control);
  }

  bool Tea5767::readStatus(Status& out_status) const
  {
    if (!_is_inited)
      return false;

    uint8_t data[5];
    if (!_i2c || !_i2c->read(TEA5767_ADDR, data, sizeof(data)))
      return false;

    const uint32_t pll = (static_cast<uint32_t>(data[0] & 0x3Fu) << 8) | data[1];
    const uint32_t oscillator_khz = (pll * (_reference_hz / 8u) + 250u) / 500u;
    if ((_control[2] & 0x10u) && oscillator_khz < TEA5767_IF_KHZ)
      return false;

    out_status.frequency_khz = (_control[2] & 0x10u) ? oscillator_khz - TEA5767_IF_KHZ : oscillator_khz + TEA5767_IF_KHZ;
    out_status.signal_level = data[3] >> 4;
    out_status.if_counter = data[2] & 0x7Fu;
    out_status.ready = (data[0] & 0x80u) != 0;
    out_status.band_limit = (data[0] & 0x40u) != 0;
    out_status.stereo = (data[2] & 0x80u) != 0;
    return true;
  }
}  // namespace pixeler
