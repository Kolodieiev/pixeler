#include "SFX.h"

#include <algorithm>

#define MAX_VOLUME 100

namespace pixeler
{
  SFX::SFX(const uint8_t* data_buf, uint32_t data_size)
      : _data_buf{data_buf}, _data_size{data_size}
  {
    setVolume(50);
    _volume_scale = _target_volume_scale;
  }

  void SFX::play()
  {
    if (_data_buf && _data_size >= 2)
      _is_playing = true;

    _current_sample = 0;
    _volume_scale = _target_volume_scale;
    _pan_left_scale = _target_pan_left_scale;
    _pan_right_scale = _target_pan_right_scale;
  }

  void SFX::stop()
  {
    _is_playing = false;
  }

  int16_t SFX::getNextSample()
  {
    if (!_is_playing || !_data_buf || _current_sample + 2 > _data_size)
      return 0;

    // Посемплове згладжування гучності та стереопанорами (прибирає потріскування при швидкому обертанні камери)
    if (_volume_scale < _target_volume_scale)
      ++_volume_scale;
    else if (_volume_scale > _target_volume_scale)
      --_volume_scale;

    if (_pan_left_scale < _target_pan_left_scale)
      ++_pan_left_scale;
    else if (_pan_left_scale > _target_pan_left_scale)
      --_pan_left_scale;

    if (_pan_right_scale < _target_pan_right_scale)
      ++_pan_right_scale;
    else if (_pan_right_scale > _target_pan_right_scale)
      --_pan_right_scale;

    // Безпечне зчитування Little-Endian int16_t за будь-якого вирівнювання буфера
    int16_t raw_sample = static_cast<int16_t>(
        _data_buf[_current_sample] | (_data_buf[_current_sample + 1] << 8));

    int32_t sample = (static_cast<int32_t>(raw_sample) * _volume_scale) >> 8;

    if (std::abs(sample) < _cached_threshold)
      sample = 0;

    _current_sample += 2;

    if (_current_sample + 2 > _data_size)
    {
      if (!_on_repeat)
        _is_playing = false;
      _current_sample = 0;
    }

    return static_cast<int16_t>(sample);
  }

  void SFX::setOnRepeat(bool repeat)
  {
    _on_repeat = repeat;
  }

  bool SFX::isPlaying() const
  {
    return _is_playing;
  }

  void SFX::setVolume(uint8_t volume)
  {
    _volume_percent = std::min<uint8_t>(volume, MAX_VOLUME);
    _target_volume_scale = static_cast<uint16_t>((static_cast<uint32_t>(_volume_percent) * 256u) / MAX_VOLUME);
    if (!_is_playing)
      _volume_scale = _target_volume_scale;

    updateThreshold();
  }

  uint8_t SFX::getVolume() const
  {
    return _volume_percent;
  }

  void SFX::setPan(int8_t pan)
  {
    if (pan < -100)
      pan = -100;
    else if (pan > 100)
      pan = 100;

    _pan = pan;
    if (pan < 0)
    {
      _target_pan_left_scale = 256u;
      _target_pan_right_scale = static_cast<uint16_t>((static_cast<int32_t>(100 + pan) * 256) / 100);
    }
    else
    {
      _target_pan_left_scale = static_cast<uint16_t>((static_cast<int32_t>(100 - pan) * 256) / 100);
      _target_pan_right_scale = 256u;
    }

    if (!_is_playing)
    {
      _pan_left_scale = _target_pan_left_scale;
      _pan_right_scale = _target_pan_right_scale;
    }
  }

  uint16_t SFX::getLeftPanScale() const
  {
    return _pan_left_scale;
  }

  uint16_t SFX::getRightPanScale() const
  {
    return _pan_right_scale;
  }

  void SFX::setFiltrationLvl(uint16_t lvl)
  {
    _filtration_lvl = lvl;
    updateThreshold();
  }

  void SFX::updateThreshold()
  {
    _cached_threshold = (_target_volume_scale * _filtration_lvl) >> 8;
  }

  SFX* SFX::clone() const
  {
    SFX* copy = new SFX(*this);
    if (!copy)
    {
      log_e("Помилка клонування звукової доріжки");
      esp_restart();
    }
    return copy;
  }
}  // namespace pixeler
