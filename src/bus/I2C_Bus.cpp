#include "I2C_Bus.h"

#include <Wire.h>
#include <inttypes.h>

#include "util/RecursiveMutexGuard.h"

namespace pixeler
{
  I2C_Bus* I2C_Bus::_buses[I2C_Bus::MAX_BUS_COUNT]{nullptr, nullptr};

  I2C_Bus* I2C_Bus::getBus(uint8_t bus_num)
  {
    if (bus_num >= MAX_BUS_COUNT)
    {
      log_e("Непідтримуваний номер шини I2C: %u", bus_num);
      return nullptr;
    }

    if (!_buses[bus_num])
      _buses[bus_num] = new I2C_Bus(bus_num);

    return _buses[bus_num];
  }

  I2C_Bus::I2C_Bus(uint8_t bus_num)
      : _wire{bus_num == 1u ? &Wire1 : &Wire},
        _mutex{xSemaphoreCreateRecursiveMutex()},
        _bus_num{bus_num}
  {
  }

  I2C_Bus::~I2C_Bus()
  {
    if (_mutex)
      vSemaphoreDelete(_mutex);
  }

  bool I2C_Bus::begin(int8_t sda_pin, int8_t scl_pin, uint32_t freq, I2C_MODE mode, uint8_t slave_addr, void (*receive_callback)(int), void (*request_callback)())
  {
    if (sda_pin < 0 || scl_pin < 0 || sda_pin == scl_pin)
    {
      log_e("Некоректні піни I2C для порту %u. SDA: %i, SCL: %i", _bus_num, sda_pin, scl_pin);
      return false;
    }

    RecursiveMutexGuard lock(_mutex);
    if (!lock)
      return false;

    if (_is_inited)
    {
      if (_sda_pin != sda_pin || _scl_pin != scl_pin)
      {
        log_e("Шина I2C %u вже ініціалізована з іншими пінами (поточні: SDA=%i, SCL=%i; запитані: SDA=%i, SCL=%i)",
              _bus_num, _sda_pin, _scl_pin, sda_pin, scl_pin);
        return false;
      }

      if (_mode != mode || (mode == I2C_MODE_SLAVE && _slave_addr != slave_addr))
      {
        log_e("Шина I2C %u вже ініціалізована в іншому режимі", _bus_num);
        return false;
      }

      if (mode == I2C_MODE_MASTER && freq != 0u && freq != _freq)
      {
        const uint32_t min_freq = freq < _freq ? freq : _freq;
        log_i("Шина I2C %u: запитано іншу частоту (%" PRIu32 " Гц замість %" PRIu32 " Гц). Встановлено меншу: %" PRIu32 " Гц",
              _bus_num, freq, _freq, min_freq);
        if (min_freq < _freq)
        {
          if (_wire->setClock(min_freq))
            _freq = min_freq;
          else
            log_e("Помилка зміни частоти шини I2C %u на %" PRIu32 " Гц", _bus_num, min_freq);
        }
      }

      ++_ref_count;
      return true;
    }

    if (_needs_cleanup)
    {
      if (!_wire->end())
        return false;

      _needs_cleanup = false;
    }

    if (_buffer_size == 0u)
      _buffer_size = I2C_BUFFER_LENGTH;

    if (_wire->setBufferSize(_buffer_size) != _buffer_size)
    {
      log_e("Помилка встановлення розміру буфера I2C");
      return false;
    }

    if (mode == I2C_MODE_MASTER)
    {
      _is_inited = _wire->begin(sda_pin, scl_pin, freq);
    }
    else
    {
      if (!receive_callback || !request_callback)
      {
        log_e("Відсутні обробники подій для режиму I2C_MODE_SLAVE");
        esp_restart();
      }

      _wire->onReceive(receive_callback);
      _wire->onRequest(request_callback);
      _is_inited = _wire->begin(slave_addr, sda_pin, scl_pin, freq);
    }

    if (!_is_inited)
    {
      log_e("Помилка ініціалізації I2C %u. SDA: %i, SCL: %i", _bus_num, sda_pin, scl_pin);
      return false;
    }

    _mode = mode;
    _sda_pin = sda_pin;
    _scl_pin = scl_pin;
    _slave_addr = slave_addr;
    _freq = mode == I2C_MODE_MASTER ? _wire->getClock() : freq;
    _ref_count = 1u;
    log_i("I2C %u успішно ініціалізовано. SDA: %i, SCL: %i, FREQ: %" PRIu32 " Гц", _bus_num, _sda_pin, _scl_pin, _freq);
    return true;
  }

  void I2C_Bus::end()
  {
    RecursiveMutexGuard lock(_mutex);
    if (!lock || !_is_inited)
      return;

    if (_ref_count > 1u)
    {
      --_ref_count;
      return;
    }

    if (_transaction_owner)
    {
      log_e("Неможливо завершити I2C під час транзакції");
      return;
    }

    _wire->flush();
    if (_wire->end())
    {
      _is_inited = false;
      _ref_count = 0u;
    }
    else
    {
      log_e("Помилка деініціалізації I2C");
    }
  }

  bool I2C_Bus::hasConnect(uint8_t addr) const
  {
    RecursiveMutexGuard lock(_mutex);
    if (!lock)
      return false;

    if (!isInited())
      return false;

    _wire->beginTransmission(addr);

    const bool success = _wire->endTransmission() == 0;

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

    _wire->beginTransmission(addr);
    const bool written = data_size == 0u || _wire->write(static_cast<const uint8_t*>(data_buff), data_size) == data_size;
    const bool transmitted = _wire->endTransmission() == 0;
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

    _wire->beginTransmission(addr);
    const bool reg_written = _wire->write(reg) == 1u;
    const bool data_written = data_size == 0u || _wire->write(static_cast<const uint8_t*>(data_buff), data_size) == data_size;
    const bool transmitted = _wire->endTransmission() == 0;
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

    _wire->beginTransmission(addr);
    const bool high_written = _wire->write(static_cast<uint8_t>(reg >> 8)) == 1u;
    const bool low_written = _wire->write(static_cast<uint8_t>(reg & 0xFFu)) == 1u;
    const bool data_written = data_size == 0u || _wire->write(static_cast<const uint8_t*>(data_buff), data_size) == data_size;
    const bool transmitted = _wire->endTransmission() == 0;
    return high_written && low_written && data_written && transmitted;
  }

  bool I2C_Bus::send(const void* data_buff, size_t data_size) const
  {
    RecursiveMutexGuard lock(_mutex);
    if (!lock)
      return false;

    if (!isInited())
      return false;

    return _wire->write(static_cast<const uint8_t*>(data_buff), data_size) == data_size;
  }

  bool I2C_Bus::readRegister8(uint8_t addr, uint8_t reg, void* out_data_buff, uint8_t data_size) const
  {
    RecursiveMutexGuard lock(_mutex);
    if (!lock)
      return false;

    if (!isInited())
      return false;

    _wire->beginTransmission(addr);
    const bool written = _wire->write(reg) == 1u;
    const bool transmitted = _wire->endTransmission() == 0;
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

    _wire->beginTransmission(addr);
    if (_wire->write(reg) != 1u)
    {
      _wire->endTransmission();
      return false;
    }

    if (_wire->endTransmission(false) != 0u)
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

    _wire->beginTransmission(addr);
    const bool high_written = _wire->write(static_cast<uint8_t>(reg >> 8)) == 1u;
    const bool low_written = _wire->write(static_cast<uint8_t>(reg & 0xFFu)) == 1u;
    const bool transmitted = _wire->endTransmission() == 0;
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

    if (_wire->requestFrom(addr, data_size) != data_size)
      return false;

    uint8_t* temp_data = static_cast<uint8_t*>(out_data_buff);
    for (uint8_t i{0u}; i < data_size; ++i)
      temp_data[i] = static_cast<uint8_t>(_wire->read());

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
    while (!_wire->available())
    {
      if ((millis() - start_time) > I2C_AWAIT_TIME_MS)
        return false;
    }

    uint8_t* temp_data = static_cast<uint8_t*>(out_data_buff);
    size_t i{0u};
    while (i < data_size && _wire->available())
      temp_data[i++] = static_cast<uint8_t>(_wire->read());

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

    _wire->beginTransmission(addr);
    _transaction_owner = xTaskGetCurrentTaskHandle();
  }

  bool I2C_Bus::endTransmission() const
  {
    if (!_mutex || xSemaphoreGetMutexHolder(_mutex) != xTaskGetCurrentTaskHandle() ||
        _transaction_owner != xTaskGetCurrentTaskHandle())
      return false;

    const bool success = isInited() && _wire->endTransmission() == 0;
    _transaction_owner = nullptr;
    xSemaphoreGiveRecursive(_mutex);
    return success;
  }

  bool I2C_Bus::isInited() const
  {
    RecursiveMutexGuard lock(_mutex);
    return lock && _is_inited;
  }

  /**
   * @brief Опитує адреси на вже захопленій шині.
   *
   * @param wire Об'єкт TwoWire, на якому виконується сканування.
   * @param[out] addresses Адреси пристроїв, що відповіли.
   * @return true Якщо опитування завершено, false у разі помилки шини.
   */
  static bool scanWire(TwoWire& wire, std::vector<uint8_t>& addresses)
  {
    for (uint8_t address{1u}; address < 127u; ++address)
    {
      wire.beginTransmission(address);
      const uint8_t error = wire.endTransmission();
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
    if (!scanWire(*_wire, addresses))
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
    const uint32_t prev_ref_count = _ref_count;
    if (restore || _needs_cleanup)
    {
      if (!_wire->end())
        return false;

      _is_inited = false;
      _needs_cleanup = false;
      _ref_count = 0u;
    }

    const bool started = _wire->begin(sda, scl, frequency);
    const bool scanned = started && scanWire(*_wire, addresses);
    if (!_wire->end())
      _needs_cleanup = true;

    bool restored = !_needs_cleanup;
    if (restore)
    {
      restored = begin(_sda_pin, _scl_pin, _freq);
      if (restored)
        _ref_count = prev_ref_count;
    }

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

    const size_t new_size = _wire->setBufferSize(buffer_size);
    if (new_size == buffer_size)
    {
      _buffer_size = new_size;
      return true;
    }

    if (_is_inited)
    {
      const bool stopped = _wire->end();
      _is_inited = false;
      _needs_cleanup = !stopped;
      if (stopped && _wire->setBufferSize(_buffer_size) == _buffer_size)
        _is_inited = _wire->begin(_sda_pin, _scl_pin, _freq);

      if (!_is_inited)
      {
        _ref_count = 0u;
        log_e("Не вдалося відновити шину I2C після помилки зміни буфера");
      }
    }
    return false;
  }

  bool I2C_Bus::resizeBuffer(size_t buffer_size)
  {
    RecursiveMutexGuard lock(_mutex);
    if (!lock || _is_inited || _needs_cleanup)
      return false;

    const size_t new_size = _wire->setBufferSize(buffer_size);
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
}  // namespace pixeler
