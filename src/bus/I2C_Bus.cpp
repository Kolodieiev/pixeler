#include "I2C_Bus.h"

#include <Wire.h>

#include "util/RecursiveMutexGuard.h"

namespace pixeler
{
  I2C_Bus::I2C_Bus() : _mutex{xSemaphoreCreateRecursiveMutex()} {}

  I2C_Bus::~I2C_Bus()
  {
    if (_mutex)
      vSemaphoreDelete(_mutex);
  }

  bool I2C_Bus::begin(I2C_MODE mode, uint8_t slave_addr, void (*receive_callback)(int), void (*request_callback)())
  {
    RecursiveMutexGuard lock(_mutex);
    if (!lock)
      return false;

    if (_is_inited)
      return true;

    if (_needs_cleanup)
    {
      if (!Wire.end())
        return false;

      _needs_cleanup = false;
    }

    if (_buffer_size == 0u)
      _buffer_size = I2C_BUFFER_LENGTH;

    if (Wire.setBufferSize(_buffer_size) != _buffer_size)
    {
      log_e("Помилка встановлення розміру буфера I2C");
      return false;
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

    _mode = mode;
    return true;
  }

  void I2C_Bus::end()
  {
    RecursiveMutexGuard lock(_mutex);
    if (!lock)
      return;

    if (!_is_inited)
      return;

    if (_transaction_owner)
    {
      log_e("Неможливо завершити I2C під час транзакції");
      return;
    }

    Wire.flush();
    if (Wire.end())
      _is_inited = false;
    else
      log_e("Помилка деініціалізації I2C");
  }

  bool I2C_Bus::hasConnect(uint8_t addr) const
  {
    RecursiveMutexGuard lock(_mutex);
    if (!lock)
      return false;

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
    RecursiveMutexGuard lock(_mutex);
    if (!lock)
      return false;

    if (!isInited())
      return false;

    if (data_size > _buffer_size)
    {
      log_e("Переповнення буфера передачі I2C (%zu > %zu байтів)", data_size, _buffer_size);
      return false;
    }

    Wire.beginTransmission(addr);
    const bool written = data_size == 0u || Wire.write(static_cast<const uint8_t*>(data_buff), data_size) == data_size;
    const bool transmitted = Wire.endTransmission() == 0;
    return written && transmitted;
  }

  bool I2C_Bus::writeRegister8(uint8_t addr, uint8_t reg, const void* data_buff, size_t data_size) const
  {
    RecursiveMutexGuard lock(_mutex);
    if (!lock)
      return false;

    if (!isInited())
      return false;

    if (_buffer_size < 1u || data_size > _buffer_size - 1u)
    {
      log_e("Переповнення буфера передачі I2C (%zu > %zu байтів)", data_size + 1u, _buffer_size);
      return false;
    }

    Wire.beginTransmission(addr);
    const bool reg_written = Wire.write(reg) == 1u;
    const bool data_written = data_size == 0u || Wire.write(static_cast<const uint8_t*>(data_buff), data_size) == data_size;
    const bool transmitted = Wire.endTransmission() == 0;
    return reg_written && data_written && transmitted;
  }

  bool I2C_Bus::writeRegister16(uint8_t addr, uint16_t reg, const void* data_buff, size_t data_size) const
  {
    RecursiveMutexGuard lock(_mutex);
    if (!lock)
      return false;

    if (!isInited())
      return false;

    if (_buffer_size < 2u || data_size > _buffer_size - 2u)
    {
      log_e("Переповнення буфера передачі I2C (%zu > %zu байтів)", data_size + 2u, _buffer_size);
      return false;
    }

    Wire.beginTransmission(addr);
    const bool high_written = Wire.write(static_cast<uint8_t>(reg >> 8)) == 1u;
    const bool low_written = Wire.write(static_cast<uint8_t>(reg & 0xFFu)) == 1u;
    const bool data_written = data_size == 0u || Wire.write(static_cast<const uint8_t*>(data_buff), data_size) == data_size;
    const bool transmitted = Wire.endTransmission() == 0;
    return high_written && low_written && data_written && transmitted;
  }

  bool I2C_Bus::send(const void* data_buff, size_t data_size) const
  {
    RecursiveMutexGuard lock(_mutex);
    if (!lock)
      return false;

    if (!isInited())
      return false;

    return Wire.write(static_cast<const uint8_t*>(data_buff), data_size) == data_size;
  }

  bool I2C_Bus::readRegister8(uint8_t addr, uint8_t reg, void* out_data_buff, uint8_t data_size) const
  {
    RecursiveMutexGuard lock(_mutex);
    if (!lock)
      return false;

    if (!isInited())
      return false;

    Wire.beginTransmission(addr);
    const bool written = Wire.write(reg) == 1u;
    const bool transmitted = Wire.endTransmission() == 0;
    if (!written || !transmitted)
      return false;

    return read(addr, out_data_buff, data_size);
  }

  bool I2C_Bus::readRegister8RepeatedStart(uint8_t addr, uint8_t reg, void* out_data_buff, uint8_t data_size) const
  {
    RecursiveMutexGuard lock(_mutex);
    if (!lock || !isInited() || _mode != I2C_MODE_MASTER || _transaction_owner || data_size > _buffer_size)
      return false;

    if (data_size == 0u)
      return true;

    Wire.beginTransmission(addr);
    if (Wire.write(reg) != 1u)
    {
      Wire.endTransmission();
      return false;
    }

    if (Wire.endTransmission(false) != 0u)
      return false;

    return read(addr, out_data_buff, data_size);
  }

  bool I2C_Bus::readRegister16(uint8_t addr, uint16_t reg, void* out_data_buff, uint8_t data_size) const
  {
    RecursiveMutexGuard lock(_mutex);
    if (!lock)
      return false;

    if (!isInited())
      return false;

    Wire.beginTransmission(addr);
    const bool high_written = Wire.write(static_cast<uint8_t>(reg >> 8)) == 1u;
    const bool low_written = Wire.write(static_cast<uint8_t>(reg & 0xFFu)) == 1u;
    const bool transmitted = Wire.endTransmission() == 0;
    if (!high_written || !low_written || !transmitted)
      return false;

    return read(addr, out_data_buff, data_size);
  }

  bool I2C_Bus::read(uint8_t addr, void* out_data_buff, uint8_t data_size) const
  {
    RecursiveMutexGuard lock(_mutex);
    if (!lock)
      return false;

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
    RecursiveMutexGuard lock(_mutex);
    if (!lock)
      return false;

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
    if (!_mutex || xSemaphoreTakeRecursive(_mutex, portMAX_DELAY) != pdTRUE)
      return;

    if (!isInited())
    {
      xSemaphoreGiveRecursive(_mutex);
      return;
    }

    if (_transaction_owner)
    {
      xSemaphoreGiveRecursive(_mutex);
      return;
    }

    Wire.beginTransmission(addr);
    _transaction_owner = xTaskGetCurrentTaskHandle();
  }

  bool I2C_Bus::endTransmission() const
  {
    if (!_mutex || xSemaphoreGetMutexHolder(_mutex) != xTaskGetCurrentTaskHandle() ||
        _transaction_owner != xTaskGetCurrentTaskHandle())
      return false;

    const bool success = isInited() && Wire.endTransmission() == 0;
    _transaction_owner = nullptr;
    xSemaphoreGiveRecursive(_mutex);
    return success;
  }

  bool I2C_Bus::isInited() const
  {
    RecursiveMutexGuard lock(_mutex);
    if (!lock)
      return false;

    if (!_is_inited) [[unlikely]]
    {
      log_e("I2C не ініціалізовано");
      return false;
    }

    return true;
  }

  /**
   * @brief Опитує адреси на вже захопленій шині.
   *
   * @param[out] addresses Адреси пристроїв, що відповіли.
   * @return true Якщо опитування завершено, false у разі помилки шини.
   */
  static bool scanWire(std::vector<uint8_t>& addresses)
  {
    for (uint8_t address{1u}; address < 127u; ++address)
    {
      Wire.beginTransmission(address);
      const uint8_t error = Wire.endTransmission();
      if (error == 0u)
        addresses.push_back(address);
      else if (error != 2u)
        return false;
    }
    return true;
  }

  std::vector<uint8_t> I2C_Bus::scanBus() const
  {
    RecursiveMutexGuard lock(_mutex);
    if (!lock || !_is_inited || _mode != I2C_MODE_MASTER || _transaction_owner)
      return {};

    std::vector<uint8_t> addresses;
    if (!scanWire(addresses))
      return {};

    return addresses;
  }

  bool I2C_Bus::scanBus(int sda, int scl, uint32_t frequency, std::vector<uint8_t>& addresses)
  {
    addresses.clear();
    RecursiveMutexGuard lock(_mutex);
    if (!lock || _transaction_owner || (_is_inited && _mode != I2C_MODE_MASTER) ||
        sda < 0 || scl < 0 || sda == scl || !frequency)
      return false;

    const bool restore = _is_inited;
    if (restore || _needs_cleanup)
    {
      if (!Wire.end())
        return false;

      _is_inited = false;
      _needs_cleanup = false;
    }

    const bool started = Wire.begin(sda, scl, frequency);
    const bool scanned = started && scanWire(addresses);
    if (!Wire.end())
      _needs_cleanup = true;

    const bool restored = restore ? begin() : !_needs_cleanup;
    if (!scanned || !restored)
      addresses.clear();

    return scanned && restored;
  }

  void I2C_Bus::setBufferSize(size_t buffer_size)
  {
    if (!ensureBufferSize(buffer_size))
      log_e("Помилка встановлення розміру буфера I2C: %zu", buffer_size);
  }

  bool I2C_Bus::ensureBufferSize(size_t buffer_size)
  {
    RecursiveMutexGuard lock(_mutex);
    if (!lock)
      return false;

    if (_needs_cleanup)
      return false;

    if (buffer_size <= _buffer_size)
      return true;

    if (_transaction_owner)
      return false;

    if (_is_inited && _mode == I2C_MODE_SLAVE)
    {
      log_e("Неможливо змінити буфер активної шини I2C у режимі slave");
      return false;
    }

    const size_t new_size = Wire.setBufferSize(buffer_size);
    if (new_size == buffer_size)
    {
      _buffer_size = new_size;
      return true;
    }

    if (_is_inited)
    {
      const bool stopped = Wire.end();
      _is_inited = false;
      _needs_cleanup = !stopped;
      if (stopped && Wire.setBufferSize(_buffer_size) == _buffer_size)
        _is_inited = Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);

      if (!_is_inited)
        log_e("Не вдалося відновити шину I2C після помилки зміни буфера");
    }
    return false;
  }

  bool I2C_Bus::resizeBuffer(size_t buffer_size)
  {
    RecursiveMutexGuard lock(_mutex);
    if (!lock || _is_inited || _needs_cleanup)
      return false;

    const size_t new_size = Wire.setBufferSize(buffer_size);
    if (new_size != buffer_size || new_size == 0u)
      return false;

    _buffer_size = new_size;
    return true;
  }

  size_t I2C_Bus::getBufferSize() const
  {
    RecursiveMutexGuard lock(_mutex);
    return lock ? _buffer_size : 0u;
  }

  I2C_Bus _i2c;
}  // namespace pixeler
