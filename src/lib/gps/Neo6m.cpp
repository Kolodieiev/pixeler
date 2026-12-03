#include "Neo6m.h"

#include <cstring>

static constexpr uint16_t MAX_BYTES_PER_POLL = 256;
static constexpr size_t UART_RX_BUFFER_SIZE = 1024;

namespace pixeler
{
  Neo6m::Neo6m(HardwareSerial& serial, int8_t pin_rx, int8_t pin_tx, uint32_t baud_rate)
      : _serial(&serial), _BAUD_RATE(baud_rate), _PIN_RX(pin_rx), _PIN_TX(pin_tx)
  {
  }

  Neo6m::~Neo6m()
  {
    end();
  }

  bool Neo6m::begin()
  {
    if (_started)
      return true;
    if (*_serial)
    {
      log_e("UART GPS вже використовується");
      return false;
    }
    if (_serial->setRxBufferSize(UART_RX_BUFFER_SIZE) < UART_RX_BUFFER_SIZE)
    {
      log_e("Не вдалося налаштувати RX-буфер GPS");
      return false;
    }
    _serial->begin(_BAUD_RATE, SERIAL_8N1, _PIN_RX, _PIN_TX);
    if (!*_serial)
      return false;
    _fix = {};
    _length = 0;
    _receiving = false;
    _started = true;
    return true;
  }

  void Neo6m::end()
  {
    if (!_started)
      return;
    _serial->end();
    _started = false;
    _fix.valid = false;
  }

  void Neo6m::poll()
  {
    if (!_started)
      return;
    for (uint16_t i = 0; i < MAX_BYTES_PER_POLL && _serial->available() > 0; ++i)
    {
      const int byte = _serial->read();
      if (byte < 0)
        break;
      const char c = static_cast<char>(byte);
      if (c == '$')
      {
        _length = 0;
        _receiving = true;
      }
      else if (_receiving && c == '\n')
      {
        if (_length && _sentence[_length - 1] == '\r')
          --_length;
        _sentence[_length] = '\0';
        parseSentence();
        _receiving = false;
      }
      else if (_receiving)
      {
        if (_length >= sizeof(_sentence) - 1)
          _receiving = false;
        else
          _sentence[_length++] = c;
      }
    }
  }

  GpsFix Neo6m::getFix() const
  {
    return _fix;
  }

  bool Neo6m::parseCoordinate(const char* text, const char* hemisphere, bool latitude, float& result) const
  {
    const uint8_t degree_digits = latitude ? 2 : 3;
    const size_t length = strlen(text);
    if (length < degree_digits + 2u || hemisphere[0] == '\0' || hemisphere[1] != '\0')
      return false;
    if (latitude ? hemisphere[0] != 'N' && hemisphere[0] != 'S' : hemisphere[0] != 'E' && hemisphere[0] != 'W')
      return false;
    uint32_t degrees = 0;
    for (uint8_t i = 0; i < degree_digits; ++i)
    {
      if (text[i] < '0' || text[i] > '9')
        return false;
      degrees = degrees * 10u + static_cast<uint32_t>(text[i] - '0');
    }
    const char* minutes_text = text + degree_digits;
    if (minutes_text[0] < '0' || minutes_text[0] > '9' || minutes_text[1] < '0' || minutes_text[1] > '9')
      return false;
    float minutes = static_cast<float>((minutes_text[0] - '0') * 10 + minutes_text[1] - '0');
    if (minutes_text[2])
    {
      if (minutes_text[2] != '.' || !minutes_text[3])
        return false;
      float factor = 0.1f;
      for (const char* digit = minutes_text + 3; *digit; ++digit)
      {
        if (*digit < '0' || *digit > '9')
          return false;
        minutes += static_cast<float>(*digit - '0') * factor;
        factor *= 0.1f;
      }
    }
    const uint32_t limit = latitude ? 90u : 180u;
    if (minutes >= 60.0f || degrees > limit || (degrees == limit && minutes > 0.0f))
      return false;
    result = static_cast<float>(degrees) + minutes / 60.0f;
    if (hemisphere[0] == 'S' || hemisphere[0] == 'W')
      result = -result;
    return true;
  }

  void Neo6m::parseSentence()
  {
    char* star = strchr(_sentence, '*');
    if (!star || star[1] == '\0' || star[2] == '\0' || star[3] != '\0')
      return;
    uint8_t checksum = 0;
    for (const char* p = _sentence; p < star; ++p)
      checksum ^= static_cast<uint8_t>(*p);
    uint8_t expected = 0;
    for (uint8_t i = 1; i <= 2; ++i)
    {
      const char digit = star[i];
      uint8_t value = 0;
      if (digit >= '0' && digit <= '9')
        value = static_cast<uint8_t>(digit - '0');
      else if (digit >= 'A' && digit <= 'F')
        value = static_cast<uint8_t>(digit - 'A' + 10);
      else if (digit >= 'a' && digit <= 'f')
        value = static_cast<uint8_t>(digit - 'a' + 10);
      else
        return;
      expected = static_cast<uint8_t>((expected << 4) | value);
    }
    if (checksum != expected)
      return;
    *star = '\0';
    char* fields[16];
    uint8_t field_count = 1;
    fields[0] = _sentence;
    for (char* p = _sentence; *p && field_count < 16; ++p)
    {
      if (*p == ',')
      {
        *p = '\0';
        fields[field_count++] = p + 1;
      }
    }
    if (strlen(fields[0]) != 5)
      return;
    const bool rmc = strcmp(fields[0] + 2, "RMC") == 0;
    const bool gga = strcmp(fields[0] + 2, "GGA") == 0;
    if ((!rmc && !gga) || field_count < 7)
      return;
    const bool valid = rmc ? strcmp(fields[2], "A") == 0 && (field_count <= 12 || strcmp(fields[12], "N") != 0) : fields[6][0] >= '1' && fields[6][0] <= '8' && fields[6][1] == '\0';
    if (!valid)
    {
      _fix.valid = false;
      _fix.updated_at = millis();
      return;
    }
    const uint8_t lat_index = rmc ? 3 : 2;
    const uint8_t lon_index = rmc ? 5 : 4;
    float latitude = 0.0f, longitude = 0.0f;
    if (!parseCoordinate(fields[lat_index], fields[lat_index + 1], true, latitude) ||
        !parseCoordinate(fields[lon_index], fields[lon_index + 1], false, longitude))
    {
      _fix.valid = false;
      _fix.updated_at = millis();
      return;
    }
    _fix.latitude = latitude;
    _fix.longitude = longitude;
    _fix.updated_at = millis();
    _fix.valid = true;
  }
}  // namespace pixeler
