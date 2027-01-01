#include "I2cSlaveLink.h"

#include <Arduino.h>

#include <cstring>

static constexpr lora_wt::I2cSlaveFrame EMPTY_SLAVE_FRAME{lora_wt::MSG_NONE, 0u, {}, 0u};

I2cSlaveLink* I2cSlaveLink::_active_instance{nullptr};

I2cSlaveLink::~I2cSlaveLink()
{
  end();
}

bool I2cSlaveLink::begin(uint8_t bus_num, int8_t sda_pin, int8_t scl_pin, int8_t int_pin, uint8_t slave_addr)
{
  if (_is_inited)
    return true;

  _int_pin = int_pin;
  _int_pin_valid = (_int_pin >= 0 && digitalPinIsValid(_int_pin));
  if (_int_pin_valid)
  {
    pinMode(_int_pin, OUTPUT);
    digitalWrite(_int_pin, LOW);
  }
  else
  {
    log_e("Некоректний пін I2C INT: %d", static_cast<int>(_int_pin));
  }

  _i2c = pixeler::I2C_Bus::getBus(bus_num);
  if (!_i2c)
    return false;

  if (!_i2c->ensureBufferSize(lora_wt::WT_I2C_BUFFER_SIZE))
  {
    log_e("Не вдалося налаштувати розмір буфера I2C Slave");
    _i2c = nullptr;
    return false;
  }

  _active_instance = this;

  if (!_i2c->begin(sda_pin,
                   scl_pin,
                   lora_wt::WT_I2C_FREQ_HZ,
                   pixeler::I2C_Bus::I2C_MODE_SLAVE,
                   slave_addr,
                   onReceiveThunk,
                   onRequestThunk))
  {
    _active_instance = nullptr;
    _i2c = nullptr;
    return false;
  }

  _is_inited = true;
  return true;
}

void I2cSlaveLink::end()
{
  if (!_is_inited)
    return;

  setIntLevel(false);

  if (_i2c)
  {
    _i2c->end();
    _i2c = nullptr;
  }

  if (_active_instance == this)
    _active_instance = nullptr;

  portENTER_CRITICAL(&_lock);
  _rx_head = _rx_tail = _rx_count = 0u;
  _tx_head = _tx_tail = _tx_count = 0u;
  portEXIT_CRITICAL(&_lock);

  _is_inited = false;
}

bool I2cSlaveLink::popCommand(IncomingCommand& out_cmd)
{
  bool has_cmd{false};

  portENTER_CRITICAL(&_lock);
  if (_rx_count > 0u)
  {
    const IncomingCommand& slot = _rx_queue[_rx_tail];
    out_cmd.len = slot.len;
    std::memcpy(out_cmd.data, slot.data, slot.len);
    _rx_tail = static_cast<uint8_t>((_rx_tail + 1u) % RX_QUEUE_CAP);
    --_rx_count;
    has_cmd = true;
  }
  portEXIT_CRITICAL(&_lock);

  return has_cmd;
}

void I2cSlaveLink::pushFrame(lora_wt::I2cSlaveFrame frame)
{
  if (frame.payload_len > lora_wt::WT_I2C_SLAVE_PAYLOAD_MAX)
    frame.payload_len = lora_wt::WT_I2C_SLAVE_PAYLOAD_MAX;

  frame.crc8 = lora_wt::calcCrc8(reinterpret_cast<const uint8_t*>(&frame),
                                 sizeof(lora_wt::I2cSlaveFrame) - 1u);

  portENTER_CRITICAL(&_lock);
  if (_tx_count == TX_QUEUE_CAP)
  {
    // Якщо черга переповнена: для аудіо дропаємо найстаріший запис; для команд також звільняємо слот.
    _tx_tail = static_cast<uint8_t>((_tx_tail + 1u) % TX_QUEUE_CAP);
    --_tx_count;
  }

  _tx_queue[_tx_head] = frame;
  _tx_head = static_cast<uint8_t>((_tx_head + 1u) % TX_QUEUE_CAP);
  ++_tx_count;
  setIntLevel(true);
  portEXIT_CRITICAL(&_lock);
}

bool I2cSlaveLink::isInited() const
{
  return _is_inited;
}

void I2cSlaveLink::onReceiveThunk(int num_bytes)
{
  if (_active_instance)
    _active_instance->handleReceive(num_bytes);
}

void I2cSlaveLink::onRequestThunk()
{
  if (_active_instance)
    _active_instance->handleRequest();
}

void I2cSlaveLink::handleReceive(int num_bytes)
{
  if (!_i2c || num_bytes <= 0)
    return;

  uint8_t buf[lora_wt::WT_I2C_BUFFER_SIZE]{};
  size_t remaining = static_cast<size_t>(num_bytes);
  if (remaining > sizeof(buf))
  {
    while (remaining > 0u)
    {
      const size_t chunk = (remaining > sizeof(buf)) ? sizeof(buf) : remaining;
      if (!_i2c->receive(buf, chunk))
        break;

      remaining -= chunk;
    }

    return;
  }

  if (!_i2c->receive(buf, remaining))
    return;

  if (remaining < 2u)
    return;

  const uint8_t expected_crc = lora_wt::calcCrc8(buf, remaining - 1u);
  if (expected_crc != buf[remaining - 1u])
    return;

  portENTER_CRITICAL(&_lock);
  if (_rx_count == RX_QUEUE_CAP)
  {
    _rx_tail = static_cast<uint8_t>((_rx_tail + 1u) % RX_QUEUE_CAP);
    --_rx_count;
  }

  IncomingCommand& slot = _rx_queue[_rx_head];
  std::memcpy(slot.data, buf, remaining);
  slot.len = static_cast<uint8_t>(remaining);
  _rx_head = static_cast<uint8_t>((_rx_head + 1u) % RX_QUEUE_CAP);
  ++_rx_count;
  portEXIT_CRITICAL(&_lock);
}

void I2cSlaveLink::handleRequest()
{
  if (!_i2c)
    return;

  lora_wt::I2cSlaveFrame frame{};
  bool has_frame{false};

  portENTER_CRITICAL(&_lock);
  if (_tx_count > 0u)
  {
    frame = _tx_queue[_tx_tail];
    _tx_tail = static_cast<uint8_t>((_tx_tail + 1u) % TX_QUEUE_CAP);
    --_tx_count;
    has_frame = true;
  }
  setIntLevel(_tx_count > 0u);
  portEXIT_CRITICAL(&_lock);

  if (!has_frame)
    frame = EMPTY_SLAVE_FRAME;

  _i2c->send(&frame, sizeof(frame));
}

void I2cSlaveLink::setIntLevel(bool high) const
{
  if (_int_pin_valid)
    digitalWrite(_int_pin, high ? HIGH : LOW);
}
