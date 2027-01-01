#include "MainContext.h"

#include <Arduino.h>

#include <cstring>

#include "bus/I2S_In_Bus.h"
#include "config/i2c_config.h"
#include "config/lora_wt_config.h"
#include "lib/aes256/aes256.h"
#include "lora/LoRaAdapterFactory.h"

static constexpr uint32_t AUDIO_SAMPLE_RATE_16K{16000u};
static constexpr float TX_HPF_CUTOFF_HZ{280.0f};
static constexpr float TX_LPF_CUTOFF_HZ{3400.0f};
static constexpr float TX_AGC_TARGET_DB{-7.0f};
static constexpr float TX_AGC_ATTACK{0.15f};
static constexpr float TX_AGC_RELEASE{0.05f};
static constexpr uint32_t PTT_DEBOUNCE_MS{30u};
static constexpr uint8_t I2C_BUS_NUM{0u};

using namespace pixeler;
using namespace lora_wt;

MainContext::MainContext() : _agc{TX_AGC_TARGET_DB, TX_AGC_ATTACK, TX_AGC_RELEASE}
{
  setCpuFrequency(FREQ_MAX);

  _hpf.init(TX_HPF_CUTOFF_HZ, AUDIO_SAMPLE_RATE_16K);
  _lpf.init(TX_LPF_CUTOFF_HZ, AUDIO_SAMPLE_RATE_16K);

  if (PIN_WT_PTT_BTN >= 0 && digitalPinIsValid(PIN_WT_PTT_BTN))
    pinMode(PIN_WT_PTT_BTN, (WT_PTT_ACTIVE_LEVEL == LOW) ? INPUT_PULLUP : INPUT_PULLDOWN);

  _lora = LoRaAdapterFactory::create();
  if (_lora)
    _lora_hw_ok = _lora->init();

  _mic_ok = _i2s_in.init(AUDIO_SAMPLE_RATE_16K, false);
  if (_mic_ok)
    _i2s_in.disable();

  if (!_i2c_link.begin(I2C_BUS_NUM, PIN_I2C_SDA, PIN_I2C_SCL, PIN_I2C_INT, WT_I2C_ADDR))
    log_e("Помилка ініціалізації I2C Slave");
}

MainContext::~MainContext()
{
  _i2c_link.end();
  destroyCodec();

  if (_mic_ok)
    _i2s_in.deinit();

  if (_lora)
  {
    _lora->end();
    delete _lora;
    _lora = nullptr;
  }
}

bool MainContext::loop()
{
  processCommands();

  if (_is_configured && _lora_hw_ok)
  {
    updatePttState();

    if (_is_tx_active)
      processTxStep();
    else
      processRxStep();
  }
  else
  {
    delay(2);
  }

  return true;
}

void MainContext::update()
{
}

void MainContext::processCommands()
{
  I2cSlaveLink::IncomingCommand cmd{};
  while (_i2c_link.popCommand(cmd))
  {
    if (cmd.len < sizeof(I2cSimpleCmd))
      continue;

    const uint8_t cmd_id = cmd.data[0];
    if (cmd_id == CMD_PING && cmd.len == sizeof(I2cSimpleCmd))
    {
      sendPong();
    }
    else if (cmd_id == CMD_CLEAR_CONFIG && cmd.len == sizeof(I2cSimpleCmd))
    {
      handleClearConfig();
    }
    else if (cmd_id == CMD_SET_CONFIG && cmd.len == sizeof(I2cConfigCmd))
    {
      I2cConfigCmd cfg{};
      std::memcpy(&cfg, cmd.data, sizeof(cfg));
      handleSetConfig(cfg);
    }
  }
}

void MainContext::sendPong()
{
  PongPayload pong{};
  if (_lora)
  {
    pong.lora_type = static_cast<uint8_t>(_lora->getHardwareType());
    pong.max_channel = _lora->getMaxChannel();
    pong.min_air_rate = _lora->getMinAirRate();
    pong.max_air_rate = _lora->getMaxAirRate();
    pong.last_rssi = _lora->getLastRssi();
    pong.last_snr = _lora->getLastSnr();
  }

  uint8_t flags{0u};
  if (_lora_hw_ok)
    flags |= STATUS_LORA_OK;
  if (_is_configured)
    flags |= STATUS_CONFIGURED;
  if (_is_tx_active)
    flags |= STATUS_TX_ACTIVE;
  if (_mic_ok)
    flags |= STATUS_MIC_OK;

  pong.status_flags = flags;
  pong.active_config_hash = _active_config_hash;

  I2cSlaveFrame frame{};
  frame.msg_type = MSG_PONG;
  frame.payload_len = sizeof(pong);
  std::memcpy(frame.payload, &pong, sizeof(pong));
  _i2c_link.pushFrame(frame);
}

void MainContext::handleSetConfig(const I2cConfigCmd& cmd)
{
  if (_is_tx_active)
  {
    _is_tx_active = false;
    if (_mic_ok)
      _i2s_in.disable();
    sendTxState(false);
  }

  if (cmd.codec_mode >= CODEC_MODE_COUNT ||
      cmd.air_data_rate > static_cast<uint8_t>(ILoRa::AIR_DATA_RATE_62_5K) ||
      cmd.tx_power > static_cast<uint8_t>(ILoRa::TR_POWER_LOW))
  {
    sendConfigResult(CFG_ERR_INVALID_PARAM, 0u);
    return;
  }

  if (!_lora)
  {
    sendConfigResult(CFG_ERR_LORA_HW, 0u);
    return;
  }

  if (!_lora_hw_ok)
    _lora_hw_ok = _lora->init();

  if (!_lora_hw_ok)
  {
    sendConfigResult(CFG_ERR_LORA_HW, 0u);
    return;
  }

  if (!_lora->applyRadioConfig(cmd.channel,
                               static_cast<ILoRa::AirDataRate>(cmd.air_data_rate),
                               static_cast<ILoRa::TransmitPower>(cmd.tx_power)))
  {
    _is_configured = false;
    _active_config_hash = 0u;
    sendConfigResult(CFG_ERR_LORA_APPLY, 0u);
    return;
  }

  const CodecMode new_mode = static_cast<CodecMode>(cmd.codec_mode);
  if (!_codec2 || _codec_mode != new_mode)
  {
    destroyCodec();
    _codec2 = codec2_create(toLibCodec2Mode(new_mode));
    if (!_codec2)
    {
      _is_configured = false;
      _active_config_hash = 0u;
      _lora->setActive(false);
      sendConfigResult(CFG_ERR_CODEC, 0u);
      return;
    }

    _codec_mode = new_mode;
    _codec_samples_8k = static_cast<uint16_t>(codec2_samples_per_frame(_codec2));
    _codec_frame_bytes = getCodecFrameBytes(new_mode);
    _frames_per_packet = getFramesPerPacket(new_mode);
  }

  _encrypted = (cmd.encrypted != 0u);
  if (_encrypted)
  {
    std::memcpy(_aes_key, cmd.key, WT_AES_KEY_SIZE);
    _key_id = calcKeyId(_aes_key);
  }
  else
  {
    std::memset(_aes_key, 0, WT_AES_KEY_SIZE);
    _key_id = WT_OPEN_KEY_ID;
  }

  _active_config_hash = cmd.config_hash;
  _tx_frames_collected = 0u;
  _is_configured = true;
  _lora->flushRx();

  sendConfigResult(CFG_OK, _active_config_hash);
}

void MainContext::handleClearConfig()
{
  if (_is_tx_active)
  {
    _is_tx_active = false;
    if (_mic_ok)
      _i2s_in.disable();
    sendTxState(false);
  }

  _is_configured = false;
  _active_config_hash = 0u;
  _tx_frames_collected = 0u;
  std::memset(_aes_key, 0, WT_AES_KEY_SIZE);
  _key_id = WT_OPEN_KEY_ID;

  if (_lora && _lora_hw_ok)
    _lora->setActive(false);

  destroyCodec();
  sendConfigResult(CFG_OK, 0u);
}

void MainContext::sendConfigResult(ConfigResultCode code, uint32_t applied_hash)
{
  ConfigResultPayload res{};
  res.result_code = static_cast<uint8_t>(code);
  res.applied_config_hash = applied_hash;

  I2cSlaveFrame frame{};
  frame.msg_type = MSG_CONFIG_RESULT;
  frame.payload_len = sizeof(res);
  std::memcpy(frame.payload, &res, sizeof(res));
  _i2c_link.pushFrame(frame);
}

void MainContext::sendTxState(bool tx_active)
{
  TxStatePayload payload{};
  payload.is_tx_active = tx_active ? 1u : 0u;

  I2cSlaveFrame frame{};
  frame.msg_type = MSG_TX_STATE;
  frame.payload_len = sizeof(payload);
  std::memcpy(frame.payload, &payload, sizeof(payload));
  _i2c_link.pushFrame(frame);
}

void MainContext::updatePttState()
{
  if (!_mic_ok || PIN_WT_PTT_BTN < 0 || !digitalPinIsValid(PIN_WT_PTT_BTN))
    return;

  const bool ptt_raw = (digitalRead(PIN_WT_PTT_BTN) == WT_PTT_ACTIVE_LEVEL);
  const uint32_t now_ms = millis();

  if (ptt_raw != _ptt_raw_prev)
  {
    _ptt_raw_prev = ptt_raw;
    _ptt_change_ms = now_ms;
    return;
  }

  if (ptt_raw == _is_tx_active || (now_ms - _ptt_change_ms) < PTT_DEBOUNCE_MS)
    return;

  _is_tx_active = ptt_raw;

  if (_is_tx_active)
  {
    _hpf.init(TX_HPF_CUTOFF_HZ, AUDIO_SAMPLE_RATE_16K);
    _lpf.init(TX_LPF_CUTOFF_HZ, AUDIO_SAMPLE_RATE_16K);
    _tx_frames_collected = 0u;
    _lora->flushRx();
    _i2s_in.enable();
    _i2s_in.clearBuffer();
  }
  else
  {
    if (_tx_frames_collected > 0u)
    {
      transmitAudioPacket(_tx_frames_collected);
      _tx_frames_collected = 0u;
    }

    _i2s_in.disable();
    _lora->flushRx();
  }

  sendTxState(_is_tx_active);
}

void MainContext::processTxStep()
{
  if (!_codec2 || _codec_samples_8k == 0u || _codec_samples_8k > MAX_CODEC_SAMPLES_8K)
    return;

  const size_t samples_16k = static_cast<size_t>(_codec_samples_8k) * 2u;
  const size_t read_samples = _i2s_in.read(_pcm_16k_buf, samples_16k);
  if (read_samples < samples_16k)
    return;

  _hpf.filter(_pcm_16k_buf, samples_16k);
  _lpf.filter(_pcm_16k_buf, samples_16k);
  downsampleX2(_pcm_16k_buf, _pcm_8k_buf, samples_16k);
  volume(_pcm_8k_buf, _codec_samples_8k, WT_MIC_PREGAIN_DB);
  _agc.process(_pcm_8k_buf, _codec_samples_8k);

  uint8_t* frame_dst = _tx_codec_buf + static_cast<size_t>(_tx_frames_collected) * _codec_frame_bytes;
  codec2_encode(_codec2, frame_dst, _pcm_8k_buf);
  ++_tx_frames_collected;

  if (_tx_frames_collected >= _frames_per_packet)
  {
    transmitAudioPacket(_tx_frames_collected);
    _tx_frames_collected = 0u;
  }
}

void MainContext::transmitAudioPacket(uint8_t frame_count)
{
  const uint8_t audio_bytes = static_cast<uint8_t>(frame_count * _codec_frame_bytes);
  if (audio_bytes == 0u || audio_bytes > WT_MAX_AUDIO_BYTES)
    return;

  uint8_t packet[WT_MAX_RADIO_PACKET]{};
  RadioPacketHeader hdr{};
  hdr.key_id = _key_id;
  hdr.flags = packRadioFlags(_encrypted, _codec_mode, frame_count);
  hdr.seq = _tx_seq++;
  std::memcpy(packet, &hdr, sizeof(hdr));

  uint8_t packet_len{0u};
  if (_encrypted)
  {
    if (!aes256Encrypt(_aes_key, _tx_codec_buf, audio_bytes, packet + sizeof(hdr)))
      return;

    packet_len = static_cast<uint8_t>(sizeof(hdr) + WT_AES_OVERHEAD + audio_bytes);
  }
  else
  {
    std::memcpy(packet + sizeof(hdr), _tx_codec_buf, audio_bytes);
    packet_len = static_cast<uint8_t>(sizeof(hdr) + audio_bytes);
  }

  _lora->flushRx();
  if (!_lora->sendPacket(packet, packet_len))
  {
    _lora->flushRx();
    _lora->sendPacket(packet, packet_len);
  }
}

void MainContext::processRxStep()
{
  if (!_lora->packetAvailable())
    return;

  uint8_t packet[WT_MAX_RADIO_PACKET]{};
  const uint8_t len = _lora->readPacket(packet, sizeof(packet));
  if (len <= sizeof(RadioPacketHeader))
    return;

  RadioPacketHeader hdr{};
  std::memcpy(&hdr, packet, sizeof(hdr));

  // Швидке відсіювання чужих пакетів за відкритим ідентифікатором ключа
  if (hdr.key_id != _key_id)
    return;

  const bool pkt_encrypted = (hdr.flags & 0x01u) != 0u;
  const uint8_t pkt_codec_raw = static_cast<uint8_t>((hdr.flags >> 1) & 0x07u);
  const uint8_t frame_count = static_cast<uint8_t>((hdr.flags >> 4) & 0x0Fu);

  if (pkt_encrypted != _encrypted || pkt_codec_raw != static_cast<uint8_t>(_codec_mode) || frame_count == 0u)
    return;

  const uint8_t audio_bytes = static_cast<uint8_t>(frame_count * _codec_frame_bytes);
  if (audio_bytes == 0u || audio_bytes > WT_MAX_AUDIO_BYTES)
    return;

  const uint8_t expected_len = static_cast<uint8_t>(
      sizeof(hdr) + (pkt_encrypted ? WT_AES_OVERHEAD : 0u) + audio_bytes);
  if (len != expected_len)
    return;

  RxAudioPayload rx_payload{};
  rx_payload.codec_mode = pkt_codec_raw;
  rx_payload.seq = hdr.seq;
  rx_payload.rssi = _lora->getLastRssi();
  rx_payload.snr = _lora->getLastSnr();

  if (pkt_encrypted)
  {
    if (!aes256Decrypt(_aes_key, packet + sizeof(hdr), audio_bytes, rx_payload.frames_data))
      return;
  }
  else
  {
    std::memcpy(rx_payload.frames_data, packet + sizeof(hdr), audio_bytes);
  }

  I2cSlaveFrame frame{};
  frame.msg_type = MSG_RX_AUDIO;
  frame.payload_len = static_cast<uint8_t>(5u + audio_bytes);
  std::memcpy(frame.payload, &rx_payload, frame.payload_len);
  _i2c_link.pushFrame(frame);
}

void MainContext::destroyCodec()
{
  if (_codec2)
  {
    codec2_destroy(_codec2);
    _codec2 = nullptr;
  }
}
