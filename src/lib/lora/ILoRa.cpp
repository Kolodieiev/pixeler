#include "ILoRa.h"

namespace pixeler
{
  ILoRa::ILoRa(AirDataRate min_data_rate,
               AirDataRate max_data_rate,
               uint8_t max_pack_len,
               uint8_t max_channel)
      : _MIN_AIR_DATA_RATE{min_data_rate},
        _MAX_AIR_DATA_RATE{max_data_rate},
        _MAX_PACK_LEN{max_pack_len},
        _MAX_CHANNEL{max_channel}
  {
    if (_air_data_rate < _MIN_AIR_DATA_RATE)
      _air_data_rate = _MIN_AIR_DATA_RATE;
    else if (_air_data_rate > _MAX_AIR_DATA_RATE)
      _air_data_rate = _MAX_AIR_DATA_RATE;

    if (_channel > _MAX_CHANNEL)
      _channel = _MAX_CHANNEL;
  }

  bool ILoRa::sendPacket(const uint8_t* data)
  {
    if (_packet_len == 0)
    {
      log_e("Не задано фіксовану довжину пакета");
      return false;
    }

    return sendPacket(data, _packet_len);
  }

  bool ILoRa::readPacket(uint8_t* out_buff)
  {
    if (_packet_len == 0)
    {
      log_e("Не задано фіксовану довжину пакета");
      return false;
    }

    return readPacket(out_buff, _packet_len) == _packet_len;
  }

  uint8_t ILoRa::getMaxPacketLen() const
  {
    return _MAX_PACK_LEN;
  }

  int16_t ILoRa::getLastRssi() const
  {
    return 0;
  }

  int8_t ILoRa::getLastSnr() const
  {
    return 0;
  }

  bool ILoRa::setPacketLen(uint8_t len)
  {
    const uint8_t max_len = getMaxPacketLen();
    if (len > max_len)
    {
      log_e("Некоректний розмір пакета: %u (макс. %u)", len, max_len);
      return false;
    }

    _packet_len = len;
    return true;
  }

  uint8_t ILoRa::getPacketLen() const
  {
    return _packet_len;
  }

  void ILoRa::setChannel(uint8_t channel)
  {
    _channel = (channel > _MAX_CHANNEL) ? _MAX_CHANNEL : channel;
  }

  uint8_t ILoRa::getChannel() const
  {
    return _channel;
  }

  void ILoRa::setAirDataRate(AirDataRate rate)
  {
    if (rate < _MIN_AIR_DATA_RATE)
      _air_data_rate = _MIN_AIR_DATA_RATE;
    else if (rate > _MAX_AIR_DATA_RATE)
      _air_data_rate = _MAX_AIR_DATA_RATE;
    else
      _air_data_rate = rate;
  }

  ILoRa::AirDataRate ILoRa::getAirDataRate() const
  {
    return _air_data_rate;
  }

  void ILoRa::setTransmitPower(TransmitPower power)
  {
    _transmit_power = (power > TR_POWER_LOW) ? TR_POWER_LOW : power;
  }

  ILoRa::TransmitPower ILoRa::getTransmitPower() const
  {
    return _transmit_power;
  }

  ILoRa::Mode ILoRa::getMode() const
  {
    return _mode;
  }

  uint8_t ILoRa::getMaxChannel() const
  {
    return _MAX_CHANNEL;
  }

  ILoRa::AirDataRate ILoRa::getMinAirDataRate() const
  {
    return _MIN_AIR_DATA_RATE;
  }

  ILoRa::AirDataRate ILoRa::getMaxAirDataRate() const
  {
    return _MAX_AIR_DATA_RATE;
  }

  bool ILoRa::isInited() const
  {
    return _is_inited;
  }
}  // namespace pixeler
