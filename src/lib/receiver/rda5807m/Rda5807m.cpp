#include "Rda5807m.h"

#include "bus/I2C_Bus.h"
#include <string.h>

static constexpr uint8_t RDA5807M_ADDR = 0x10;
static constexpr uint16_t ENABLE = 0x0001u;
static constexpr uint16_t SOFT_RESET = 0x0002u;
static constexpr uint16_t RDS_ENABLE = 0x0008u;
static constexpr uint16_t SEEK = 0x0100u;
static constexpr uint16_t SEEK_UP = 0x0200u;
static constexpr uint16_t SEEK_STOP_AT_LIMIT = 0x0080u;
static constexpr uint16_t TUNE = 0x0010u;

namespace pixeler
{
  uint32_t Rda5807m::bandStart() const
  {
    if (_band == BAND_87_108)
      return 87000u;
    if (_band == BAND_65_76)
      return 65000u;
    return 76000u;
  }

  uint32_t Rda5807m::bandEnd() const
  {
    if (_band == BAND_76_91)
      return 91000u;
    if (_band == BAND_65_76)
      return 76000u;
    return 108000u;
  }

  uint32_t Rda5807m::channelSpacing() const
  {
    switch (_spacing)
    {
      case SPACING_200_KHZ: return 200u;
      case SPACING_50_KHZ: return 50u;
      case SPACING_25_KHZ: return 25u;
      default: return 100u;
    }
  }

  bool Rda5807m::writeRegisters(const uint16_t* registers, uint8_t count)
  {
    uint8_t data[8];
    for (uint8_t i = 0; i < count; ++i)
    {
      data[i * 2u] = static_cast<uint8_t>(registers[i] >> 8);
      data[i * 2u + 1u] = static_cast<uint8_t>(registers[i]);
    }

    if (!_i2c.write(RDA5807M_ADDR, data, count * 2u))
    {
      _is_inited = false;
      return false;
    }
    return true;
  }

  bool Rda5807m::readRegisters(uint16_t* registers, uint8_t count) const
  {
    uint8_t data[12];
    if (!_i2c.read(RDA5807M_ADDR, data, count * 2u))
      return false;

    for (uint8_t i = 0; i < count; ++i)
      registers[i] = (static_cast<uint16_t>(data[i * 2u]) << 8) | data[i * 2u + 1u];
    return true;
  }

  bool Rda5807m::begin(Clock clock, const Settings& settings, uint32_t frequency_khz)
  {
    if (clock > CLOCK_38_4_MHZ || clock == 4 || settings.band > BAND_65_76 ||
        settings.spacing > SPACING_25_KHZ || settings.volume > 15u || settings.seek_threshold > 15u)
      return false;

    const uint32_t start = settings.band == BAND_87_108 ? 87000u : (settings.band == BAND_65_76 ? 65000u : 76000u);
    const uint32_t end = settings.band == BAND_76_91 ? 91000u : (settings.band == BAND_65_76 ? 76000u : 108000u);
    const uint32_t spacing = settings.spacing == SPACING_200_KHZ ? 200u : (settings.spacing == SPACING_50_KHZ ? 50u : (settings.spacing == SPACING_25_KHZ ? 25u : 100u));
    if (frequency_khz < start || frequency_khz > end || (frequency_khz - start) % spacing != 0 ||
        (frequency_khz - start) / spacing > 1023u)
      return false;

    _is_inited = false;
    _tuning = false;
    _seeking = false;
    clearRds();
    if (!_i2c.begin())
      return false;

    const uint16_t reset = SOFT_RESET;
    if (!writeRegisters(&reset, 1))
      return false;
    delay(50);

    _band = settings.band;
    _spacing = settings.spacing;
    _registers[0] = 0x8000u | ENABLE | (static_cast<uint16_t>(clock) << 4) |
                    (settings.mute ? 0u : 0x4000u) | (settings.mono ? 0x2000u : 0u) |
                    (settings.bass ? 0x1000u : 0u) | (settings.rds ? RDS_ENABLE : 0u);
    _registers[1] = (static_cast<uint16_t>(settings.band) << 2) | settings.spacing;
    _registers[2] = (settings.de_emphasis_50us ? 0x0800u : 0u) | (settings.soft_mute ? 0x0200u : 0u);
    _registers[3] = 0x8000u | (static_cast<uint16_t>(settings.seek_threshold) << 8) | settings.volume;
    if (!writeRegisters(_registers, 4))
      return false;

    delay(50);
    _is_inited = true;
    return tune(frequency_khz);
  }

  bool Rda5807m::tune(uint32_t frequency_khz)
  {
    if (!_is_inited || _tuning || _seeking || frequency_khz < bandStart() || frequency_khz > bandEnd())
      return false;

    const uint32_t offset = frequency_khz - bandStart();
    const uint32_t spacing = channelSpacing();
    if (offset % spacing != 0 || offset / spacing > 1023u)
      return false;

    uint16_t registers[2] = {_registers[0], static_cast<uint16_t>((offset / spacing << 6) | (_registers[1] & 0x000Fu) | TUNE)};
    if (!writeRegisters(registers, 2))
      return false;

    clearRds();
    _registers[1] = registers[1] & ~TUNE;
    _tuning = true;
    return true;
  }

  bool Rda5807m::search(bool upwards, bool wrap)
  {
    if (!_is_inited || _tuning || _seeking)
      return false;

    const uint16_t control = (_registers[0] & ~(SEEK_UP | SEEK_STOP_AT_LIMIT)) |
                             (upwards ? SEEK_UP : 0u) | (wrap ? 0u : SEEK_STOP_AT_LIMIT) | SEEK;
    if (!writeRegisters(&control, 1))
      return false;

    clearRds();
    _registers[0] = control & ~SEEK;
    _seeking = true;
    return true;
  }

  bool Rda5807m::stopSearch()
  {
    if (!_is_inited || !_seeking || !writeRegisters(_registers, 1))
      return false;

    uint16_t registers[2];
    if (!readRegisters(registers, 2))
      return false;

    _registers[1] = ((registers[0] & 0x03FFu) << 6) | (_registers[1] & 0x000Fu);
    _seeking = false;
    return true;
  }

  bool Rda5807m::readStatus(Status& out_status)
  {
    if (!_is_inited)
      return false;

    uint16_t registers[2];
    if (!readRegisters(registers, 2))
      return false;

    const uint16_t channel = registers[0] & 0x03FFu;
    out_status.frequency_khz = bandStart() + channel * channelSpacing();
    out_status.signal_level = static_cast<uint8_t>(registers[1] >> 9);
    out_status.ready = (registers[1] & 0x0080u) != 0;
    out_status.complete = (registers[0] & 0x4000u) != 0;
    out_status.seek_failed = (registers[0] & 0x2000u) != 0;
    out_status.stereo = (registers[0] & 0x0400u) != 0;
    out_status.station = (registers[1] & 0x0100u) != 0;
    out_status.rds_ready = (registers[0] & 0x8000u) != 0;
    out_status.rds_synchronized = (registers[0] & 0x1000u) != 0;
    if (out_status.complete && (_tuning || _seeking))
    {
      _registers[1] = (channel << 6) | (_registers[1] & 0x000Fu);
      _tuning = false;
      _seeking = false;
    }
    return true;
  }

  bool Rda5807m::readRds(RdsGroup& out_group) const
  {
    if (!_is_inited || !(_registers[0] & RDS_ENABLE))
      return false;

    uint16_t registers[6];
    if (!readRegisters(registers, 6) || !(registers[0] & 0x8000u))
      return false;

    for (uint8_t i = 0; i < 4; ++i)
      out_group.blocks[i] = registers[i + 2u];
    out_group.error_a = (registers[1] >> 2) & 3u;
    out_group.error_b = registers[1] & 3u;
    out_group.block_e = (registers[1] & 0x0010u) != 0;
    return true;
  }

  void Rda5807m::clearRds()
  {
    clearRtPlusTags();
    _has_rt_plus_group = false;
    _has_rt_plus_item = false;
    _rt_plus_running = false;
    _rt_plus_toggle = false;
    _rt_plus_group = 0;
    _program_id = 0;
    _station_segments = 0;
    _text_segments = 0;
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

  void Rda5807m::clearRtPlusTags()
  {
    _title_length = 0;
    _artist_length = 0;
    _has_title = false;
    _has_artist = false;
    _song_title[0] = '\0';
    _song_artist[0] = '\0';
  }

  void Rda5807m::updateRtPlusText()
  {
    _has_title = false;
    _has_artist = false;
    if (!_has_radio_text || !_rt_plus_running)
      return;

    const size_t text_length = strlen(_radio_text);
    if (_title_length && _title_start + _title_length <= text_length)
    {
      memcpy(_song_title, _radio_text + _title_start, _title_length);
      _song_title[_title_length] = '\0';
      _has_title = true;
    }
    if (_artist_length && _artist_start + _artist_length <= text_length)
    {
      memcpy(_song_artist, _radio_text + _artist_start, _artist_length);
      _song_artist[_artist_length] = '\0';
      _has_artist = true;
    }
  }

  bool Rda5807m::updateRds()
  {
    if (_tuning || _seeking)
      return false;

    RdsGroup group;
    if (!readRds(group))
      return false;

    if (group.block_e)
      return true;

    if (!_has_program_id || _program_id != group.blocks[0])
    {
      clearRds();
      _program_id = group.blocks[0];
      _has_program_id = true;
    }

    const uint16_t block_b = group.blocks[1];
    const uint8_t type = static_cast<uint8_t>(block_b >> 12);
    const bool version_b = (block_b & 0x0800u) != 0;
    const uint8_t segment = block_b & 0x000Fu;

    if (type == 3 && !version_b)
    {
      const uint8_t application_group = block_b & 0x001Fu;
      if (group.blocks[3] == 0x4BD7u && !(application_group & 1u) && application_group >= 8u)
      {
        if (!_has_rt_plus_group || _rt_plus_group != application_group)
        {
          clearRtPlusTags();
          _has_rt_plus_item = false;
        }
        _rt_plus_group = application_group;
        _has_rt_plus_group = true;
      }
      else if (_has_rt_plus_group && _rt_plus_group == application_group)
      {
        clearRtPlusTags();
        _has_rt_plus_group = false;
        _has_rt_plus_item = false;
      }
    }
    else if (_has_rt_plus_group && ((block_b >> 11) & 0x1Fu) == _rt_plus_group)
    {
      const bool toggle = (block_b & 0x0010u) != 0;
      const bool running = (block_b & 0x0008u) != 0;
      if (_has_rt_plus_item && (_rt_plus_toggle != toggle || _rt_plus_running != running))
      {
        clearRtPlusTags();
        _text_segments = 0;
        _has_radio_text = false;
        memset(_text_buffer, 0, sizeof(_text_buffer));
      }
      _has_rt_plus_item = true;
      _rt_plus_toggle = toggle;
      _rt_plus_running = running;

      if (!running)
      {
        clearRtPlusTags();
        return true;
      }

      const uint8_t types[2] = {
          static_cast<uint8_t>(((block_b & 7u) << 3) | (group.blocks[2] >> 13)),
          static_cast<uint8_t>(((group.blocks[2] & 1u) << 5) | (group.blocks[3] >> 11))};
      const uint8_t starts[2] = {
          static_cast<uint8_t>((group.blocks[2] >> 7) & 0x3Fu),
          static_cast<uint8_t>((group.blocks[3] >> 5) & 0x3Fu)};
      const uint8_t lengths[2] = {
          static_cast<uint8_t>(((group.blocks[2] >> 1) & 0x3Fu) + 1u),
          static_cast<uint8_t>((group.blocks[3] & 0x1Fu) + 1u)};
      for (uint8_t i = 0; i < 2; ++i)
      {
        if (types[i] == 1u)
        {
          _title_start = starts[i];
          _title_length = lengths[i];
        }
        else if (types[i] == 4u)
        {
          _artist_start = starts[i];
          _artist_length = lengths[i];
        }
      }
      updateRtPlusText();
    }
    else if (type == 0)
    {
      const uint8_t offset = (segment & 3u) * 2u;
      _station_buffer[offset] = static_cast<char>(group.blocks[3] >> 8);
      _station_buffer[offset + 1u] = static_cast<char>(group.blocks[3]);
      _station_segments |= 1u << (segment & 3u);
      if (_station_segments == 0x0Fu)
      {
        memcpy(_station_name, _station_buffer, sizeof(_station_buffer));
        _station_name[8] = '\0';
        _has_station_name = true;
        _station_segments = 0;
      }
    }
    else if (type == 2)
    {
      const bool text_ab = (block_b & 0x0010u) != 0;
      if (!_has_text_format || _text_ab != text_ab || _text_version_b != version_b)
      {
        if (_has_text_format)
          clearRtPlusTags();
        _text_segments = 0;
        _has_radio_text = false;
        memset(_text_buffer, 0, sizeof(_text_buffer));
        _text_ab = text_ab;
        _text_version_b = version_b;
        _has_text_format = true;
      }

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
          updateRtPlusText();
          break;
        }
      }
    }
    return true;
  }

  const char* Rda5807m::getStationName() const
  {
    return _has_station_name ? _station_name : nullptr;
  }

  const char* Rda5807m::getRadioText() const
  {
    return _has_radio_text ? _radio_text : nullptr;
  }

  const char* Rda5807m::getSongTitle() const
  {
    return _has_title ? _song_title : nullptr;
  }

  const char* Rda5807m::getSongArtist() const
  {
    return _has_artist ? _song_artist : nullptr;
  }

  bool Rda5807m::setVolume(uint8_t volume, bool mute)
  {
    if (!_is_inited || _tuning || _seeking || volume > 15u)
      return false;

    uint16_t registers[4] = {
        static_cast<uint16_t>((_registers[0] & ~0x4000u) | (mute ? 0u : 0x4000u)),
        _registers[1], _registers[2], static_cast<uint16_t>((_registers[3] & ~0x000Fu) | volume)};
    if (!writeRegisters(registers, 4))
      return false;

    _registers[0] = registers[0];
    _registers[3] = registers[3];
    return true;
  }
}  // namespace pixeler
