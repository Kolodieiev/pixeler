#include "LRE22M.h"

static constexpr pixeler::ILoRa::AirDataRate LRE22M_MIN_DATA_RATE{pixeler::ILoRa::AIR_DATA_RATE_0_3K};
static constexpr pixeler::ILoRa::AirDataRate LRE22M_MAX_DATA_RATE{pixeler::ILoRa::AIR_DATA_RATE_62_5K};
static constexpr uint8_t LRE22M_MAX_CHANNEL{83u};
static constexpr uint8_t LRE22M_MAX_PACK_LEN{255u};

static constexpr uint32_t FREQ_MIN_HZ{410000000u};
static constexpr uint32_t FREQ_MAX_HZ{493000000u};
static constexpr uint32_t FREQ_BASE_HZ{410125000u};
static constexpr uint32_t FREQ_STEP_HZ{1000000u};
static constexpr uint32_t FREQ_BAND_SPLIT_HZ{455000000u};

static constexpr uint32_t BUSY_TIMEOUT_MS{500u};
static constexpr uint32_t RX_CONTINUOUS_TIMEOUT{0xFFFFFFu};
static constexpr uint32_t TX_TIMEOUT_MARGIN_MS{500u};
static constexpr uint32_t TX_SW_EXTRA_WAIT_MS{200u};
static constexpr uint32_t HW_TIMEOUT_STEPS_PER_MS{64u};  // 1 мс / 15.625 мкс = 64 кроки
static constexpr uint32_t HW_TIMEOUT_MAX_STEPS{0xFFFFFFu};

// Потужність SX1268 -> реальний вихід E22-400M30S: 18->~30, 14->~27, 10->~24, 6->~20 дБм
static constexpr int8_t CHIP_POWER_MIN_DBM{-9};
static constexpr int8_t CHIP_POWER_MAX_DBM{18};
static constexpr int8_t POWER_TABLE_DBM[4]{18, 14, 10, 6};

static constexpr uint8_t OP_SET_SLEEP{0x84u};
static constexpr uint8_t OP_SET_STANDBY{0x80u};
static constexpr uint8_t OP_SET_TX{0x83u};
static constexpr uint8_t OP_SET_RX{0x82u};
static constexpr uint8_t OP_STOP_TIMER_ON_PREAMBLE{0x9Fu};
static constexpr uint8_t OP_SET_FALLBACK_MODE{0x93u};
static constexpr uint8_t OP_CALIBRATE{0x89u};
static constexpr uint8_t OP_CALIBRATE_IMAGE{0x98u};
static constexpr uint8_t OP_SET_PA_CONFIG{0x95u};
static constexpr uint8_t OP_SET_REGULATOR_MODE{0x96u};
static constexpr uint8_t OP_SET_DIO3_TCXO{0x97u};
static constexpr uint8_t OP_SET_DIO2_RF_SWITCH{0x9Du};
static constexpr uint8_t OP_SET_DIO_IRQ_PARAMS{0x08u};
static constexpr uint8_t OP_GET_IRQ_STATUS{0x12u};
static constexpr uint8_t OP_CLEAR_IRQ_STATUS{0x02u};
static constexpr uint8_t OP_SET_RF_FREQUENCY{0x86u};
static constexpr uint8_t OP_SET_PACKET_TYPE{0x8Au};
static constexpr uint8_t OP_SET_TX_PARAMS{0x8Eu};
static constexpr uint8_t OP_SET_MODULATION_PARAMS{0x8Bu};
static constexpr uint8_t OP_SET_PACKET_PARAMS{0x8Cu};
static constexpr uint8_t OP_SET_BUFFER_BASE_ADDR{0x8Fu};
static constexpr uint8_t OP_GET_RX_BUFFER_STATUS{0x13u};
static constexpr uint8_t OP_GET_PACKET_STATUS{0x14u};
static constexpr uint8_t OP_CLEAR_DEVICE_ERRORS{0x07u};
static constexpr uint8_t OP_WRITE_REGISTER{0x0Du};
static constexpr uint8_t OP_READ_REGISTER{0x1Du};
static constexpr uint8_t OP_WRITE_BUFFER{0x0Eu};
static constexpr uint8_t OP_READ_BUFFER{0x1Eu};
static constexpr uint8_t OP_GET_STATUS{0xC0u};

static constexpr uint16_t REG_LORA_SYNC_WORD_MSB{0x0740u};
static constexpr uint16_t REG_TX_MODULATION{0x0889u};
static constexpr uint16_t REG_RX_GAIN{0x08ACu};
static constexpr uint16_t REG_TX_CLAMP_CONFIG{0x08D8u};
static constexpr uint16_t REG_OCP_CONFIG{0x08E7u};

static constexpr uint8_t STDBY_RC{0x00u};
static constexpr uint8_t STDBY_XOSC{0x01u};
static constexpr uint8_t SLEEP_COLD_START{0x00u};
static constexpr uint8_t SLEEP_WARM_START{0x04u};
static constexpr uint8_t FALLBACK_STDBY_XOSC{0x30u};
static constexpr uint8_t REGULATOR_DCDC{0x01u};
static constexpr uint8_t TCXO_VOLTAGE_2_2V{0x03u};
static constexpr uint32_t TCXO_DELAY_5MS{320u};
static constexpr uint8_t CALIBRATE_ALL{0x7Fu};
static constexpr uint8_t PACKET_TYPE_LORA{0x01u};
static constexpr uint8_t PA_RAMP_200US{0x04u};
static constexpr uint8_t RX_GAIN_BOOSTED{0x96u};
static constexpr uint8_t OCP_140MA{0x38u};
static constexpr uint8_t SYNC_WORD_RESET_MSB{0x14u};
static constexpr uint8_t SYNC_WORD_RESET_LSB{0x24u};
static constexpr uint8_t PREAMBLE_SHORT_SF_SYMBOLS{12u};
static constexpr uint8_t PREAMBLE_SYMBOLS{8u};

static constexpr uint16_t IRQ_TX_DONE{0x0001u};
static constexpr uint16_t IRQ_RX_DONE{0x0002u};
static constexpr uint16_t IRQ_HEADER_ERR{0x0020u};
static constexpr uint16_t IRQ_CRC_ERR{0x0040u};
static constexpr uint16_t IRQ_TIMEOUT{0x0200u};
static constexpr uint16_t IRQ_ALL{0x03FFu};
static constexpr uint16_t IRQ_ACTIVE_MASK{IRQ_TX_DONE | IRQ_RX_DONE | IRQ_HEADER_ERR | IRQ_CRC_ERR | IRQ_TIMEOUT};

namespace pixeler
{
  LRE22M::LRE22M(const SpiPinConfig& pins)
      : ILoRa{LRE22M_MIN_DATA_RATE, LRE22M_MAX_DATA_RATE, LRE22M_MAX_PACK_LEN, LRE22M_MAX_CHANNEL},
        _spi_settings{pins.spi_freq_hz, MSBFIRST, SPI_MODE0},
        _pins{pins}
  {
  }

  LRE22M::~LRE22M()
  {
    end();
  }

  void IRAM_ATTR LRE22M::onDio1Isr(void* arg)
  {
    LRE22M* self = static_cast<LRE22M*>(arg);
    self->_dio1_triggered.store(true, std::memory_order_relaxed);
  }

  bool LRE22M::init()
  {
    if (_is_inited)
      return true;

    _io_ok = true;
    if (!_pins.spi || _pins.pin_cs < 0 || _pins.pin_rst < 0 || _pins.pin_busy < 0)
    {
      log_e("Некоректна конфігурація SPI-пінів E22-400M30S");
      return false;
    }

    pinMode(_pins.pin_cs, OUTPUT);
    digitalWrite(_pins.pin_cs, HIGH);

    pinMode(_pins.pin_rst, OUTPUT);
    digitalWrite(_pins.pin_rst, HIGH);

    pinMode(_pins.pin_busy, INPUT);

    if (_pins.pin_dio1 >= 0)
      pinMode(_pins.pin_dio1, INPUT);

    if (_pins.pin_rxen >= 0)
    {
      pinMode(_pins.pin_rxen, OUTPUT);
      digitalWrite(_pins.pin_rxen, LOW);
    }

    if (_pins.pin_txen >= 0)
    {
      pinMode(_pins.pin_txen, OUTPUT);
      digitalWrite(_pins.pin_txen, LOW);
    }

    if (_pins.init_spi_bus)
      _pins.spi->begin(_pins.pin_sck, _pins.pin_miso, _pins.pin_mosi, -1);

    digitalWrite(_pins.pin_rst, LOW);
    delay(2);
    digitalWrite(_pins.pin_rst, HIGH);
    delay(5);

    if (!initRadio())
      return false;

    if (_pins.pin_dio1 >= 0)
    {
      _dio1_triggered.store(false, std::memory_order_relaxed);
      attachInterruptArg(static_cast<uint8_t>(_pins.pin_dio1), onDio1Isr, this, RISING);
    }

    _mode = MODE_SLEEP;
    _is_inited = true;

    if (!applySettings())
    {
      end();
      return false;
    }

    log_i("E22-400M30S (SX1268) успішно ініціалізовано");
    return true;
  }

  bool LRE22M::initRadio()
  {
    if (!waitWhileBusy())
    {
      log_e("E22-400M30S не вийшов зі стану BUSY після скидання");
      return false;
    }

    setStandby(STDBY_RC);

    uint8_t sync_check[2]{};
    readRegister(REG_LORA_SYNC_WORD_MSB, sync_check, sizeof(sync_check));
    if (sync_check[0] != SYNC_WORD_RESET_MSB || sync_check[1] != SYNC_WORD_RESET_LSB)
    {
      log_e("SX1268 не знайдено на шині SPI (SyncWord: 0x%02X%02X)", sync_check[0], sync_check[1]);
      return false;
    }

    const uint8_t reg_mode = REGULATOR_DCDC;
    writeCommand(OP_SET_REGULATOR_MODE, &reg_mode, 1u);

    // E22-400M30S живить внутрішній 32 МГц TCXO від DIO3 напругою 2.2 В
    const uint8_t tcxo_cfg[4]{
        TCXO_VOLTAGE_2_2V,
        static_cast<uint8_t>((TCXO_DELAY_5MS >> 16) & 0xFFu),
        static_cast<uint8_t>((TCXO_DELAY_5MS >> 8) & 0xFFu),
        static_cast<uint8_t>(TCXO_DELAY_5MS & 0xFFu)};
    writeCommand(OP_SET_DIO3_TCXO, tcxo_cfg, sizeof(tcxo_cfg));

    const uint8_t clear_err[2]{0x00u, 0x00u};
    writeCommand(OP_CLEAR_DEVICE_ERRORS, clear_err, sizeof(clear_err));

    const uint8_t cal_param = CALIBRATE_ALL;
    writeCommand(OP_CALIBRATE, &cal_param, 1u);
    if (!waitWhileBusy())
    {
      log_e("Помилка калібрування SX1268");
      return false;
    }

    const uint8_t dio2_en = (_pins.use_dio2_rf_switch && _pins.pin_txen < 0) ? 0x01u : 0x00u;
    writeCommand(OP_SET_DIO2_RF_SWITCH, &dio2_en, 1u);

    const uint8_t pkt_type = PACKET_TYPE_LORA;
    writeCommand(OP_SET_PACKET_TYPE, &pkt_type, 1u);

    const uint8_t buf_addr[2]{0x00u, 0x00u};
    writeCommand(OP_SET_BUFFER_BASE_ADDR, buf_addr, sizeof(buf_addr));

    const uint8_t fallback = FALLBACK_STDBY_XOSC;
    writeCommand(OP_SET_FALLBACK_MODE, &fallback, 1u);

    const uint8_t stop_on_preamble = 0x00u;
    writeCommand(OP_STOP_TIMER_ON_PREAMBLE, &stop_on_preamble, 1u);

    // Errata 15.2: покращення стійкості PA до неузгодження антени
    uint8_t clamp_cfg{0};
    readRegister(REG_TX_CLAMP_CONFIG, &clamp_cfg, 1u);
    clamp_cfg |= 0x1Eu;
    writeRegister(REG_TX_CLAMP_CONFIG, &clamp_cfg, 1u);

    const uint8_t irq_params[8]{
        static_cast<uint8_t>(IRQ_ACTIVE_MASK >> 8),
        static_cast<uint8_t>(IRQ_ACTIVE_MASK & 0xFFu),
        static_cast<uint8_t>(IRQ_ACTIVE_MASK >> 8),
        static_cast<uint8_t>(IRQ_ACTIVE_MASK & 0xFFu),
        0x00u,
        0x00u,
        0x00u,
        0x00u};
    writeCommand(OP_SET_DIO_IRQ_PARAMS, irq_params, sizeof(irq_params));
    clearIrqStatus(IRQ_ALL);

    return _io_ok;
  }

  void LRE22M::end()
  {
    if (!_is_inited)
      return;

    _io_ok = true;
    if (_pins.pin_dio1 >= 0)
      detachInterrupt(static_cast<uint8_t>(_pins.pin_dio1));

    setRfSwitch(false, false);

    if (_mode == MODE_SLEEP)
      wakeUp();

    setStandby(STDBY_RC);
    clearIrqStatus(IRQ_ALL);
    enterSleep(SLEEP_COLD_START);

    _rx_ready = false;
    _rx_ready_len = 0;
    _rx_active = false;
    _dio1_triggered.store(false, std::memory_order_relaxed);
    _mode = MODE_SLEEP;
    _is_inited = false;
  }

  bool LRE22M::applySettings(bool /*save_to_flash*/)
  {
    if (!_is_inited)
    {
      log_e("E22-400M30S не ініціалізовано");
      return false;
    }

    _io_ok = true;
    const Mode prev_mode = _mode;
    if (prev_mode == MODE_SLEEP)
      wakeUp();

    setRfSwitch(false, false);
    setStandby(STDBY_XOSC);
    _rx_active = false;

    if (!_use_custom_rf_params)
      resolvePresetParams();

    const uint32_t freq_hz = resolveFrequencyHz();
    calibrateImage(freq_hz);
    setRfFrequency(freq_hz);
    applyModulationParams();
    applyPacketParams(LRE22M_MAX_PACK_LEN);
    applyTxPower(resolveChipTxPowerDbm());

    const uint8_t sync_bytes[2]{
        static_cast<uint8_t>((_sync_word >> 8) & 0xFFu),
        static_cast<uint8_t>(_sync_word & 0xFFu)};
    writeRegister(REG_LORA_SYNC_WORD_MSB, sync_bytes, sizeof(sync_bytes));

    const uint8_t rx_gain = RX_GAIN_BOOSTED;
    writeRegister(REG_RX_GAIN, &rx_gain, 1u);

    clearIrqStatus(IRQ_ALL);
    _dio1_triggered.store(false, std::memory_order_relaxed);
    _rx_ready = false;
    _rx_ready_len = 0;

    if (!_io_ok)
      return false;

    if (prev_mode == MODE_NORMAL)
      return enterRx();

    enterSleep(SLEEP_WARM_START);
    return _io_ok;
  }

  void LRE22M::setMode(Mode mode)
  {
    if (!_is_inited || (mode == _mode && (mode != MODE_NORMAL || _rx_active || _rx_ready)))
      return;

    _io_ok = true;
    if (mode == MODE_NORMAL)
    {
      if (_mode == MODE_SLEEP)
        wakeUp();

      // Регістр RxGain не зберігається автоматично в теплому сні (SX126x DS, секція 9.6)
      const uint8_t rx_gain = RX_GAIN_BOOSTED;
      writeRegister(REG_RX_GAIN, &rx_gain, 1u);

      if (enterRx())
        _mode = MODE_NORMAL;
    }
    else
    {
      setRfSwitch(false, false);
      setStandby(STDBY_RC);
      _rx_active = false;
      clearIrqStatus(IRQ_ALL);
      _dio1_triggered.store(false, std::memory_order_relaxed);
      _rx_ready = false;
      _rx_ready_len = 0;

      enterSleep(SLEEP_WARM_START);
      if (_io_ok)
        _mode = MODE_SLEEP;
    }
  }

  bool LRE22M::sendPacket(const uint8_t* data, uint8_t len)
  {
    if (!_is_inited || _mode != MODE_NORMAL)
    {
      log_e("E22-400M30S не готовий до передачі");
      return false;
    }

    if (!data || len == 0)
    {
      log_e("Некоректні дані для передачі");
      return false;
    }

    if (_rx_ready || packetAvailable())
    {
      log_e("Спочатку зчитайте прийнятий пакет E22-400M30S");
      return false;
    }
    if (!_io_ok)
      return false;

    _io_ok = true;
    setRfSwitch(false, false);
    setStandby(STDBY_XOSC);
    _rx_active = false;
    if (!_io_ok)
      return false;

    if (capturePacket())
    {
      log_e("Спочатку зчитайте прийнятий пакет E22-400M30S");
      return false;
    }
    if (!_io_ok)
      return false;

    if (len != _configured_payload_len)
      applyPacketParams(len);

    writeBuffer(0x00u, data, len);
    clearIrqStatus(IRQ_ALL);
    _dio1_triggered.store(false, std::memory_order_relaxed);

    setRfSwitch(true, false);
    delay(2);

    const uint32_t tx_timeout_ms = calcTxTimeoutMs(len);
    uint32_t hw_steps = tx_timeout_ms * HW_TIMEOUT_STEPS_PER_MS;
    if (hw_steps > HW_TIMEOUT_MAX_STEPS)
      hw_steps = HW_TIMEOUT_MAX_STEPS;

    const uint8_t tx_timeout[3]{
        static_cast<uint8_t>((hw_steps >> 16) & 0xFFu),
        static_cast<uint8_t>((hw_steps >> 8) & 0xFFu),
        static_cast<uint8_t>(hw_steps & 0xFFu)};
    writeCommand(OP_SET_TX, tx_timeout, sizeof(tx_timeout));

    bool tx_ok = false;
    const uint32_t start_ms = millis();
    const uint32_t sw_limit_ms = tx_timeout_ms + TX_SW_EXTRA_WAIT_MS;

    while (_io_ok && millis() - start_ms < sw_limit_ms)
    {
      if (_pins.pin_dio1 < 0 ||
          _dio1_triggered.exchange(false, std::memory_order_relaxed) ||
          digitalRead(_pins.pin_dio1) == HIGH)
      {
        const uint16_t irq = getIrqStatus();

        if (irq & IRQ_TX_DONE)
        {
          clearIrqStatus(IRQ_TX_DONE);
          tx_ok = true;
          break;
        }

        if (irq & IRQ_TIMEOUT)
        {
          clearIrqStatus(IRQ_TIMEOUT);
          log_e("Апаратний таймаут передачі SX1268");
          break;
        }
      }

      delay(1);
    }

    setRfSwitch(false, false);

    if (!tx_ok)
    {
      setStandby(STDBY_XOSC);
      clearIrqStatus(IRQ_ALL);
      log_e("Не вдалося завершити передачу пакета E22-400M30S");
    }

    _dio1_triggered.store(false, std::memory_order_relaxed);

    if (_configured_payload_len != LRE22M_MAX_PACK_LEN)
      applyPacketParams(LRE22M_MAX_PACK_LEN);

    const bool tx_io_ok = _io_ok;
    _io_ok = true;
    const bool rx_ok = enterRx();
    return tx_ok && tx_io_ok && rx_ok;
  }

  bool LRE22M::packetAvailable()
  {
    if (!_is_inited || _mode != MODE_NORMAL)
      return false;

    if (_rx_ready)
      return true;

    _io_ok = true;
    if (!_rx_active)
    {
      if (!enterRx())
        return false;
    }

    const bool ready = capturePacket();
    if (!ready && !_rx_active && _io_ok)
      enterRx();
    return ready;
  }

  bool LRE22M::capturePacket()
  {
    if (_pins.pin_dio1 >= 0 &&
        !_dio1_triggered.exchange(false, std::memory_order_relaxed) &&
        digitalRead(_pins.pin_dio1) == LOW)
      return false;

    _io_ok = true;
    const uint16_t irq = getIrqStatus();
    if (irq == 0)
      return false;

    clearIrqStatus(irq);

    if (irq & (IRQ_CRC_ERR | IRQ_HEADER_ERR))
      return false;

    if (irq & IRQ_RX_DONE)
    {
      setStandby(STDBY_XOSC);
      _rx_active = false;
      uint8_t rx_status[2]{};
      readCommand(OP_GET_RX_BUFFER_STATUS, rx_status, sizeof(rx_status));

      uint8_t pkt_status[3]{};
      readCommand(OP_GET_PACKET_STATUS, pkt_status, sizeof(pkt_status));

      _last_rssi = static_cast<int16_t>(-static_cast<int16_t>(pkt_status[0]) / 2);
      _last_snr = static_cast<int8_t>(static_cast<int8_t>(pkt_status[1]) / 4);

      _rx_ready_len = rx_status[0];
      _rx_buf_offset = rx_status[1];
      _rx_ready = _rx_ready_len > 0 && _io_ok;
      return _rx_ready;
    }

    return false;
  }

  uint8_t LRE22M::readPacket(uint8_t* out_buff, uint8_t max_len)
  {
    if (!_is_inited || _mode != MODE_NORMAL || !out_buff || max_len == 0)
      return 0;

    if (!_rx_ready && !packetAvailable())
      return 0;

    if (_rx_ready_len > max_len)
    {
      log_e("Прийнятий пакет (%u Б) перевищує буфер (%u Б)", _rx_ready_len, max_len);
      _rx_ready = false;
      _rx_ready_len = 0;
      _io_ok = true;
      enterRx();
      return 0;
    }

    const uint8_t to_read = _rx_ready_len;
    _io_ok = true;
    readBuffer(_rx_buf_offset, out_buff, to_read);
    const bool read_ok = _io_ok;

    _rx_ready = false;
    _rx_ready_len = 0;
    _io_ok = true;
    if (!enterRx() || !read_ok)
      return 0;
    return to_read;
  }

  void LRE22M::flushRx()
  {
    if (!_is_inited || _mode != MODE_NORMAL)
      return;

    _io_ok = true;
    clearIrqStatus(IRQ_ALL);
    _dio1_triggered.store(false, std::memory_order_relaxed);
    if (_rx_ready)
      enterRx();
    _rx_ready = false;
    _rx_ready_len = 0;
  }

  bool LRE22M::isBusy() const
  {
    return digitalRead(_pins.pin_busy) == HIGH;
  }

  int16_t LRE22M::getLastRssi() const
  {
    return _last_rssi;
  }

  int8_t LRE22M::getLastSnr() const
  {
    return _last_snr;
  }

  void LRE22M::setChannel(uint8_t channel)
  {
    ILoRa::setChannel(channel);
    _use_custom_freq = false;
  }

  void LRE22M::setAirDataRate(AirDataRate rate)
  {
    ILoRa::setAirDataRate(rate);
    _use_custom_rf_params = false;
  }

  void LRE22M::setTransmitPower(TransmitPower power)
  {
    ILoRa::setTransmitPower(power);
    _use_custom_power = false;
  }

  void LRE22M::setFrequencyHz(uint32_t freq_hz)
  {
    if (freq_hz < FREQ_MIN_HZ)
      freq_hz = FREQ_MIN_HZ;
    else if (freq_hz > FREQ_MAX_HZ)
      freq_hz = FREQ_MAX_HZ;

    _custom_freq_hz = freq_hz;
    _use_custom_freq = true;
  }

  void LRE22M::setLoRaParams(SpreadingFactor sf, Bandwidth bw, CodingRate cr)
  {
    _sf = sf;
    _bw = bw;
    _cr = cr;
    _use_custom_rf_params = true;
  }

  void LRE22M::setChipTxPowerDbm(int8_t dbm)
  {
    if (dbm < CHIP_POWER_MIN_DBM)
      dbm = CHIP_POWER_MIN_DBM;
    else if (dbm > CHIP_POWER_MAX_DBM)
      dbm = CHIP_POWER_MAX_DBM;

    _custom_tx_power_dbm = dbm;
    _use_custom_power = true;
  }

  void LRE22M::setSyncWord(uint16_t sync_word)
  {
    _sync_word = sync_word;
  }

  void LRE22M::setCrcEnabled(bool enabled)
  {
    _crc_enabled = enabled;
  }

  bool LRE22M::waitWhileBusy() const
  {
    const uint32_t start_ms = millis();
    while (isBusy())
    {
      if (millis() - start_ms >= BUSY_TIMEOUT_MS)
      {
        log_e("Таймаут очікування BUSY SX1268");
        return false;
      }

      delay(1);
    }

    return true;
  }

  void LRE22M::wakeUp()
  {
    _pins.spi->beginTransaction(_spi_settings);
    digitalWrite(_pins.pin_cs, LOW);
    _pins.spi->transfer(OP_GET_STATUS);
    _pins.spi->transfer(0x00u);
    digitalWrite(_pins.pin_cs, HIGH);
    _pins.spi->endTransaction();

    if (!waitWhileBusy())
      _io_ok = false;
  }

  void LRE22M::enterSleep(uint8_t sleep_cfg)
  {
    writeCommand(OP_SET_SLEEP, &sleep_cfg, 1u);
    delay(1);
  }

  void LRE22M::setRfSwitch(bool tx_en, bool rx_en) const
  {
    if (!tx_en && _pins.pin_txen >= 0)
      digitalWrite(_pins.pin_txen, LOW);

    if (!rx_en && _pins.pin_rxen >= 0)
      digitalWrite(_pins.pin_rxen, LOW);

    if (tx_en && rx_en)
      return;

    if (tx_en && _pins.pin_txen >= 0)
      digitalWrite(_pins.pin_txen, HIGH);

    if (rx_en && _pins.pin_rxen >= 0)
      digitalWrite(_pins.pin_rxen, HIGH);
  }

  bool LRE22M::enterRx()
  {
    if (_configured_payload_len != LRE22M_MAX_PACK_LEN)
      applyPacketParams(LRE22M_MAX_PACK_LEN);

    setRfSwitch(false, true);

    const uint8_t rx_timeout[3]{
        static_cast<uint8_t>((RX_CONTINUOUS_TIMEOUT >> 16) & 0xFFu),
        static_cast<uint8_t>((RX_CONTINUOUS_TIMEOUT >> 8) & 0xFFu),
        static_cast<uint8_t>(RX_CONTINUOUS_TIMEOUT & 0xFFu)};
    writeCommand(OP_SET_RX, rx_timeout, sizeof(rx_timeout));
    if (_io_ok && !waitWhileBusy())
      _io_ok = false;
    _rx_active = _io_ok;
    return _io_ok;
  }

  void LRE22M::writeCommand(uint8_t opcode, const uint8_t* params, uint8_t len)
  {
    if (!_io_ok)
      return;
    if (!waitWhileBusy())
    {
      _io_ok = false;
      return;
    }

    _pins.spi->beginTransaction(_spi_settings);
    digitalWrite(_pins.pin_cs, LOW);
    _pins.spi->transfer(opcode);

    for (uint8_t i{0}; i < len; ++i)
      _pins.spi->transfer(params[i]);

    digitalWrite(_pins.pin_cs, HIGH);
    _pins.spi->endTransaction();
  }

  void LRE22M::readCommand(uint8_t opcode, uint8_t* out_data, uint8_t len)
  {
    if (!_io_ok)
      return;
    if (!waitWhileBusy())
    {
      _io_ok = false;
      return;
    }

    _pins.spi->beginTransaction(_spi_settings);
    digitalWrite(_pins.pin_cs, LOW);
    _pins.spi->transfer(opcode);
    _pins.spi->transfer(0x00u);

    for (uint8_t i{0}; i < len; ++i)
      out_data[i] = _pins.spi->transfer(0x00u);

    digitalWrite(_pins.pin_cs, HIGH);
    _pins.spi->endTransaction();
  }

  void LRE22M::writeRegister(uint16_t addr, const uint8_t* data, uint8_t len)
  {
    if (!_io_ok)
      return;
    if (!waitWhileBusy())
    {
      _io_ok = false;
      return;
    }

    _pins.spi->beginTransaction(_spi_settings);
    digitalWrite(_pins.pin_cs, LOW);
    _pins.spi->transfer(OP_WRITE_REGISTER);
    _pins.spi->transfer(static_cast<uint8_t>(addr >> 8));
    _pins.spi->transfer(static_cast<uint8_t>(addr & 0xFFu));

    for (uint8_t i{0}; i < len; ++i)
      _pins.spi->transfer(data[i]);

    digitalWrite(_pins.pin_cs, HIGH);
    _pins.spi->endTransaction();
  }

  void LRE22M::readRegister(uint16_t addr, uint8_t* out_data, uint8_t len)
  {
    if (!_io_ok)
      return;
    if (!waitWhileBusy())
    {
      _io_ok = false;
      return;
    }

    _pins.spi->beginTransaction(_spi_settings);
    digitalWrite(_pins.pin_cs, LOW);
    _pins.spi->transfer(OP_READ_REGISTER);
    _pins.spi->transfer(static_cast<uint8_t>(addr >> 8));
    _pins.spi->transfer(static_cast<uint8_t>(addr & 0xFFu));
    _pins.spi->transfer(0x00u);

    for (uint8_t i{0}; i < len; ++i)
      out_data[i] = _pins.spi->transfer(0x00u);

    digitalWrite(_pins.pin_cs, HIGH);
    _pins.spi->endTransaction();
  }

  void LRE22M::writeBuffer(uint8_t offset, const uint8_t* data, uint8_t len)
  {
    if (!_io_ok)
      return;
    if (!waitWhileBusy())
    {
      _io_ok = false;
      return;
    }

    _pins.spi->beginTransaction(_spi_settings);
    digitalWrite(_pins.pin_cs, LOW);
    _pins.spi->transfer(OP_WRITE_BUFFER);
    _pins.spi->transfer(offset);

    for (uint8_t i{0}; i < len; ++i)
      _pins.spi->transfer(data[i]);

    digitalWrite(_pins.pin_cs, HIGH);
    _pins.spi->endTransaction();
  }

  void LRE22M::readBuffer(uint8_t offset, uint8_t* out_data, uint8_t len)
  {
    if (!_io_ok)
      return;
    if (!waitWhileBusy())
    {
      _io_ok = false;
      return;
    }

    _pins.spi->beginTransaction(_spi_settings);
    digitalWrite(_pins.pin_cs, LOW);
    _pins.spi->transfer(OP_READ_BUFFER);
    _pins.spi->transfer(offset);
    _pins.spi->transfer(0x00u);

    for (uint8_t i{0}; i < len; ++i)
      out_data[i] = _pins.spi->transfer(0x00u);

    digitalWrite(_pins.pin_cs, HIGH);
    _pins.spi->endTransaction();
  }

  void LRE22M::setStandby(uint8_t stdby_cfg)
  {
    writeCommand(OP_SET_STANDBY, &stdby_cfg, 1u);
  }

  void LRE22M::setRfFrequency(uint32_t freq_hz)
  {
    // Точний 32-бітний розрахунок rf_freq = freq_hz * 2^25 / 32000000 = freq_hz * 16384 / 15625
    const uint32_t q = freq_hz / 15625u;
    const uint32_t r = freq_hz % 15625u;
    const uint32_t rf_freq = (q << 14) + (((r << 14) + 7812u) / 15625u);

    const uint8_t params[4]{
        static_cast<uint8_t>((rf_freq >> 24) & 0xFFu),
        static_cast<uint8_t>((rf_freq >> 16) & 0xFFu),
        static_cast<uint8_t>((rf_freq >> 8) & 0xFFu),
        static_cast<uint8_t>(rf_freq & 0xFFu)};
    writeCommand(OP_SET_RF_FREQUENCY, params, sizeof(params));
  }

  void LRE22M::calibrateImage(uint32_t freq_hz)
  {
    // 430-440 МГц: 0x6B, 0x6F; 470-510 МГц: 0x75, 0x81 (Semtech DS Table 9-2)
    const uint8_t params[2]{
        (freq_hz < FREQ_BAND_SPLIT_HZ) ? uint8_t{0x6Bu} : uint8_t{0x75u},
        (freq_hz < FREQ_BAND_SPLIT_HZ) ? uint8_t{0x6Fu} : uint8_t{0x81u}};
    writeCommand(OP_CALIBRATE_IMAGE, params, sizeof(params));
    if (_io_ok && !waitWhileBusy())
      _io_ok = false;
  }

  void LRE22M::applyModulationParams()
  {
    const uint8_t params[4]{
        static_cast<uint8_t>(_sf),
        static_cast<uint8_t>(_bw),
        static_cast<uint8_t>(_cr),
        needsLdro() ? uint8_t{0x01u} : uint8_t{0x00u}};
    writeCommand(OP_SET_MODULATION_PARAMS, params, sizeof(params));

    // Errata 15.1: якість модуляції для BW 500 кГц (біт 2 регістра 0x0889)
    uint8_t tx_mod{0};
    readRegister(REG_TX_MODULATION, &tx_mod, 1u);
    if (_bw == BW_500K)
      tx_mod &= static_cast<uint8_t>(~0x04u);
    else
      tx_mod |= 0x04u;

    writeRegister(REG_TX_MODULATION, &tx_mod, 1u);
  }

  void LRE22M::applyPacketParams(uint8_t payload_len)
  {
    const uint16_t preamble_len = (_sf <= SF_6) ? PREAMBLE_SHORT_SF_SYMBOLS : PREAMBLE_SYMBOLS;

    const uint8_t params[6]{
        static_cast<uint8_t>(preamble_len >> 8),
        static_cast<uint8_t>(preamble_len & 0xFFu),
        0x00u,
        payload_len,
        _crc_enabled ? uint8_t{0x01u} : uint8_t{0x00u},
        0x00u};
    writeCommand(OP_SET_PACKET_PARAMS, params, sizeof(params));
    if (_io_ok)
      _configured_payload_len = payload_len;
  }

  void LRE22M::applyTxPower(int8_t chip_dbm)
  {
    const uint8_t pa_cfg[4]{0x04u, 0x07u, 0x00u, 0x01u};
    writeCommand(OP_SET_PA_CONFIG, pa_cfg, sizeof(pa_cfg));

    // SetPaConfig автоматично перезаписує OCP, тому фіксуємо 140 мА одразу після нього
    const uint8_t ocp = OCP_140MA;
    writeRegister(REG_OCP_CONFIG, &ocp, 1u);

    const uint8_t tx_params[2]{static_cast<uint8_t>(chip_dbm), PA_RAMP_200US};
    writeCommand(OP_SET_TX_PARAMS, tx_params, sizeof(tx_params));
  }

  uint16_t LRE22M::getIrqStatus()
  {
    uint8_t irq_bytes[2]{};
    readCommand(OP_GET_IRQ_STATUS, irq_bytes, sizeof(irq_bytes));
    return static_cast<uint16_t>((static_cast<uint16_t>(irq_bytes[0]) << 8) | irq_bytes[1]);
  }

  void LRE22M::clearIrqStatus(uint16_t mask)
  {
    const uint8_t params[2]{
        static_cast<uint8_t>(mask >> 8),
        static_cast<uint8_t>(mask & 0xFFu)};
    writeCommand(OP_CLEAR_IRQ_STATUS, params, sizeof(params));
  }

  void LRE22M::resolvePresetParams()
  {
    _cr = CR_4_5;

    switch (_air_data_rate)
    {
      case AIR_DATA_RATE_0_3K:
        _sf = SF_12;
        _bw = BW_125K;
        break;

      case AIR_DATA_RATE_1_2K:
        _sf = SF_10;
        _bw = BW_125K;
        break;

      case AIR_DATA_RATE_2_4K:
        _sf = SF_8;
        _bw = BW_125K;
        break;

      case AIR_DATA_RATE_4_8K:
        _sf = SF_7;
        _bw = BW_125K;
        break;

      case AIR_DATA_RATE_9_6K:
        _sf = SF_7;
        _bw = BW_250K;
        break;

      case AIR_DATA_RATE_19_2K:
        _sf = SF_7;
        _bw = BW_500K;
        break;

      case AIR_DATA_RATE_38_4K:
        _sf = SF_6;
        _bw = BW_500K;
        break;

      case AIR_DATA_RATE_62_5K:
        _sf = SF_5;
        _bw = BW_500K;
        break;
    }
  }

  uint32_t LRE22M::resolveFrequencyHz() const
  {
    if (_use_custom_freq)
      return _custom_freq_hz;

    return FREQ_BASE_HZ + static_cast<uint32_t>(_channel) * FREQ_STEP_HZ;
  }

  int8_t LRE22M::resolveChipTxPowerDbm() const
  {
    if (_use_custom_power)
      return _custom_tx_power_dbm;

    return POWER_TABLE_DBM[static_cast<uint8_t>(_transmit_power)];
  }

  bool LRE22M::needsLdro() const
  {
    if (_bw == BW_31_25K && _sf >= SF_9)
      return true;
    else if (_bw == BW_62_5K && _sf >= SF_10)
      return true;
    else if (_bw == BW_125K && _sf >= SF_11)
      return true;
    else if (_bw == BW_250K && _sf == SF_12)
      return true;

    return false;
  }

  uint32_t LRE22M::calcTxTimeoutMs(uint8_t payload_len) const
  {
    uint32_t bw_us_mult{8u};
    switch (_bw)
    {
      case BW_31_25K:
        bw_us_mult = 32u;
        break;
      case BW_62_5K:
        bw_us_mult = 16u;
        break;
      case BW_125K:
        bw_us_mult = 8u;
        break;
      case BW_250K:
        bw_us_mult = 4u;
        break;
      case BW_500K:
        bw_us_mult = 2u;
        break;
    }

    const uint32_t sf_val = static_cast<uint32_t>(_sf);
    const uint32_t sym_us = (1u << sf_val) * bw_us_mult;
    const uint32_t preamble_syms = ((_sf <= SF_6) ? PREAMBLE_SHORT_SF_SYMBOLS : PREAMBLE_SYMBOLS) + 5u;
    const uint32_t bits_per_block = 4u * (sf_val - (needsLdro() ? 2u : 0u));
    const uint32_t payload_bits = 8u * static_cast<uint32_t>(payload_len) + 44u;
    const uint32_t blocks = (payload_bits + bits_per_block - 1u) / bits_per_block;
    const uint32_t payload_syms = 8u + blocks * (4u + static_cast<uint32_t>(_cr));

    const uint32_t toa_ms = ((preamble_syms + payload_syms) * sym_us) / 1000u + 1u;
    return toa_ms * 2u + TX_TIMEOUT_MARGIN_MS;
  }
}  // namespace pixeler
