#include "WtModuleLink.h"

#include <cstdio>
#include <cstring>

#include "bus/I2C_BusGuard.h"
#include "manager/FileManager.h"
#include "manager/SettingsManager.h"

static constexpr char STR_I2C_CFG_KEY[] = "lora_wt_i2c";
static constexpr uint32_t PING_INTERVAL_MS{1500u};
static constexpr uint32_t RECONNECT_PING_INTERVAL_MS{1000u};
static constexpr uint32_t DISCONNECT_TIMEOUT_MS{4500u};
static constexpr uint32_t CFG_RETRY_INTERVAL_MS{2000u};
static constexpr uint32_t RX_INDICATOR_HOLD_MS{500u};
static constexpr uint8_t MAX_FRAMES_PER_POLL{6u};
static constexpr uint8_t DISCONNECT_NACK_THRESHOLD{2u};

using namespace pixeler;
using namespace lora_wt;

WtModuleLink::~WtModuleLink()
{
  end();
}

void WtModuleLink::loadI2cConfig(WtI2cConfig& out_cfg)
{
  const String saved = SettingsManager::get(STR_I2C_CFG_KEY);
  unsigned port, sda, scl, int_pin;
  char tail;

  if (sscanf(saved.c_str(), "%1u,%2u,%2u,%2u%c", &port, &sda, &scl, &int_pin, &tail) != 4)
    return;

  if (port > 1u || sda == scl || sda == int_pin || scl == int_pin ||
      !digitalPinIsValid(sda) || !digitalPinIsValid(scl) || !digitalPinIsValid(int_pin))
    return;

  out_cfg.port = static_cast<uint8_t>(port);
  out_cfg.sda = static_cast<uint8_t>(sda);
  out_cfg.scl = static_cast<uint8_t>(scl);
  out_cfg.int_pin = static_cast<uint8_t>(int_pin);
}

bool WtModuleLink::saveI2cConfig(const WtI2cConfig& cfg)
{
  if (!_fs.isMounted())
    return false;

  char buf[32];
  snprintf(buf, sizeof(buf), "%u,%u,%u,%u", cfg.port, cfg.sda, cfg.scl, cfg.int_pin);
  return SettingsManager::set(STR_I2C_CFG_KEY, String(buf));
}

bool WtModuleLink::begin(const WtI2cConfig& cfg)
{
  end();
  _cfg = cfg;

  if (!digitalPinIsValid(_cfg.int_pin))
  {
    log_e("Некоректний пін INT: %u", _cfg.int_pin);
    return false;
  }

  pinMode(_cfg.int_pin, INPUT_PULLDOWN);

  _i2c = I2C_Bus::getBus(_cfg.port);
  if (!_i2c)
    return false;

  if (!_i2c->ensureBufferSize(WT_I2C_BUFFER_SIZE))
  {
    log_e("Не вдалося налаштувати розмір буфера I2C Master");
    _i2c = nullptr;
    return false;
  }

  if (!_i2c->begin(static_cast<int8_t>(_cfg.sda), static_cast<int8_t>(_cfg.scl), WT_I2C_FREQ_HZ))
  {
    _i2c = nullptr;
    return false;
  }

  _bus_ready = true;
  _status = WtModuleStatus{};
  _i2c_err_streak = 0u;
  _cfg_permanent_err = false;
  _last_exchange_ms = 0u;
  _last_ping_ms = 0u;
  _last_cfg_attempt_ms = 0u;

  sendSimpleCmd(CMD_PING);
  _last_ping_ms = millis();
  return true;
}

void WtModuleLink::end()
{
  if (!_bus_ready || !_i2c)
    return;

  const I2C_BusGuard lock(*_i2c, pdMS_TO_TICKS(I2C_AWAIT_TIME_MS));
  if (lock)
    _i2c->end();
  else
    log_e("Шина I2C зайнята при закритті WtModuleLink");

  _i2c = nullptr;
  _bus_ready = false;
  _status = WtModuleStatus{};
}

void WtModuleLink::setAudioHandler(AudioHandler handler)
{
  _audio_handler = handler;
}

void WtModuleLink::setActiveProfile(const WtProfile& profile)
{
  _active_profile = profile;
  _active_profile_hash = profile.calcConfigHash();
  _has_active_profile = true;
  _cfg_sync_needed = true;
  _cfg_permanent_err = false;
  _last_cfg_attempt_ms = 0u;
}

void WtModuleLink::clearActiveProfile()
{
  _has_active_profile = false;
  _active_profile_hash = 0u;
  _cfg_sync_needed = false;
  _cfg_permanent_err = false;
  _last_cfg_attempt_ms = 0u;

  if (_bus_ready && _status.connected)
  {
    _last_cfg_attempt_ms = millis();
    sendSimpleCmd(CMD_CLEAR_CONFIG);
  }
}

void WtModuleLink::forceSync()
{
  if (!_bus_ready || !_i2c)
    return;

  _cfg_permanent_err = false;
  if (_has_active_profile)
    _cfg_sync_needed = true;

  _last_ping_ms = millis();
  sendSimpleCmd(CMD_PING);
}

bool WtModuleLink::poll(bool* out_read_frame)
{
  if (out_read_frame)
    *out_read_frame = false;

  if (!_bus_ready || !_i2c)
    return false;

  bool status_changed{false};
  bool read_any{false};
  const uint32_t now_ms = millis();

  // Читаємо всі готові фрейми, поки пін INT у високому стані
  for (uint8_t i{0u}; i < MAX_FRAMES_PER_POLL; ++i)
  {
    if (digitalRead(_cfg.int_pin) != HIGH)
      break;

    if (!readOneFrame())
      break;

    read_any = true;
    status_changed = true;
  }

  if (out_read_frame)
    *out_read_frame = read_any;

  // Скидаємо індикатор RX, якщо прийом припинився
  if (_status.rx_active && (now_ms - _last_audio_ms) >= RX_INDICATOR_HOLD_MS)
  {
    _status.rx_active = false;
    status_changed = true;
  }

  // Періодичний пінг (при відсутності зв'язку частіше для швидшого перепідключення)
  const uint32_t ping_period = _status.connected ? PING_INTERVAL_MS : RECONNECT_PING_INTERVAL_MS;
  const bool need_ping = (now_ms - _last_ping_ms >= ping_period) &&
      (!_status.connected || (now_ms - _last_exchange_ms >= PING_INTERVAL_MS));
  if (need_ping)
  {
    _last_ping_ms = now_ms;
    if (sendSimpleCmd(CMD_PING))
    {
      _i2c_err_streak = 0u;
    }
    else if (_i2c_err_streak < 255u)
    {
      ++_i2c_err_streak;
    }
  }

  // Перевірка втрати зв'язку з модулем (за таймаутом або за серією NACK по I2C)
  const bool lost_by_timeout = _status.connected && (now_ms - _last_exchange_ms) >= DISCONNECT_TIMEOUT_MS;
  const bool lost_by_nack = _status.connected && _i2c_err_streak >= DISCONNECT_NACK_THRESHOLD;
  if (lost_by_timeout || lost_by_nack)
  {
    _status.connected = false;
    _status.tx_active = false;
    _status.rx_active = false;
    _status.remote_configured = false;
    _status.remote_config_hash = 0u;
    _cfg_permanent_err = false;
    if (_has_active_profile)
      _cfg_sync_needed = true;
    status_changed = true;
  }

  // Автоматичне скидання конфігурації на модулі, якщо активного профілю вже немає
  if (_status.connected && !_has_active_profile && _status.remote_configured &&
      (now_ms - _last_cfg_attempt_ms >= CFG_RETRY_INTERVAL_MS))
  {
    _last_cfg_attempt_ms = now_ms;
    if (!sendSimpleCmd(CMD_CLEAR_CONFIG) && _i2c_err_streak < 255u)
      ++_i2c_err_streak;
  }

  // Автоматичне надсилання конфігурації після підключення або зміни профілю
  const bool hash_mismatch = _has_active_profile &&
      (!_status.remote_configured || _status.remote_config_hash != _active_profile_hash);
  const bool retry_ready = _cfg_sync_needed || (now_ms - _last_cfg_attempt_ms >= CFG_RETRY_INTERVAL_MS);

  if (_status.connected && _has_active_profile && !_cfg_permanent_err &&
      (_cfg_sync_needed || hash_mismatch) && retry_ready)
  {
    _cfg_sync_needed = false;
    _last_cfg_attempt_ms = now_ms;
    if (!sendConfigNow() && _i2c_err_streak < 255u)
      ++_i2c_err_streak;
  }

  return status_changed;
}

const WtModuleStatus& WtModuleLink::getStatus() const
{
  return _status;
}

bool WtModuleLink::isBusReady() const
{
  return _bus_ready;
}

const char* WtModuleLink::loraTypeToStr(LoraHardwareType type)
{
  switch (type)
  {
    case LORA_HW_E22M:
      return "E22-400M30S";
    case LORA_HW_E220T:
      return "E220-400T";
    case LORA_HW_E32:
      return "E32-433T";
    default:
      return "Невідомий";
  }
}

bool WtModuleLink::sendSimpleCmd(MasterCmd cmd)
{
  if (!_bus_ready || !_i2c)
    return false;

  I2cSimpleCmd pkt{};
  pkt.cmd = static_cast<uint8_t>(cmd);
  pkt.crc8 = calcCrc8(&pkt.cmd, 1u);
  return _i2c->write(WT_I2C_ADDR, &pkt, sizeof(pkt));
}

bool WtModuleLink::sendConfigNow()
{
  if (!_bus_ready || !_i2c || !_has_active_profile)
    return false;

  I2cConfigCmd pkt{};
  pkt.cmd = CMD_SET_CONFIG;
  pkt.channel = _active_profile.channel;
  pkt.air_data_rate = _active_profile.air_data_rate;
  pkt.tx_power = _active_profile.tx_power;
  pkt.codec_mode = static_cast<uint8_t>(_active_profile.codec_mode);
  pkt.encrypted = _active_profile.encrypted ? 1u : 0u;
  if (_active_profile.encrypted)
    std::memcpy(pkt.key, _active_profile.key, WT_AES_KEY_SIZE);
  pkt.config_hash = _active_profile_hash;
  pkt.crc8 = calcCrc8(reinterpret_cast<const uint8_t*>(&pkt), sizeof(pkt) - 1u);

  return _i2c->write(WT_I2C_ADDR, &pkt, sizeof(pkt));
}

bool WtModuleLink::readOneFrame()
{
  I2cSlaveFrame frame{};
  if (!_i2c->read(WT_I2C_ADDR, &frame, sizeof(frame)))
    return false;

  const uint8_t expected_crc = calcCrc8(reinterpret_cast<const uint8_t*>(&frame),
                                        sizeof(frame) - 1u);
  if (expected_crc != frame.crc8)
    return false;

  return handleFrame(frame);
}

bool WtModuleLink::handleFrame(const I2cSlaveFrame& frame)
{
  if (frame.msg_type == MSG_NONE)
    return false;

  _last_exchange_ms = millis();
  _i2c_err_streak = 0u;
  _status.connected = true;

  switch (frame.msg_type)
  {
    case MSG_PONG:
      if (frame.payload_len >= sizeof(PongPayload))
      {
        PongPayload pong{};
        std::memcpy(&pong, frame.payload, sizeof(pong));
        _status.lora_type = static_cast<LoraHardwareType>(pong.lora_type);
        _status.max_channel = pong.max_channel;
        _status.min_air_rate = pong.min_air_rate;
        _status.max_air_rate = pong.max_air_rate;
        _status.lora_hw_ok = (pong.status_flags & STATUS_LORA_OK) != 0u;
        _status.remote_configured = (pong.status_flags & STATUS_CONFIGURED) != 0u;
        _status.tx_active = (pong.status_flags & STATUS_TX_ACTIVE) != 0u;
        _status.mic_ok = (pong.status_flags & STATUS_MIC_OK) != 0u;
        _status.last_rssi = pong.last_rssi;
        _status.last_snr = pong.last_snr;
        _status.remote_config_hash = pong.active_config_hash;
      }
      return true;

    case MSG_CONFIG_RESULT:
      if (frame.payload_len >= sizeof(ConfigResultPayload))
      {
        ConfigResultPayload res{};
        std::memcpy(&res, frame.payload, sizeof(res));
        _status.last_cfg_result = static_cast<ConfigResultCode>(res.result_code);
        _status.remote_configured = (res.result_code == CFG_OK && res.applied_config_hash != 0u);
        _status.remote_config_hash = res.applied_config_hash;
        if (res.result_code == CFG_OK)
        {
          _status.lora_hw_ok = true;
          _cfg_permanent_err = false;
        }
        else if (res.result_code == CFG_ERR_LORA_HW)
        {
          _status.lora_hw_ok = false;
          _cfg_permanent_err = true;
        }
        else if (res.result_code == CFG_ERR_INVALID_PARAM || res.result_code == CFG_ERR_CODEC)
        {
          _cfg_permanent_err = true;
        }
      }
      return true;

    case MSG_RX_AUDIO:
      if (frame.payload_len > 5u)
      {
        RxAudioPayload rx{};
        const uint8_t copy_len = (frame.payload_len <= sizeof(rx))
            ? frame.payload_len
            : static_cast<uint8_t>(sizeof(rx));
        std::memcpy(&rx, frame.payload, copy_len);

        _status.last_rssi = rx.rssi;
        _status.last_snr = rx.snr;
        _status.rx_active = true;
        _last_audio_ms = millis();

        const uint8_t audio_len = static_cast<uint8_t>(copy_len - 5u);
        if (_audio_handler && rx.codec_mode < CODEC_MODE_COUNT)
          _audio_handler(static_cast<CodecMode>(rx.codec_mode), rx.frames_data, audio_len);
      }
      return true;

    case MSG_TX_STATE:
      if (frame.payload_len >= sizeof(TxStatePayload))
      {
        TxStatePayload st{};
        std::memcpy(&st, frame.payload, sizeof(st));
        _status.tx_active = (st.is_tx_active != 0u);
      }
      return true;

    default:
      return false;
  }
}
