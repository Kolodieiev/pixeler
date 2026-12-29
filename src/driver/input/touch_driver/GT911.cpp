#include "GT911.h"

#ifdef GT911_DRIVER

static constexpr uint8_t GT911_ADDR1 = 0x5D;
static constexpr uint8_t GT911_ADDR2 = 0x14;
static constexpr uint16_t GT911_CONFIG_SIZE = 0xB9;

// Основні регістри GT911
static constexpr uint16_t GT911_CONFIG_START = 0x8047;
static constexpr uint16_t GT911_X_MAX_L = 0x8048;
static constexpr uint16_t GT911_Y_MAX_L = 0x804A;
static constexpr uint16_t GT911_CONFIG_CHKSUM = 0x80FF;
static constexpr uint16_t GT911_CONFIG_FRESH = 0x8100;
static constexpr uint16_t GT911_POINT_INFO = 0x814E;
static constexpr uint16_t GT911_POINT_1 = 0x814F;

namespace pixeler
{
  GT911::GT911()
  {
    _chip_addr = GT911_ADDR1;
  }

  void GT911::resetChip()
  {
    if (PIN_TOUCH_INT < 0 || PIN_TOUCH_RST < 0)
    {
      log_e("GT911 reset skipped: invalid INT or RST pin");
      return;
    }

    pinMode(PIN_TOUCH_INT, OUTPUT);
    pinMode(PIN_TOUCH_RST, OUTPUT);

    // Послідовність вибору I2C адреси
    digitalWrite(PIN_TOUCH_INT, 0);
    digitalWrite(PIN_TOUCH_RST, 0);
    delay(10);
    digitalWrite(PIN_TOUCH_INT, 0);
    delay(1);
    digitalWrite(PIN_TOUCH_RST, 1);
    delay(5);
    digitalWrite(PIN_TOUCH_INT, 0);
    delay(50);
    pinMode(PIN_TOUCH_INT, INPUT);
    delay(50);
  }

  bool GT911::__begin()
  {
    log_i("GT911 Init:");

    _i2c = I2C_Bus::getBus(0);
    if (!_i2c || !_i2c->ensureBufferSize(GT911_CONFIG_SIZE + 2) || !_i2c->begin(PIN_I2C_SDA, PIN_I2C_SCL))
    {
      log_e("Fail");
      return false;
    }

    resetChip();

    const bool primary_responds = _i2c->hasConnect(_chip_addr);
    log_i("GT911 startup: I2C 0x%02X %s", static_cast<unsigned>(_chip_addr), primary_responds ? "ACK" : "NACK");
    if (primary_responds)
    {
      uint8_t conf_buf[GT911_CONFIG_SIZE]{0};
      if (_i2c->readRegister16(_chip_addr, GT911_CONFIG_START, conf_buf, GT911_CONFIG_SIZE))
      {
        setResolution(conf_buf, _WIDTH, _HEIGHT);
        log_i("Successful");
        return true;
      }

      log_e("GT911: не вдалося прочитати конфігурацію за адресою 0x%02X", static_cast<unsigned>(_chip_addr));
    }
    else
    {
      const bool alternate_responds = _i2c->hasConnect(GT911_ADDR2);
      log_i("GT911 startup: I2C 0x%02X %s; адресу пристрою не перевірено", static_cast<unsigned>(GT911_ADDR2), alternate_responds ? "ACK" : "NACK");
    }

    log_e("Fail");
    return false;
  }

  void GT911::__update()
  {
    if (_is_locked)
    {
      if (millis() - _lock_time < _lock_duration)
        return;

      _is_locked = false;
    }

    // bool int_active = (digitalRead(PIN_TOUCH_INT) == HIGH);
    // if (!int_active && !_is_holded)
    //   return;

    uint8_t point_info = 0;
    if (!_i2c || !_i2c->readRegister16(_chip_addr, GT911_POINT_INFO, &point_info, 1))
      return;

    const bool buffer_status = (point_info >> 7) & 1;
    if (!buffer_status)
    {
      processTouch();
      return;
    }

    const uint8_t points = point_info & 0x0F;

    if (points > 0)
    {
      uint8_t data[7];
      if (!_i2c->readRegister16(_chip_addr, GT911_POINT_1, data, 7))
        return;

      if (data[0] == 0x0A && data[1] == 0x0A)
      {
        const uint8_t reset_val = 0;
        _i2c->writeRegister16(_chip_addr, GT911_POINT_INFO, &reset_val, sizeof(reset_val));
        return;
      }

      const uint16_t x = data[1] | (data[2] << 8);
      const uint16_t y = data[3] | (data[4] << 8);
      setTouchPos(x, y);
      _is_holded = true;
    }
    else
    {
      _is_holded = false;
    }

    processTouch();

    // Обов'язкове скидання статусу для отримання наступного кадру
    const uint8_t reset_val = 0;
    _i2c->writeRegister16(_chip_addr, GT911_POINT_INFO, &reset_val, sizeof(reset_val));
  }

  void GT911::setResolution(uint8_t* out_conf_buf, uint16_t width, uint16_t height)
  {
    uint8_t* ptr = &out_conf_buf[GT911_X_MAX_L - GT911_CONFIG_START];

    ptr[0] = width & 0xFF;          // X Low
    ptr[1] = (width >> 8) & 0xFF;   // X High
    ptr[2] = height & 0xFF;         // Y Low
    ptr[3] = (height >> 8) & 0xFF;  // Y High

    reflashConfig(out_conf_buf);
  }

  void GT911::calculateChecksum(uint8_t* out_conf_buf)
  {
    const uint16_t chksum_offset = GT911_CONFIG_CHKSUM - GT911_CONFIG_START;
    uint8_t checksum = 0;

    for (uint16_t i = 0; i < chksum_offset; ++i)
      checksum += out_conf_buf[i];

    // Формула контрольної суми за специфікацією Goodix
    out_conf_buf[chksum_offset] = (~checksum) + 1;
  }

  void GT911::reflashConfig(uint8_t* out_conf_buf)
  {
    calculateChecksum(out_conf_buf);
    if (!_i2c || !_i2c->writeRegister16(_chip_addr, GT911_CONFIG_START, out_conf_buf, GT911_CONFIG_SIZE))
      return;

    const uint8_t reflash_val = 1;
    _i2c->writeRegister16(_chip_addr, GT911_CONFIG_FRESH, &reflash_val, sizeof(reflash_val));
  }

}  // namespace pixeler

#endif  // GT911_DRIVER
