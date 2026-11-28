#include "I2C_Bus.h"

#include <Wire.h>

namespace pixeler
{
  bool I2C_Bus::begin(I2C_MODE mode, uint8_t slave_addr, void (*receive_callback)(int), void (*request_callback)())
  {
    if (_is_inited)
      return true;

    if (_buffer_size == 0u)
    {
      _buffer_size = Wire.setBufferSize(I2C_BUFFER_LENGTH);
      if (_buffer_size == 0u)
      {
        log_e("Помилка встановлення розміру буфера I2C");
        return false;
      }
    }

    if (mode == I2C_MODE_MASTER)
    {
      _is_inited = Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    }
    else
    {
      if (!receive_callback || !request_callback)
      {
        log_e("Відсутні обробники подій для режиму I2C_MODE_SLAVE");
        esp_restart();
      }

      Wire.onReceive(receive_callback);
      Wire.onRequest(request_callback);
      _is_inited = Wire.begin(slave_addr, PIN_I2C_SDA, PIN_I2C_SCL, 0);
    }

    if (!_is_inited)
    {
      log_e("Помилка ініціалізації I2C");
      return false;
    }

    return true;
  }

  void I2C_Bus::end()
  {
    if (!_is_inited)
      return;

    Wire.flush();
    Wire.end();
    _is_inited = false;
  }

  bool I2C_Bus::hasConnect(uint8_t addr) const
  {
    if (!isInited())
      return false;

    Wire.beginTransmission(addr);

    const bool success = Wire.endTransmission() == 0;

    if (!success)
      log_e("Відсутнє з'єднання з I2C-пристроєм за адресою: 0x%X", addr);

    return success;
  }

  bool I2C_Bus::write(uint8_t addr, const void* data_buff, size_t data_size) const
  {
    if (!isInited())
      return false;

    if (data_size > _buffer_size)
    {
      log_e("Переповнення буфера передачі I2C (%zu > %zu байтів)", data_size, _buffer_size);
      return false;
    }

    Wire.beginTransmission(addr);
    if (data_size > 0u)
      Wire.write(static_cast<const uint8_t*>(data_buff), data_size);

    return Wire.endTransmission() == 0;
  }

  bool I2C_Bus::writeRegister8(uint8_t addr, uint8_t reg, const void* data_buff, size_t data_size) const
  {
    if (!isInited())
      return false;

    if (_buffer_size < 1u || data_size > _buffer_size - 1u)
    {
      log_e("Переповнення буфера передачі I2C (%zu > %zu байтів)", data_size + 1u, _buffer_size);
      return false;
    }

    Wire.beginTransmission(addr);
    Wire.write(reg);
    if (data_size > 0u)
      Wire.write(static_cast<const uint8_t*>(data_buff), data_size);

    return Wire.endTransmission() == 0;
  }

  bool I2C_Bus::writeRegister16(uint8_t addr, uint16_t reg, const void* data_buff, size_t data_size) const
  {
    if (!isInited())
      return false;

    if (_buffer_size < 2u || data_size > _buffer_size - 2u)
    {
      log_e("Переповнення буфера передачі I2C (%zu > %zu байтів)", data_size + 2u, _buffer_size);
      return false;
    }

    Wire.beginTransmission(addr);
    Wire.write(static_cast<uint8_t>(reg >> 8));
    Wire.write(static_cast<uint8_t>(reg & 0xFFu));
    if (data_size > 0u)
      Wire.write(static_cast<const uint8_t*>(data_buff), data_size);

    return Wire.endTransmission() == 0;
  }

  bool I2C_Bus::send(const void* data_buff, size_t data_size) const
  {
    if (!isInited())
      return false;

    return Wire.write(static_cast<const uint8_t*>(data_buff), data_size) == data_size;
  }

  bool I2C_Bus::readRegister8(uint8_t addr, uint8_t reg, void* out_data_buff, uint8_t data_size) const
  {
    if (!isInited())
      return false;

    Wire.beginTransmission(addr);
    Wire.write(reg);
    if (Wire.endTransmission() != 0)
      return false;

    return read(addr, out_data_buff, data_size);
  }

  bool I2C_Bus::readRegister16(uint8_t addr, uint16_t reg, void* out_data_buff, uint8_t data_size) const
  {
    if (!isInited())
      return false;

    Wire.beginTransmission(addr);
    Wire.write(static_cast<uint8_t>(reg >> 8));
    Wire.write(static_cast<uint8_t>(reg & 0xFFu));
    if (Wire.endTransmission() != 0)
      return false;

    return read(addr, out_data_buff, data_size);
  }

  bool I2C_Bus::read(uint8_t addr, void* out_data_buff, uint8_t data_size) const
  {
    if (!isInited())
      return false;

    if (data_size == 0u)
      return true;

    if (Wire.requestFrom(addr, data_size) != data_size)
      return false;

    uint8_t* temp_data = static_cast<uint8_t*>(out_data_buff);
    for (uint8_t i{0u}; i < data_size; ++i)
      temp_data[i] = static_cast<uint8_t>(Wire.read());

    return true;
  }

  bool I2C_Bus::receive(void* out_data_buff, size_t data_size) const
  {
    if (!isInited())
      return false;

    if (data_size == 0u)
      return true;

    const unsigned long start_time = millis();
    while (!Wire.available())
    {
      if ((millis() - start_time) > I2C_AWAIT_TIME_MS)
        return false;
    }

    uint8_t* temp_data = static_cast<uint8_t*>(out_data_buff);
    size_t i{0u};
    while (i < data_size && Wire.available())
      temp_data[i++] = static_cast<uint8_t>(Wire.read());

    return i == data_size;
  }

  void I2C_Bus::beginTransmission(uint8_t addr) const
  {
    if (!isInited())
      return;

    Wire.beginTransmission(addr);
  }

  bool I2C_Bus::endTransmission() const
  {
    if (!isInited())
      return false;

    return Wire.endTransmission() == 0;
  }

  bool I2C_Bus::isInited() const
  {
    if (!_is_inited) [[unlikely]]
    {
      log_e("I2C не ініціалізовано");
      return false;
    }

    return true;
  }

  void I2C_Bus::scanBus() const
  {
    if (!isInited())
      return;

    log_i("Розпочато сканування шини I2C");

    int devices_num{0};

    for (uint8_t address{1u}; address < 127u; ++address)
    {
      Wire.beginTransmission(address);
      const uint8_t error = Wire.endTransmission();

      if (error == 0u)
      {
        log_i("Виявлено пристрій за адресою: 0x%02X", address);
        ++devices_num;
      }
      else if (error == 4u)
      {
        log_i("Невідома помилка за адресою: 0x%02X", address);
      }
    }

    if (devices_num == 0)
      log_i("I2C-пристроїв не виявлено");
    else
      log_i("Сканування завершено");
  }

  void I2C_Bus::setBufferSize(size_t buffer_size)
  {
    if (_is_inited)
    {
      log_e("Розмір буфера I2C потрібно встановлювати до виклику begin()");
      return;
    }

    const size_t new_size = Wire.setBufferSize(buffer_size);
    if (new_size == 0u || new_size != buffer_size)
      log_e("Помилка встановлення розміру буфера I2C: %zu", buffer_size);

    if (new_size > 0u)
      _buffer_size = new_size;
  }

  I2C_Bus _i2c;
}  // namespace pixeler
