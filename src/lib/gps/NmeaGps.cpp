#include "NmeaGps.h"

#include <cstring>

static constexpr uint16_t MAX_BYTES_PER_POLL = 256;
static constexpr size_t UART_RX_BUFFER_SIZE = 1024;
static constexpr uint8_t MAX_NMEA_FIELDS = 16;
static constexpr size_t NMEA_SENTENCE_ID_LENGTH = 5;
static constexpr uint8_t DAYS_IN_MONTH[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
static constexpr char SENTENCE_GSV[] = "GSV";
static constexpr char SENTENCE_RMC[] = "RMC";
static constexpr char SENTENCE_GGA[] = "GGA";
static constexpr char RMC_STATUS_ACTIVE[] = "A";
static constexpr char RMC_MODE_NO_FIX[] = "N";
static constexpr char UART_IN_USE_ERROR[] = "UART GPS вже використовується";
static constexpr char UART_BUFFER_ERROR[] = "Не вдалося налаштувати RX-буфер GPS";

/**
 * @brief Зчитує кількість супутників із поля NMEA.
 *
 * @param text Поле з десятковим числом.
 * @param[out] result Отримана кількість.
 * @return true Якщо поле містить допустиме число; false інакше.
 */
static bool parseSatelliteCount(const char* text, uint8_t& result)
{
  if (!*text)
    return false;

  uint32_t count = 0;
  for (const char* digit = text; *digit; ++digit)
  {
    if (*digit < '0' || *digit > '9' || count > 9)
      return false;

    count = count * 10u + static_cast<uint32_t>(*digit - '0');
  }

  result = static_cast<uint8_t>(count);
  return true;
}

namespace pixeler
{
  NmeaGps::NmeaGps(HardwareSerial& serial, int8_t pin_rx, int8_t pin_tx, uint32_t baud_rate)
      : _serial(&serial), _BAUD_RATE(baud_rate), _PIN_RX(pin_rx), _PIN_TX(pin_tx)
  {
  }

  NmeaGps::~NmeaGps()
  {
    end();
  }

  bool NmeaGps::begin()
  {
    if (_started)
      return true;

    if (*_serial)
    {
      log_e("%s", UART_IN_USE_ERROR);
      return false;
    }

    if (_serial->setRxBufferSize(UART_RX_BUFFER_SIZE) < UART_RX_BUFFER_SIZE)
    {
      log_e("%s", UART_BUFFER_ERROR);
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

  void NmeaGps::end()
  {
    if (!_started)
      return;

    _serial->end();
    _started = false;
    _fix.valid = false;
  }

  void NmeaGps::poll()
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

  GpsFix NmeaGps::getFix() const
  {
    return _fix;
  }

  void NmeaGps::invalidatePosition(bool invalidate_date)
  {
    _fix.valid = false;
    if (invalidate_date)
      _fix.date_time.valid = false;

    _fix.updated_at = millis();
  }

  bool NmeaGps::parseCoordinate(const char* text, const char* hemisphere, bool latitude, float& result) const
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

  bool NmeaGps::parseDateTime(const char* date, const char* time, GpsDateTime& result) const
  {
    if (strlen(date) != 6 || strlen(time) < 6)
      return false;

    for (uint8_t i = 0; i < 6; ++i)
      if (date[i] < '0' || date[i] > '9' || time[i] < '0' || time[i] > '9')
        return false;

    if (time[6])
    {
      if (time[6] != '.' || !time[7])
        return false;
      for (const char* digit = time + 7; *digit; ++digit)
        if (*digit < '0' || *digit > '9')
          return false;
    }

    const uint8_t day = (date[0] - '0') * 10 + date[1] - '0';
    const uint8_t month = (date[2] - '0') * 10 + date[3] - '0';
    const uint16_t year = 2000u + (date[4] - '0') * 10u + date[5] - '0';
    const uint8_t hour = (time[0] - '0') * 10 + time[1] - '0';
    const uint8_t minute = (time[2] - '0') * 10 + time[3] - '0';
    const uint8_t second = (time[4] - '0') * 10 + time[5] - '0';
    if (month < 1 || month > 12 || hour > 23 || minute > 59 || second > 59)
      return false;

    const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    const uint8_t max_day = DAYS_IN_MONTH[month - 1] + (month == 2 && leap ? 1 : 0);
    if (day < 1 || day > max_day)
      return false;

    result.year = year;
    result.month = month;
    result.day = day;
    result.hour = hour;
    result.minute = minute;
    result.second = second;
    result.updated_at = millis();
    result.valid = true;
    return true;
  }

  bool NmeaGps::validateChecksum()
  {
    char* star = strchr(_sentence, '*');
    if (!star || star[1] == '\0' || star[2] == '\0' || star[3] != '\0')
      return false;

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
        return false;

      expected = static_cast<uint8_t>((expected << 4) | value);
    }
    if (checksum != expected)
      return false;

    *star = '\0';
    return true;
  }

  void NmeaGps::parseSentence()
  {
    if (!validateChecksum())
      return;

    char* fields[MAX_NMEA_FIELDS];
    uint8_t field_count = 1;
    fields[0] = _sentence;
    for (char* p = _sentence; *p && field_count < MAX_NMEA_FIELDS; ++p)
    {
      if (*p == ',')
      {
        *p = '\0';
        fields[field_count++] = p + 1;
      }
    }
    parseFields(fields, field_count);
  }

  void NmeaGps::parseFields(const char* const* fields, uint8_t field_count)
  {
    if (strlen(fields[0]) != NMEA_SENTENCE_ID_LENGTH)
      return;

    _fix.activity_updated_at = millis();
    _fix.activity_valid = true;
    if (strcmp(fields[0] + 2, SENTENCE_GSV) == 0)
    {
      parseVisibleSatellites(fields, field_count);
      return;
    }

    const bool rmc = strcmp(fields[0] + 2, SENTENCE_RMC) == 0;
    const bool gga = strcmp(fields[0] + 2, SENTENCE_GGA) == 0;
    parsePosition(fields, field_count, rmc, gga);
  }

  void NmeaGps::parseVisibleSatellites(const char* const* fields, uint8_t field_count)
  {
    uint8_t count = 0;
    if (field_count < 4 || !parseSatelliteCount(fields[3], count))
      return;

    _fix.satellites_visible = count;
    _fix.satellites_updated_at = millis();
    _fix.satellites_valid = true;
  }

  void NmeaGps::parsePosition(const char* const* fields, uint8_t field_count, bool rmc, bool gga)
  {
    if (gga)
      _fix.satellites_used_valid = false;

    if ((!rmc && !gga) || field_count < 7)
      return;

    const bool valid = rmc
        ? strcmp(fields[2], RMC_STATUS_ACTIVE) == 0 &&
              (field_count <= 12 || strcmp(fields[12], RMC_MODE_NO_FIX) != 0)
        : fields[6][0] >= '1' && fields[6][0] <= '8' && fields[6][1] == '\0';
    if (!valid)
    {
      invalidatePosition(rmc);
      return;
    }

    const uint8_t lat_index = rmc ? 3 : 2;
    const uint8_t lon_index = rmc ? 5 : 4;
    float latitude = 0.0f, longitude = 0.0f;
    if (!parseCoordinate(fields[lat_index], fields[lat_index + 1], true, latitude) ||
        !parseCoordinate(fields[lon_index], fields[lon_index + 1], false, longitude))
    {
      invalidatePosition(rmc);
      return;
    }

    _fix.latitude = latitude;
    _fix.longitude = longitude;
    _fix.updated_at = millis();
    _fix.valid = true;
    if (gga && field_count > 7)
    {
      uint8_t count = 0;
      if (parseSatelliteCount(fields[7], count))
      {
        _fix.satellites_used = count;
        _fix.satellites_used_updated_at = _fix.updated_at;
        _fix.satellites_used_valid = true;
      }
    }
    if (rmc)
    {
      GpsDateTime date_time;
      if (field_count > 9 && parseDateTime(fields[9], fields[1], date_time))
        _fix.date_time = date_time;
      else
        _fix.date_time.valid = false;
    }
  }
}  // namespace pixeler
