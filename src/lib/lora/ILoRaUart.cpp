#include "ILoRaUart.h"

#include <cstring>

static constexpr uint32_t CONFIG_BAUD_RATE{9600u};
static constexpr uint32_t NORMAL_BAUD_RATE{115200u};
static constexpr size_t UART_RX_FIFO_SIZE{512u};
static constexpr uint32_t BUSY_TIMEOUT_MS{1000u};
static constexpr uint32_t RESP_TIMEOUT_MS{300u};
static constexpr uint32_t MODE_SWITCH_SETTLE_AUX_MS{15u};
static constexpr uint32_t MODE_SWITCH_SETTLE_NO_AUX_MS{50u};
static constexpr uint32_t RX_INTER_BYTE_TIMEOUT_MS{20u};
static constexpr uint32_t RX_BURST_END_MS{6u};

static constexpr uint8_t FRAME_SYNC_0{0xAAu};
static constexpr uint8_t FRAME_SYNC_1{0x55u};
static constexpr uint8_t FRAME_OVERHEAD{4u};
static constexpr uint8_t CRC8_POLY{0x07u};

namespace pixeler
{
  ILoRaUart::ILoRaUart(const UartPinConfig& pins,
                       AirDataRate min_data_rate,
                       AirDataRate max_data_rate,
                       uint8_t max_pack_len,
                       uint8_t max_channel)
      : ILoRa{min_data_rate, max_data_rate, max_pack_len, max_channel},
        _serial{pins.serial},
        _pins{pins}
  {
  }

  ILoRaUart::~ILoRaUart()
  {
    if (!_is_inited)
      return;

    if (_pins.pin_m0 >= 0)
      digitalWrite(_pins.pin_m0, HIGH);

    if (_pins.pin_m1 >= 0)
      digitalWrite(_pins.pin_m1, HIGH);

    if (_serial && _uart_started)
    {
      _serial->end();
      _uart_started = false;
    }

    _is_inited = false;
  }

  bool ILoRaUart::init()
  {
    if (_is_inited)
      return true;

    if (!_serial || _pins.pin_rx < 0 || _pins.pin_tx < 0 || _pins.pin_m0 < 0 || _pins.pin_m1 < 0)
    {
      log_e("Некоректна конфігурація UART-пінів LoRa");
      return false;
    }

    if (_MAX_PACK_LEN > sizeof(_rx_buf))
    {
      log_e("Розмір пакета перевищує буфер приймача UART");
      return false;
    }

    pinMode(_pins.pin_m0, OUTPUT);
    pinMode(_pins.pin_m1, OUTPUT);

    if (_pins.pin_aux >= 0)
      pinMode(_pins.pin_aux, INPUT);

    enterConfigMode();
    flushRx();

    if (!readRegisters())
    {
      log_e("Помилка ініціалізації UART LoRa: модуль не відповідає");
      _serial->end();
      _uart_started = false;
      _is_inited = false;
      return false;
    }

    _mode = MODE_SLEEP;
    _is_inited = true;
    log_i("UART LoRa успішно ініціалізовано");
    return true;
  }

  void ILoRaUart::end()
  {
    if (!_is_inited)
      return;

    enterConfigMode();
    if (_uart_started)
    {
      _serial->end();
      _uart_started = false;
    }

    resetRxState();
    _mode = MODE_SLEEP;
    _is_inited = false;
  }

  bool ILoRaUart::applySettings(bool save_to_flash)
  {
    if (!_is_inited)
    {
      log_e("Модуль LoRa не ініціалізовано");
      return false;
    }

    const Mode prev_mode = _mode;

    enterConfigMode();
    flushRx();
    configShadowReg();

    const bool ok = writeRegisters(save_to_flash);
    if (!ok)
      log_e("Помилка запису налаштувань у LoRa");

    if (prev_mode == MODE_NORMAL)
      enterNormalMode();

    return ok;
  }

  void ILoRaUart::setMode(Mode mode)
  {
    if (!_is_inited || mode == _mode)
      return;

    if (mode == MODE_NORMAL)
      enterNormalMode();
    else
      enterConfigMode();
  }

  bool ILoRaUart::sendPacket(const uint8_t* data, uint8_t len)
  {
    if (!_is_inited || _mode != MODE_NORMAL)
    {
      log_e("Модуль LoRa не готовий до передачі");
      return false;
    }

    if (!data || len == 0 || len > getMaxPacketLen())
    {
      log_e("Некоректна довжина пакета: %u", len);
      return false;
    }

    if (!waitWhileBusy())
      return false;

    if (!_use_framing)
      return _serial->write(data, len) == len;

    const uint8_t header[3]{FRAME_SYNC_0, FRAME_SYNC_1, len};
    const uint8_t crc = calcCrc8(len, data, len);

    size_t written = _serial->write(header, sizeof(header));
    written += _serial->write(data, len);
    written += _serial->write(&crc, 1u);

    return written == static_cast<size_t>(len + FRAME_OVERHEAD);
  }

  bool ILoRaUart::packetAvailable()
  {
    if (!_is_inited || _mode != MODE_NORMAL)
      return false;

    pollRx();
    return _rx_ready;
  }

  uint8_t ILoRaUart::readPacket(uint8_t* out_buff, uint8_t max_len)
  {
    if (!_is_inited || _mode != MODE_NORMAL || !out_buff || max_len == 0)
      return 0;

    pollRx();

    if (!_rx_ready)
      return 0;

    if (_rx_ready_len > max_len)
    {
      log_e("Прийнятий пакет (%u Б) перевищує буфер (%u Б)", _rx_ready_len, max_len);
      _rx_ready = false;
      _rx_ready_len = 0;
      return 0;
    }

    const uint8_t copied = _rx_ready_len;
    std::memcpy(out_buff, _rx_buf, copied);

    _rx_ready = false;
    _rx_ready_len = 0;
    return copied;
  }

  void ILoRaUart::flushRx()
  {
    if (_serial && _uart_started)
    {
      while (_serial->available() > 0)
        _serial->read();
    }

    resetRxState();
  }

  bool ILoRaUart::isBusy() const
  {
    if (_pins.pin_aux < 0)
      return false;

    return digitalRead(_pins.pin_aux) == LOW;
  }

  uint8_t ILoRaUart::getMaxPacketLen() const
  {
    if (!_use_framing)
      return _MAX_PACK_LEN;

    return (_MAX_PACK_LEN > FRAME_OVERHEAD) ? static_cast<uint8_t>(_MAX_PACK_LEN - FRAME_OVERHEAD) : 0u;
  }

  void ILoRaUart::setFramingEnabled(bool enabled)
  {
    _use_framing = enabled;

    const uint8_t max_len = getMaxPacketLen();
    if (_packet_len > max_len)
      _packet_len = max_len;

    resetRxState();
  }

  bool ILoRaUart::isFramingEnabled() const
  {
    return _use_framing;
  }

  bool ILoRaUart::waitWhileBusy() const
  {
    if (_pins.pin_aux < 0)
      return true;

    bool was_busy = false;
    const uint32_t start_ms = millis();

    while (isBusy())
    {
      was_busy = true;
      if (millis() - start_ms >= BUSY_TIMEOUT_MS)
      {
        log_e("Таймаут очікування AUX LoRa");
        return false;
      }

      delay(1);
    }

    // За даташитом E32/E220 після фронту AUX LOW -> HIGH потрібна пауза 2 мс
    if (was_busy)
      delay(2);

    return true;
  }

  bool ILoRaUart::waitResponse(size_t resp_size) const
  {
    const uint32_t start_ms = millis();
    while (static_cast<size_t>(_serial->available()) < resp_size)
    {
      if (millis() - start_ms >= RESP_TIMEOUT_MS)
      {
        log_e("Таймаут відповіді LoRa (очікувалося %zu, отримано %d)", resp_size, _serial->available());
        return false;
      }

      delay(1);
    }

    return true;
  }

  uint8_t ILoRaUart::calcWireLen(uint8_t payload_len) const
  {
    if (payload_len == 0)
      return 0;

    return _use_framing ? static_cast<uint8_t>(payload_len + FRAME_OVERHEAD) : payload_len;
  }

  void ILoRaUart::enterConfigMode()
  {
    waitWhileBusy();

    digitalWrite(_pins.pin_m0, HIGH);
    digitalWrite(_pins.pin_m1, HIGH);
    delay((_pins.pin_aux < 0) ? MODE_SWITCH_SETTLE_NO_AUX_MS : MODE_SWITCH_SETTLE_AUX_MS);
    waitWhileBusy();

    if (_uart_started)
      _serial->end();

    _serial->setRxBufferSize(UART_RX_FIFO_SIZE);
    _serial->begin(CONFIG_BAUD_RATE, SERIAL_8N1, _pins.pin_rx, _pins.pin_tx);
    _uart_started = true;
    resetRxState();
    _mode = MODE_SLEEP;
  }

  void ILoRaUart::enterNormalMode()
  {
    waitWhileBusy();

    digitalWrite(_pins.pin_m0, LOW);
    digitalWrite(_pins.pin_m1, LOW);
    delay((_pins.pin_aux < 0) ? MODE_SWITCH_SETTLE_NO_AUX_MS : MODE_SWITCH_SETTLE_AUX_MS);
    waitWhileBusy();

    if (_uart_started)
      _serial->end();

    _serial->setRxBufferSize(UART_RX_FIFO_SIZE);
    _serial->begin(NORMAL_BAUD_RATE, SERIAL_8N1, _pins.pin_rx, _pins.pin_tx);
    _uart_started = true;
    flushRx();
    _mode = MODE_NORMAL;
  }

  void ILoRaUart::pollRx()
  {
    if (_rx_ready)
      return;

    const uint32_t now_ms = millis();

    if (_use_framing)
    {
      if (_rx_state != RX_SYNC_0 && (now_ms - _last_rx_byte_ms) > RX_INTER_BYTE_TIMEOUT_MS)
        resetRxState();

      while (_serial->available() > 0 && !_rx_ready)
      {
        const uint8_t byte_val = static_cast<uint8_t>(_serial->read());
        _last_rx_byte_ms = millis();

        switch (_rx_state)
        {
          case RX_SYNC_0:
            if (byte_val == FRAME_SYNC_0)
              _rx_state = RX_SYNC_1;
            break;

          case RX_SYNC_1:
            if (byte_val == FRAME_SYNC_1)
              _rx_state = RX_LEN;
            else if (byte_val != FRAME_SYNC_0)
              _rx_state = RX_SYNC_0;
            break;

          case RX_LEN:
            if (byte_val > 0 && byte_val <= getMaxPacketLen())
            {
              _rx_expected_len = byte_val;
              _rx_pos = 0;
              _rx_state = RX_PAYLOAD;
            }
            else
            {
              _rx_state = RX_SYNC_0;
            }
            break;

          case RX_PAYLOAD:
            _rx_buf[_rx_pos++] = byte_val;
            if (_rx_pos == _rx_expected_len)
              _rx_state = RX_CRC;
            break;

          case RX_CRC:
            if (byte_val == calcCrc8(_rx_expected_len, _rx_buf, _rx_expected_len))
            {
              _rx_ready_len = _rx_expected_len;
              _rx_ready = true;
            }
            _rx_pos = 0;
            _rx_expected_len = 0;
            _rx_state = RX_SYNC_0;
            break;
        }
      }

      return;
    }

    if (_packet_len > 0)
    {
      if (_rx_pos > 0 && (now_ms - _last_rx_byte_ms) > RX_INTER_BYTE_TIMEOUT_MS)
        _rx_pos = 0;

      while (_serial->available() > 0 && _rx_pos < _packet_len)
      {
        _rx_buf[_rx_pos++] = static_cast<uint8_t>(_serial->read());
        _last_rx_byte_ms = millis();
      }

      if (_rx_pos == _packet_len)
      {
        _rx_ready_len = _packet_len;
        _rx_ready = true;
        _rx_pos = 0;
      }

      return;
    }

    while (_serial->available() > 0 && _rx_pos < _MAX_PACK_LEN)
    {
      _rx_buf[_rx_pos++] = static_cast<uint8_t>(_serial->read());
      _last_rx_byte_ms = millis();
    }

    if (_rx_pos == _MAX_PACK_LEN ||
        (_rx_pos > 0 && _serial->available() == 0 && (millis() - _last_rx_byte_ms) >= RX_BURST_END_MS))
    {
      _rx_ready_len = _rx_pos;
      _rx_ready = true;
      _rx_pos = 0;
    }
  }

  void ILoRaUart::resetRxState()
  {
    _rx_state = RX_SYNC_0;
    _rx_pos = 0;
    _rx_expected_len = 0;
    _rx_ready_len = 0;
    _rx_ready = false;
  }

  uint8_t ILoRaUart::calcCrc8(uint8_t init_byte, const uint8_t* data, uint8_t len)
  {
    uint8_t crc = init_byte;
    for (uint8_t bit{0}; bit < 8u; ++bit)
      crc = (crc & 0x80u) ? static_cast<uint8_t>((crc << 1) ^ CRC8_POLY) : static_cast<uint8_t>(crc << 1);

    for (uint8_t i{0}; i < len; ++i)
    {
      crc ^= data[i];
      for (uint8_t bit{0}; bit < 8u; ++bit)
        crc = (crc & 0x80u) ? static_cast<uint8_t>((crc << 1) ^ CRC8_POLY) : static_cast<uint8_t>(crc << 1);
    }

    return crc;
  }
}  // namespace pixeler
