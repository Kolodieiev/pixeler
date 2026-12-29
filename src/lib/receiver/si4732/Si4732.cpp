#include "Si4732.h"

#include "bus/I2C_BusGuard.h"
#include <string.h>

static constexpr uint8_t STATUS_CTS = 0x80;
static constexpr uint8_t STATUS_ERR = 0x40;
static constexpr uint8_t STATUS_STC = 0x01;
static constexpr uint8_t COMMAND_POWER_UP = 0x01;
static constexpr uint8_t COMMAND_POWER_DOWN = 0x11;
static constexpr uint8_t COMMAND_SET_PROPERTY = 0x12;
static constexpr uint8_t COMMAND_GET_PROPERTY = 0x13;
static constexpr uint8_t COMMAND_FM_TUNE = 0x20;
static constexpr uint8_t COMMAND_FM_SEEK = 0x21;
static constexpr uint8_t COMMAND_FM_STATUS = 0x22;
static constexpr uint8_t COMMAND_FM_RSQ = 0x23;
static constexpr uint8_t COMMAND_FM_RDS = 0x24;
static constexpr uint8_t COMMAND_FM_AGC_STATUS = 0x27;
static constexpr uint8_t COMMAND_FM_AGC_OVERRIDE = 0x28;
static constexpr uint8_t COMMAND_AM_TUNE = 0x40;
static constexpr uint8_t COMMAND_AM_SEEK = 0x41;
static constexpr uint8_t COMMAND_AM_STATUS = 0x42;
static constexpr uint8_t COMMAND_AM_RSQ = 0x43;
static constexpr uint8_t COMMAND_AM_AGC_STATUS = 0x47;
static constexpr uint8_t COMMAND_AM_AGC_OVERRIDE = 0x48;
static constexpr uint8_t COMMAND_GPIO_CTL = 0x80;
static constexpr uint8_t COMMAND_GPIO_SET = 0x81;
static constexpr uint16_t PROPERTY_REFCLK_FREQ = 0x0201;
static constexpr uint16_t PROPERTY_REFCLK_PRESCALE = 0x0202;
static constexpr uint16_t PROPERTY_DIGITAL_FORMAT = 0x0102;
static constexpr uint16_t PROPERTY_DIGITAL_SAMPLE_RATE = 0x0104;
static constexpr uint16_t PROPERTY_SSB_BFO = 0x0100;
static constexpr uint16_t PROPERTY_SSB_MODE = 0x0101;
static constexpr uint16_t PROPERTY_FM_DEEMPHASIS = 0x1100;
static constexpr uint16_t PROPERTY_FM_FILTER = 0x1102;
static constexpr uint16_t PROPERTY_GPO_IEN = 0x0001;
static constexpr uint16_t PROPERTY_FM_MAX_TUNE_ERROR = 0x1108;
static constexpr uint16_t PROPERTY_FM_RSQ = 0x1200;
static constexpr uint16_t PROPERTY_FM_SOFT_MUTE_SLOPE = 0x1301;
static constexpr uint16_t PROPERTY_FM_SOFT_MUTE = 0x1302;
static constexpr uint16_t PROPERTY_FM_SEEK_BOTTOM = 0x1400;
static constexpr uint16_t PROPERTY_FM_RDS_INT_SOURCE = 0x1500;
static constexpr uint16_t PROPERTY_FM_RDS_CONFIG = 0x1502;
static constexpr uint16_t PROPERTY_FM_BLEND_RSSI = 0x1800;
static constexpr uint16_t PROPERTY_FM_HICUT = 0x1A00;
static constexpr uint16_t PROPERTY_AM_DEEMPHASIS = 0x3100;
static constexpr uint16_t PROPERTY_AM_FILTER = 0x3102;
static constexpr uint16_t PROPERTY_AM_AVC_MAX_GAIN = 0x3103;
static constexpr uint16_t PROPERTY_AM_AFC_PULL_IN = 0x3104;
static constexpr uint16_t PROPERTY_AM_RSQ = 0x3200;
static constexpr uint16_t PROPERTY_AM_SOFT_MUTE_RATE = 0x3300;
static constexpr uint16_t PROPERTY_AM_SOFT_MUTE = 0x3302;
static constexpr uint16_t PROPERTY_SSB_RF_AGC_ATTACK = 0x3700;
static constexpr uint16_t PROPERTY_AM_SEEK_BOTTOM = 0x3400;
static constexpr uint16_t PROPERTY_RX_VOLUME = 0x4000;
static constexpr uint16_t PROPERTY_RX_HARD_MUTE = 0x4001;
static constexpr uint8_t MAX_COMMAND_SIZE = 8;
static constexpr uint8_t MAX_RESPONSE_SIZE = 16;
static constexpr uint32_t CRYSTAL_START_MS = 500;

namespace pixeler
{
  bool Si4732::begin(uint8_t address, int32_t reset_pin, I2C_Bus* bus)
  {
    if ((address != 0x11u && address != 0x63u) ||
        (reset_pin != -1 && (reset_pin < 0 || !digitalPinIsValid(reset_pin))))
      return false;

    _address = 0;
    _powered = false;
    _ssb = false;
    clearRds();
    _i2c = bus ? bus : I2C_Bus::getBus(0);
    if (!_i2c || (!_i2c->isInited() && !_i2c->begin(PIN_I2C_SDA, PIN_I2C_SCL)))
      return false;

    if (reset_pin >= 0)
    {
      digitalWrite(reset_pin, LOW);
      pinMode(reset_pin, OUTPUT);
      delay(10);
      digitalWrite(reset_pin, HIGH);
      delay(10);
    }

    if (!_i2c->hasConnect(address))
      return false;

    _address = address;
    return true;
  }

  bool Si4732::command(const uint8_t* data, uint8_t size, uint8_t* response,
                       uint8_t response_size, uint32_t timeout_ms)
  {
    if (!_i2c || !_address || !data || size == 0u || size > MAX_COMMAND_SIZE ||
        response_size > MAX_RESPONSE_SIZE || (response_size != 0u && !response))
      return false;

    I2C_BusGuard lock(*_i2c);
    if (!lock)
      return false;

    uint8_t status;
    uint32_t start = millis();
    do
    {
      if (!_i2c->read(_address, &status, sizeof(status)))
        return false;
      if (status & STATUS_CTS)
        break;
      if (millis() - start >= timeout_ms)
        return false;
      delay(1);
    } while (true);

    if (data[0] == COMMAND_POWER_UP || data[0] == COMMAND_POWER_DOWN)
    {
      _powered = false;
      _ssb = false;
    }
    if (data[0] == COMMAND_POWER_UP || data[0] == COMMAND_POWER_DOWN ||
        data[0] == COMMAND_FM_TUNE || data[0] == COMMAND_FM_SEEK)
      clearRds();
    if (!_i2c->write(_address, data, size))
      return false;

    start = millis();
    do
    {
      if (!_i2c->read(_address, &status, sizeof(status)))
        return false;
      if (status & STATUS_CTS)
        break;
      if (millis() - start >= timeout_ms)
        return false;
      delay(1);
    } while (true);

    if (status & STATUS_ERR)
      return false;
    if (response_size == 0u)
      return true;

    uint8_t result[MAX_RESPONSE_SIZE];
    if (!_i2c->read(_address, result, response_size) || !(result[0] & STATUS_CTS) || (result[0] & STATUS_ERR))
      return false;

    memcpy(response, result, response_size);
    return true;
  }

  bool Si4732::powerUp(Function function, Audio audio, bool crystal, bool interrupt_output, bool cts_interrupt)
  {
    if ((function != FUNCTION_FM && function != FUNCTION_AM) ||
        (audio != AUDIO_ANALOG && audio != AUDIO_DIGITAL && audio != AUDIO_DIGITAL_ALT && audio != AUDIO_ANALOG_DIGITAL) ||
        (crystal && audio != AUDIO_ANALOG))
      return false;

    const uint8_t data[] = {
        COMMAND_POWER_UP,
        static_cast<uint8_t>(function | (crystal ? 0x10u : 0u) |
                             (interrupt_output ? 0x40u : 0u) | (cts_interrupt ? 0x80u : 0u)),
        static_cast<uint8_t>(audio)};
    _powered = false;
    if (!command(data, sizeof(data)))
      return false;

    if (crystal)
      delay(CRYSTAL_START_MS);
    _function = function;
    _powered = true;
    return true;
  }

  bool Si4732::powerDown()
  {
    const uint8_t data[] = {COMMAND_POWER_DOWN};
    _powered = false;
    return command(data, sizeof(data));
  }

  bool Si4732::tune(uint16_t frequency, uint16_t antenna_capacitor)
  {
    if (!_powered || (_function == FUNCTION_FM && (frequency < 6400u || frequency > 10800u || antenna_capacitor > 191u)) ||
        (_function == FUNCTION_AM && (frequency < 150u || frequency > 30000u || antenna_capacitor > 6143u)))
      return false;

    const uint8_t data[] = {
        static_cast<uint8_t>(_function == FUNCTION_FM ? COMMAND_FM_TUNE : COMMAND_AM_TUNE), 0,
        static_cast<uint8_t>(frequency >> 8), static_cast<uint8_t>(frequency),
        static_cast<uint8_t>(_function == FUNCTION_FM ? antenna_capacitor : antenna_capacitor >> 8),
        static_cast<uint8_t>(antenna_capacitor)};
    return command(data, _function == FUNCTION_FM ? 5 : sizeof(data));
  }

  bool Si4732::search(bool upwards, bool wrap, uint16_t antenna_capacitor)
  {
    if (!_powered || _ssb || (_function == FUNCTION_FM && antenna_capacitor != 0u) ||
        (_function == FUNCTION_AM && antenna_capacitor > 6143u))
      return false;

    const uint8_t data[] = {
        static_cast<uint8_t>(_function == FUNCTION_FM ? COMMAND_FM_SEEK : COMMAND_AM_SEEK),
        static_cast<uint8_t>((upwards ? 0x08u : 0u) | (wrap ? 0x04u : 0u)), 0, 0,
        static_cast<uint8_t>(antenna_capacitor >> 8), static_cast<uint8_t>(antenna_capacitor)};
    return command(data, _function == FUNCTION_FM ? 2 : sizeof(data));
  }

  bool Si4732::readTuneStatus(TuneStatus& status, bool acknowledge, bool cancel)
  {
    if (!_powered)
      return false;

    const uint8_t data[] = {static_cast<uint8_t>(_function == FUNCTION_FM ? COMMAND_FM_STATUS : COMMAND_AM_STATUS),
                            static_cast<uint8_t>((acknowledge ? 1u : 0u) | (cancel ? 2u : 0u))};
    uint8_t response[8];
    if (!command(data, sizeof(data), response, sizeof(response)))
      return false;

    TuneStatus result{};
    result.frequency = (static_cast<uint16_t>(response[2]) << 8) | response[3];
    result.rssi = response[4];
    result.snr = response[5];
    result.antenna_capacitor = _function == FUNCTION_FM ? response[7] :
        (static_cast<uint16_t>(response[6]) << 8) | response[7];
    result.complete = (response[0] & STATUS_STC) != 0u;
    result.valid = (response[1] & 0x01u) != 0u;
    result.afc_rail = (response[1] & 0x02u) != 0u;
    result.band_limit = (response[1] & 0x80u) != 0u;
    status = result;
    return true;
  }

  bool Si4732::configureSeek(uint16_t bottom, uint16_t top, uint16_t spacing)
  {
    if (!_powered || _ssb || bottom >= top)
      return false;

    const bool fm = _function == FUNCTION_FM;
    if (fm ? (bottom < 6400u || top > 10800u || bottom % 5u || top % 5u ||
              (spacing != 5u && spacing != 10u && spacing != 20u)) :
             (bottom < 149u || top > 23000u ||
              (spacing != 1u && spacing != 5u && spacing != 9u && spacing != 10u)))
      return false;

    const uint16_t property = fm ? PROPERTY_FM_SEEK_BOTTOM : PROPERTY_AM_SEEK_BOTTOM;
    return setProperty(property, bottom) && setProperty(property + 1u, top) &&
           setProperty(property + 2u, spacing);
  }

  bool Si4732::setSeekThresholds(uint8_t snr, uint8_t rssi)
  {
    if (!_powered || _ssb || snr > (_function == FUNCTION_FM ? 127u : 63u) ||
        rssi > (_function == FUNCTION_FM ? 127u : 63u))
      return false;

    const uint16_t property = _function == FUNCTION_FM ? PROPERTY_FM_SEEK_BOTTOM : PROPERTY_AM_SEEK_BOTTOM;
    return setProperty(property + 3u, snr) && setProperty(property + 4u, rssi);
  }

  bool Si4732::setFmDeemphasis(bool use_50us)
  {
    return _powered && _function == FUNCTION_FM && setProperty(PROPERTY_FM_DEEMPHASIS, use_50us ? 1u : 2u);
  }

  bool Si4732::setFmFilter(FmFilter filter)
  {
    return _powered && _function == FUNCTION_FM && filter <= FM_FILTER_40_KHZ &&
           setProperty(PROPERTY_FM_FILTER, filter);
  }

  bool Si4732::setAmFilter(AmFilter filter, bool reject_power_line_noise)
  {
    return _powered && _function == FUNCTION_AM && !_ssb && filter <= AM_FILTER_2_5_KHZ &&
           setProperty(PROPERTY_AM_FILTER, filter | (reject_power_line_noise ? 0x0100u : 0u));
  }

  bool Si4732::setFmMaxTuneError(uint8_t error_khz)
  {
    return _powered && _function == FUNCTION_FM && setProperty(PROPERTY_FM_MAX_TUNE_ERROR, error_khz);
  }

  bool Si4732::setAmDeemphasis(bool enabled)
  {
    return _powered && _function == FUNCTION_AM && !_ssb && setProperty(PROPERTY_AM_DEEMPHASIS, enabled ? 1u : 0u);
  }

  bool Si4732::setAmAvcMaxGain(uint16_t gain_tenths_db)
  {
    if (!_powered || _function != FUNCTION_AM || _ssb || gain_tenths_db < 121u || gain_tenths_db > 903u)
      return false;

    const uint16_t gain = (static_cast<uint32_t>(gain_tenths_db) * 3402u + 50u) / 100u;
    return setProperty(PROPERTY_AM_AVC_MAX_GAIN, gain);
  }

  bool Si4732::configureAmAfc(uint16_t pull_in, uint16_t lock_in)
  {
    if (!_powered || _function != FUNCTION_AM || _ssb || pull_in == 0u || lock_in == 0u)
      return false;

    return setProperty(PROPERTY_AM_AFC_PULL_IN, pull_in) && setProperty(PROPERTY_AM_AFC_PULL_IN + 1u, lock_in);
  }

  bool Si4732::setInterruptSources(uint16_t sources)
  {
    if (!_powered || (sources & ~0x0DCDu) || (_function != FUNCTION_FM && (sources & 0x0404u)))
      return false;

    return setProperty(PROPERTY_GPO_IEN, sources);
  }

  bool Si4732::setSignalInterruptSources(uint8_t sources)
  {
    if (!_powered || (sources & (_function == FUNCTION_FM ? 0x40u : 0xF0u)))
      return false;

    return setProperty(_function == FUNCTION_FM ? PROPERTY_FM_RSQ : PROPERTY_AM_RSQ, sources);
  }

  bool Si4732::setSignalInterruptThresholds(SignalMetric metric, uint8_t low, uint8_t high)
  {
    if (!_powered || metric > SIGNAL_MULTIPATH || (_function != FUNCTION_FM && metric == SIGNAL_MULTIPATH) ||
        low > 127u || high > 127u ||
        (metric == SIGNAL_MULTIPATH && ((low > 100u && low != 127u) || (high > 100u && high != 127u))))
      return false;

    const uint16_t property = (_function == FUNCTION_FM ? PROPERTY_FM_RSQ : PROPERTY_AM_RSQ) + 1u +
                              static_cast<uint8_t>(metric) * 2u;
    return setProperty(property, high) && setProperty(property + 1u, low);
  }

  bool Si4732::setFmBlendInterruptThreshold(uint8_t percent, bool pilot_only)
  {
    return _powered && _function == FUNCTION_FM && percent <= 100u &&
           setProperty(PROPERTY_FM_RSQ + 7u, percent | (pilot_only ? 0x80u : 0u));
  }

  bool Si4732::configureFmBlend(SignalMetric metric, uint8_t stereo, uint8_t mono, uint16_t attack, uint16_t release)
  {
    if (!_powered || _function != FUNCTION_FM || metric > SIGNAL_MULTIPATH ||
        stereo > (metric == SIGNAL_MULTIPATH ? 100u : 127u) ||
        mono > (metric == SIGNAL_MULTIPATH ? 100u : 127u) || attack > 32767u || release > 32767u)
      return false;

    const uint16_t property = PROPERTY_FM_BLEND_RSSI +
                              (metric == SIGNAL_RSSI ? 0u : metric == SIGNAL_SNR ? 4u : 8u);
    return setProperty(property, stereo) && setProperty(property + 1u, mono) &&
           setProperty(property + 2u, attack) && setProperty(property + 3u, release);
  }

  bool Si4732::configureFmHiCut(uint8_t snr_high, uint8_t snr_low, uint8_t multipath_start,
                                uint8_t multipath_end, uint16_t attack, uint16_t release,
                                uint8_t cutoff, uint8_t max_audio)
  {
    if (!_powered || _function != FUNCTION_FM || snr_high > 127u || snr_low > 127u ||
        multipath_start > 100u || multipath_end > 100u || attack > 32767u || release > 32767u ||
        cutoff > 7u || max_audio > 7u)
      return false;

    return setProperty(PROPERTY_FM_HICUT, snr_high) && setProperty(PROPERTY_FM_HICUT + 1u, snr_low) &&
           setProperty(PROPERTY_FM_HICUT + 2u, attack) && setProperty(PROPERTY_FM_HICUT + 3u, release) &&
           setProperty(PROPERTY_FM_HICUT + 4u, multipath_start) &&
           setProperty(PROPERTY_FM_HICUT + 5u, multipath_end) &&
           setProperty(PROPERTY_FM_HICUT + 6u, (max_audio << 4) | cutoff);
  }

  bool Si4732::configureFmSoftMuteDynamics(uint8_t slope, uint16_t attack, uint16_t release)
  {
    if (!_powered || _function != FUNCTION_FM || slope > 63u ||
        attack < 1u || attack > 32767u || release < 1u || release > 32767u)
      return false;

    return setProperty(PROPERTY_FM_SOFT_MUTE_SLOPE, slope) &&
           setProperty(PROPERTY_FM_SOFT_MUTE + 2u, release) && setProperty(PROPERTY_FM_SOFT_MUTE + 3u, attack);
  }

  bool Si4732::configureAmSoftMuteDynamics(uint8_t rate, uint8_t slope)
  {
    if (!_powered || _function != FUNCTION_AM || _ssb || rate == 0u || slope < 1u || slope > 5u)
      return false;

    return setProperty(PROPERTY_AM_SOFT_MUTE_RATE, rate) && setProperty(PROPERTY_AM_SOFT_MUTE_RATE + 1u, slope);
  }

  bool Si4732::readSignalQuality(SignalQuality& quality, bool acknowledge)
  {
    if (!_powered)
      return false;

    const uint8_t data[] = {static_cast<uint8_t>(_function == FUNCTION_FM ? COMMAND_FM_RSQ : COMMAND_AM_RSQ),
                            static_cast<uint8_t>(acknowledge ? 1u : 0u)};
    uint8_t response[8]{};
    if (!command(data, sizeof(data), response, _function == FUNCTION_FM ? 8 : 6))
      return false;

    SignalQuality result{};
    result.interrupts = response[1];
    result.valid = (response[2] & 0x01u) != 0u;
    result.afc_rail = (response[2] & 0x02u) != 0u;
    result.soft_mute = (response[2] & 0x08u) != 0u;
    result.rssi = response[4];
    result.snr = response[5];
    if (_function == FUNCTION_FM)
    {
      result.stereo_pilot = (response[3] & 0x80u) != 0u;
      result.stereo_blend = response[3] & 0x7Fu;
      result.multipath = response[6];
      result.frequency_offset = static_cast<int8_t>(response[7]);
    }
    quality = result;
    return true;
  }

  bool Si4732::setVolume(uint8_t volume)
  {
    return volume <= 63u && setProperty(PROPERTY_RX_VOLUME, volume);
  }

  bool Si4732::setMute(bool left, bool right)
  {
    return setProperty(PROPERTY_RX_HARD_MUTE, (left ? 2u : 0u) | (right ? 1u : 0u));
  }

  bool Si4732::configureSoftMute(uint8_t attenuation, uint8_t snr_threshold)
  {
    if (!_powered ||
        attenuation > (_function == FUNCTION_FM ? 31u : 63u) ||
        snr_threshold > (_function == FUNCTION_FM ? 15u : 63u))
      return false;

    const uint16_t property = _function == FUNCTION_FM ? PROPERTY_FM_SOFT_MUTE : PROPERTY_AM_SOFT_MUTE;
    return setProperty(property, attenuation) && setProperty(property + 1u, snr_threshold);
  }

  bool Si4732::setAgc(bool enabled, uint8_t gain_index)
  {
    if (!_powered || (_function == FUNCTION_FM && gain_index > 26u))
      return false;

    const uint8_t data[] = {static_cast<uint8_t>(_function == FUNCTION_FM ? COMMAND_FM_AGC_OVERRIDE : COMMAND_AM_AGC_OVERRIDE),
                            static_cast<uint8_t>(enabled ? 0u : 1u), gain_index};
    return command(data, sizeof(data));
  }

  bool Si4732::readAgcStatus(AgcStatus& status)
  {
    if (!_powered)
      return false;

    const uint8_t data[] = {static_cast<uint8_t>(_function == FUNCTION_FM ? COMMAND_FM_AGC_STATUS : COMMAND_AM_AGC_STATUS)};
    uint8_t response[3];
    if (!command(data, sizeof(data), response, sizeof(response)))
      return false;

    status = AgcStatus{response[2], (response[1] & 1u) == 0u};
    return true;
  }

  bool Si4732::configureRds(bool enabled, uint8_t max_errors)
  {
    return configureRdsBlocks(enabled, max_errors, max_errors, max_errors, max_errors);
  }

  bool Si4732::configureRdsBlocks(bool enabled, uint8_t error_a, uint8_t error_b, uint8_t error_c, uint8_t error_d)
  {
    if (!_powered || _function != FUNCTION_FM || error_a > 3u || error_b > 3u || error_c > 3u || error_d > 3u)
      return false;

    const uint16_t value = (error_a << 14) | (error_b << 12) | (error_c << 10) | (error_d << 8) | (enabled ? 1u : 0u);
    if (!setProperty(PROPERTY_FM_RDS_CONFIG, value))
      return false;

    if (!enabled)
      clearRds();
    return true;
  }

  bool Si4732::configureRdsInterrupt(uint8_t sources, uint8_t fifo_count)
  {
    if (!_powered || _function != FUNCTION_FM || (sources & ~0x37u) || fifo_count > 25u)
      return false;

    return setProperty(PROPERTY_FM_RDS_INT_SOURCE, sources) && setProperty(PROPERTY_FM_RDS_INT_SOURCE + 1u, fifo_count);
  }

  bool Si4732::setRdsConfidence(uint8_t block_b, uint8_t block_c, uint8_t block_d)
  {
    if (!_powered || _function != FUNCTION_FM || block_b > 15u || block_c > 15u || block_d > 15u)
      return false;

    return setProperty(PROPERTY_FM_RDS_CONFIG + 1u, (block_b << 8) | (block_c << 4) | block_d);
  }

  bool Si4732::readRds(RdsStatus& status, bool acknowledge, bool status_only, bool clear_fifo)
  {
    if (!_powered || _function != FUNCTION_FM)
      return false;

    const uint8_t data[] = {COMMAND_FM_RDS, static_cast<uint8_t>((acknowledge ? 1u : 0u) |
                                                                   (clear_fifo ? 2u : 0u) |
                                                                   (status_only ? 4u : 0u))};
    uint8_t response[13];
    if (!command(data, sizeof(data), response, sizeof(response)))
      return false;

    RdsStatus result{};
    for (uint8_t i = 0; i < 4; ++i)
    {
      result.blocks[i] = (static_cast<uint16_t>(response[4u + i * 2u]) << 8) | response[5u + i * 2u];
      result.errors[i] = (response[12] >> (6u - 2u * i)) & 3u;
    }
    result.fifo_used = response[3];
    result.received = (response[1] & 0x01u) != 0u;
    result.sync_lost = (response[1] & 0x02u) != 0u;
    result.sync_found = (response[1] & 0x04u) != 0u;
    result.new_block_a = (response[1] & 0x10u) != 0u;
    result.new_block_b = (response[1] & 0x20u) != 0u;
    result.synchronized = (response[2] & 0x01u) != 0u;
    result.group_lost = (response[2] & 0x04u) != 0u;
    status = result;
    return true;
  }

  void Si4732::clearRds()
  {
    _program_id = 0;
    _text_segments = 0;
    _station_segments = 0;
    _has_program_id = false;
    _has_station_name = false;
    _has_radio_text = false;
    _has_text_format = false;
    _text_ab = false;
    _text_version_b = false;
    memset(_station_name, 0, sizeof(_station_name));
    memset(_station_buffer, 0, sizeof(_station_buffer));
    memset(_radio_text, 0, sizeof(_radio_text));
    memset(_text_buffer, 0, sizeof(_text_buffer));
  }

  bool Si4732::updateRds()
  {
    RdsStatus group{};
    if (!readRds(group, true))
      return false;

    if (group.group_lost || group.sync_lost)
      clearRds();
    if (group.fifo_used == 0u)
      return false;

    if (group.errors[0] == 3u || group.errors[1] == 3u)
      return true;

    if (!_has_program_id || _program_id != group.blocks[0])
    {
      clearRds();
      _program_id = group.blocks[0];
      _has_program_id = true;
    }

    const uint16_t block_b = group.blocks[1];
    const uint8_t type = block_b >> 12;
    const bool version_b = (block_b & 0x0800u) != 0u;
    if (type == 0u && group.errors[3] != 3u)
    {
      const uint8_t segment = block_b & 3u;
      const uint8_t offset = segment * 2u;
      _station_buffer[offset] = static_cast<char>(group.blocks[3] >> 8);
      _station_buffer[offset + 1u] = static_cast<char>(group.blocks[3]);
      _station_segments |= 1u << segment;
      if (_station_segments == 0x0Fu)
      {
        memcpy(_station_name, _station_buffer, sizeof(_station_buffer));
        _station_name[8] = '\0';
        _has_station_name = true;
        _station_segments = 0;
      }
    }
    else if (type == 2u && group.errors[3] != 3u && (version_b || group.errors[2] != 3u))
    {
      const bool text_ab = (block_b & 0x0010u) != 0u;
      if (!_has_text_format || _text_ab != text_ab || _text_version_b != version_b)
      {
        _text_segments = 0;
        _has_radio_text = false;
        memset(_text_buffer, 0, sizeof(_text_buffer));
        _text_ab = text_ab;
        _text_version_b = version_b;
        _has_text_format = true;
      }

      const uint8_t segment = block_b & 0x0Fu;
      const uint8_t width = version_b ? 2u : 4u;
      const uint8_t offset = segment * width;
      if (!version_b)
      {
        _text_buffer[offset] = static_cast<char>(group.blocks[2] >> 8);
        _text_buffer[offset + 1u] = static_cast<char>(group.blocks[2]);
      }
      _text_buffer[offset + width - 2u] = static_cast<char>(group.blocks[3] >> 8);
      _text_buffer[offset + width - 1u] = static_cast<char>(group.blocks[3]);
      _text_segments |= 1u << segment;

      const uint8_t length = version_b ? 32u : 64u;
      for (uint8_t i = 0; i < length; ++i)
      {
        if (!(_text_segments & (1u << (i / width))))
          break;

        if (_text_buffer[i] == '\r' || i == length - 1u)
        {
          const uint8_t text_length = _text_buffer[i] == '\r' ? i : i + 1u;
          memcpy(_radio_text, _text_buffer, text_length);
          _radio_text[text_length] = '\0';
          _has_radio_text = true;
          break;
        }
      }
    }
    return true;
  }

  const char* Si4732::getStationName() const
  {
    return _has_station_name ? _station_name : nullptr;
  }

  const char* Si4732::getRadioText() const
  {
    return _has_radio_text ? _radio_text : nullptr;
  }

  bool Si4732::configureGpo(uint8_t outputs)
  {
    if (outputs > 7u)
      return false;

    const uint8_t data[] = {COMMAND_GPIO_CTL, static_cast<uint8_t>(outputs << 1)};
    return command(data, sizeof(data));
  }

  bool Si4732::setGpo(uint8_t levels)
  {
    if (levels > 7u)
      return false;

    const uint8_t data[] = {COMMAND_GPIO_SET, static_cast<uint8_t>(levels << 1)};
    return command(data, sizeof(data));
  }

  bool Si4732::configureReferenceClock(uint16_t frequency_hz, uint16_t prescaler, bool use_dclk)
  {
    if ((frequency_hz != 0u && (frequency_hz < 31130u || frequency_hz > 34406u)) ||
        prescaler < 1u || prescaler > 4095u)
      return false;

    return setProperty(PROPERTY_REFCLK_FREQ, frequency_hz) &&
           setProperty(PROPERTY_REFCLK_PRESCALE, prescaler | (use_dclk ? 0x1000u : 0u));
  }

  bool Si4732::configureDigitalAudio(DigitalFormat format, DigitalBits bits, bool mono, bool falling_edge)
  {
    if ((format != DIGITAL_I2S && format != DIGITAL_LEFT_JUSTIFIED &&
         format != DIGITAL_MSB_SECOND_CLOCK && format != DIGITAL_MSB_FIRST_CLOCK) || bits > DIGITAL_8_BITS)
      return false;

    return setProperty(PROPERTY_DIGITAL_FORMAT, (falling_edge ? 0x80u : 0u) |
                       (static_cast<uint16_t>(format) << 3) | (mono ? 4u : 0u) | bits);
  }

  bool Si4732::setDigitalSampleRate(uint16_t sample_rate)
  {
    if (sample_rate != 0u && (sample_rate < 32000u || sample_rate > 48000u))
      return false;

    return setProperty(PROPERTY_DIGITAL_SAMPLE_RATE, sample_rate);
  }

  bool Si4732::readLibraryId(bool crystal, uint8_t& library_id)
  {
    if (_powered && !powerDown())
      return false;

    const uint8_t data[] = {COMMAND_POWER_UP, static_cast<uint8_t>(0x0Fu | (crystal ? 0x10u : 0u)), AUDIO_ANALOG};
    uint8_t response[8];
    if (!command(data, sizeof(data), response, sizeof(response)))
      return false;

    delay(3);
    library_id = response[7];
    return true;
  }

  bool Si4732::loadSsbPatch(const uint8_t* patch, uint32_t size, uint8_t library_id, bool crystal)
  {
    if (!patch || size == 0u || size > 15856u || size % 8u != 0u)
      return false;

    for (uint32_t offset = 0; offset < size; offset += 8u)
      if (patch[offset] != 0x15u && patch[offset] != 0x16u)
        return false;

    uint8_t actual_id;
    if (!readLibraryId(crystal, actual_id) || actual_id != library_id)
      return false;

    const uint8_t data[] = {COMMAND_POWER_UP, static_cast<uint8_t>(0x21u | (crystal ? 0x10u : 0u)), AUDIO_ANALOG};
    if (!command(data, sizeof(data)))
      return false;

    for (uint32_t offset = 0; offset < size; offset += 8u)
      if (!command(patch + offset, 8))
        return false;

    if (crystal)
      delay(CRYSTAL_START_MS);
    _function = FUNCTION_AM;
    _powered = true;
    _ssb = true;
    return true;
  }

  bool Si4732::tuneSsb(uint16_t frequency, Sideband sideband, uint16_t antenna_capacitor)
  {
    if (!_powered || !_ssb || (sideband != SIDEBAND_LSB && sideband != SIDEBAND_USB) ||
        frequency < 150u || frequency > 30000u || antenna_capacitor > 6143u)
      return false;

    const uint8_t data[] = {COMMAND_AM_TUNE, static_cast<uint8_t>(sideband << 6),
                            static_cast<uint8_t>(frequency >> 8), static_cast<uint8_t>(frequency),
                            static_cast<uint8_t>(antenna_capacitor >> 8), static_cast<uint8_t>(antenna_capacitor)};
    return command(data, sizeof(data));
  }

  bool Si4732::setSsbBfo(int16_t offset_hz)
  {
    return _powered && _ssb && offset_hz >= -16383 && offset_hz <= 16383 &&
           setProperty(PROPERTY_SSB_BFO, static_cast<uint16_t>(offset_hz));
  }

  bool Si4732::configureSsb(uint8_t bandwidth, bool low_pass, bool sync_am, bool avc, bool soft_mute_by_snr)
  {
    if (!_powered || !_ssb || bandwidth > 5u)
      return false;

    const uint16_t value = bandwidth | (low_pass ? 0x0010u : 0u) | (sync_am ? 0x0300u : 0x8000u) |
                           (avc ? 0x1000u : 0u) | (soft_mute_by_snr ? 0x2000u : 0u);
    return setProperty(PROPERTY_SSB_MODE, value);
  }

  bool Si4732::setSsbSoftMuteRate(uint8_t rate)
  {
    return _powered && _ssb && rate != 0u && setProperty(PROPERTY_AM_SOFT_MUTE_RATE, rate);
  }

  bool Si4732::configureSsbAgcRates(uint8_t rf_attack, uint8_t rf_release, uint8_t if_attack, uint8_t if_release)
  {
    if (!_powered || !_ssb || rf_attack < 4u || rf_attack > 248u || rf_attack % 4u ||
        rf_release < 4u || rf_release > 248u || rf_release % 4u ||
        if_attack < 4u || if_attack > 248u || if_attack % 4u ||
        if_release < 4u || if_release > 248u || if_release % 4u)
      return false;

    return setProperty(PROPERTY_SSB_RF_AGC_ATTACK, rf_attack) &&
           setProperty(PROPERTY_SSB_RF_AGC_ATTACK + 1u, rf_release) &&
           setProperty(PROPERTY_SSB_RF_AGC_ATTACK + 2u, if_attack) &&
           setProperty(PROPERTY_SSB_RF_AGC_ATTACK + 3u, if_release);
  }

  bool Si4732::setProperty(uint16_t property, uint16_t value)
  {
    const uint8_t data[] = {COMMAND_SET_PROPERTY, 0, static_cast<uint8_t>(property >> 8),
                            static_cast<uint8_t>(property), static_cast<uint8_t>(value >> 8),
                            static_cast<uint8_t>(value)};
    return command(data, sizeof(data));
  }

  bool Si4732::getProperty(uint16_t property, uint16_t& value)
  {
    const uint8_t data[] = {COMMAND_GET_PROPERTY, 0, static_cast<uint8_t>(property >> 8), static_cast<uint8_t>(property)};
    uint8_t response[4];
    if (!command(data, sizeof(data), response, sizeof(response)))
      return false;

    value = (static_cast<uint16_t>(response[2]) << 8) | response[3];
    return true;
  }
}  // namespace pixeler
