#include "DS18B20.h"

static constexpr uint8_t SEARCH_ROM = 0xF0;
static constexpr uint8_t MATCH_ROM = 0x55;
static constexpr uint8_t CONVERT_T = 0x44;
static constexpr uint8_t READ_SCRATCHPAD = 0xBE;
static constexpr uint8_t FAMILY_DS18B20 = 0x28;
static constexpr uint32_t CONVERSION_TIME_MS = 750;
static constexpr uint8_t CONFIG_RESERVED_MASK = 0x9Fu;
static constexpr uint8_t CONFIG_RESERVED_VALUE = 0x1Fu;

namespace pixeler
{
  DS18B20::DS18B20(uint8_t pin) : _PIN(pin)
  {
  }

  bool DS18B20::begin()
  {
    _is_inited = false;
    pinMode(_PIN, OUTPUT_OPEN_DRAIN);
    digitalWrite(_PIN, HIGH);
    delay(1);

    _is_inited = reset();
    return _is_inited;
  }

  bool DS18B20::findSensors(Address* addresses, uint8_t capacity, uint8_t& count)
  {
    count = 0;
    if (!_is_inited || (capacity > 0 && addresses == nullptr))
      return false;

    Address address{};
    uint8_t last_discrepancy = 0;
    uint8_t found = 0;
    do
    {
      if (!reset())
        return false;

      writeByte(SEARCH_ROM);
      uint8_t next_discrepancy = 0;
      for (uint8_t bit_number = 1; bit_number <= 64; ++bit_number)
      {
        const bool bit = readBit();
        const bool complement = readBit();
        if (bit && complement)
          return false;

        const uint8_t index = (bit_number - 1u) / 8u;
        const uint8_t mask = 1u << ((bit_number - 1u) % 8u);
        bool direction = bit;
        if (!bit && !complement)
        {
          if (bit_number < last_discrepancy)
            direction = (address.bytes[index] & mask) != 0;
          else
            direction = bit_number == last_discrepancy;

          if (!direction)
            next_discrepancy = bit_number;
        }

        if (direction)
          address.bytes[index] |= mask;
        else
          address.bytes[index] &= static_cast<uint8_t>(~mask);

        writeBit(direction);
      }

      if (crc8(address.bytes, 7) != address.bytes[7])
        return false;

      if (address.bytes[0] == FAMILY_DS18B20)
      {
        if (found == capacity)
          return false;

        addresses[found++] = address;
      }

      last_discrepancy = next_discrepancy;
    } while (last_discrepancy != 0);

    count = found;
    return true;
  }

  bool DS18B20::read(const Address& address, float& temperature_c)
  {
    if (!_is_inited || address.bytes[0] != FAMILY_DS18B20 ||
        crc8(address.bytes, 7) != address.bytes[7] || !sendCommand(address, CONVERT_T))
      return false;

    delay(CONVERSION_TIME_MS);

    if (!sendCommand(address, READ_SCRATCHPAD))
      return false;

    uint8_t scratchpad[9];
    for (uint8_t& byte : scratchpad)
      byte = readByte();

    if (crc8(scratchpad, 8) != scratchpad[8] ||
        (scratchpad[4] & CONFIG_RESERVED_MASK) != CONFIG_RESERVED_VALUE)
      return false;

    uint16_t raw = static_cast<uint16_t>(scratchpad[0]) |
                   (static_cast<uint16_t>(scratchpad[1]) << 8);
    const uint8_t resolution = (scratchpad[4] >> 5) & 0x03;
    raw &= static_cast<uint16_t>(0xFFFFu << (3u - resolution));
    const int32_t signed_raw = raw & 0x8000u ? static_cast<int32_t>(raw) - 65536 : raw;
    if (signed_raw < -880 || signed_raw > 2000)
      return false;

    temperature_c = static_cast<float>(signed_raw) * 0.0625f;
    return true;
  }

  bool DS18B20::reset()
  {
    portENTER_CRITICAL(&_timing_lock);
    digitalWrite(_PIN, LOW);
    delayMicroseconds(480);
    digitalWrite(_PIN, HIGH);
    delayMicroseconds(70);
    const bool present = digitalRead(_PIN) == LOW;
    portEXIT_CRITICAL(&_timing_lock);
    delayMicroseconds(410);
    return present;
  }

  void DS18B20::writeByte(uint8_t value)
  {
    for (uint8_t i = 0; i < 8; ++i)
    {
      writeBit(value & 1u);
      value >>= 1;
    }
  }

  uint8_t DS18B20::readByte()
  {
    uint8_t value = 0;
    for (uint8_t i = 0; i < 8; ++i)
    {
      if (readBit())
        value |= 1u << i;
    }

    return value;
  }

  void DS18B20::writeBit(bool value)
  {
    portENTER_CRITICAL(&_timing_lock);
    digitalWrite(_PIN, LOW);
    if (value)
    {
      delayMicroseconds(6);
      digitalWrite(_PIN, HIGH);
      delayMicroseconds(64);
    }
    else
    {
      delayMicroseconds(60);
      digitalWrite(_PIN, HIGH);
      delayMicroseconds(10);
    }
    portEXIT_CRITICAL(&_timing_lock);
  }

  bool DS18B20::readBit()
  {
    portENTER_CRITICAL(&_timing_lock);
    digitalWrite(_PIN, LOW);
    delayMicroseconds(3);
    digitalWrite(_PIN, HIGH);
    delayMicroseconds(10);
    const bool value = digitalRead(_PIN) == HIGH;
    delayMicroseconds(53);
    portEXIT_CRITICAL(&_timing_lock);
    return value;
  }

  void DS18B20::select(const Address& address)
  {
    writeByte(MATCH_ROM);
    for (const uint8_t byte : address.bytes)
      writeByte(byte);
  }

  bool DS18B20::sendCommand(const Address& address, uint8_t command)
  {
    if (!reset())
      return false;

    select(address);
    writeByte(command);
    return true;
  }

  uint8_t DS18B20::crc8(const uint8_t* data, uint8_t length) const
  {
    uint8_t crc = 0;
    for (uint8_t i = 0; i < length; ++i)
    {
      uint8_t byte = data[i];
      for (uint8_t bit = 0; bit < 8; ++bit)
      {
        const bool mix = (crc ^ byte) & 1u;
        crc >>= 1;
        if (mix)
          crc ^= 0x8C;

        byte >>= 1;
      }
    }
    return crc;
  }
}  // namespace pixeler
