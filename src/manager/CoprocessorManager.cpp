#include "CoprocessorManager.h"

#include "bus/I2C_Bus.h"

namespace pixeler
{
#ifdef HAS_COPROCESSOR

  bool CoprocessorManager::connect()
  {
    if (_is_connected)
      return true;

    _i2c = I2C_Bus::getBus(0);
    if (!_i2c || !_i2c->begin(PIN_I2C_SDA, PIN_I2C_SCL) || !_i2c->hasConnect(COPROCESSOR_ADDR))
    {
      log_e("Помилка підключення до співпроцесора");
      _is_connected = false;
      return _is_connected;
    }

    log_i("З'єднання з співпроцесором встановлено");

    _is_connected = true;
    return _is_connected;
  }

  bool CoprocessorManager::reconnect()
  {
    if (_i2c)
      _i2c->end();

    _is_connected = false;
    return connect();
  }

  bool CoprocessorManager::sendCmd(const void* cmd_data, size_t data_size, uint8_t resp_delay) const
  {
    if (!_is_connected || !_i2c)
      return false;

    if (!_i2c->write(COPROCESSOR_ADDR, cmd_data, data_size))
    {
      log_e("Співпроцесор не відповідає");
      return false;
    }
    delay(resp_delay);
    return true;
  }

  bool CoprocessorManager::readData(void* out_buf, size_t data_size) const
  {
    if (!_is_connected || !_i2c)
      return false;

    if (!_i2c->read(COPROCESSOR_ADDR, out_buf, data_size))
    {
      log_e("Не вдалося прочитати очікувану кількість байтів");
      return false;
    }

    return true;
  }

  CoprocessorManager _ccpu;

#endif  // HAS_COPROCESSOR
}  // namespace pixeler
