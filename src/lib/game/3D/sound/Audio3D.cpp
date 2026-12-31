#include "Audio3D.h"

#include <cmath>

namespace pixeler
{
  Audio3D::Audio3D(SfxPlayer& sfx_player)
      : _sfx_player{sfx_player}
  {
  }

  Audio3D::~Audio3D()
  {
    clear();
  }

  int8_t Audio3D::addSource(SFX* sfx,
                            const Vec3& pos,
                            float max_dist,
                            float min_dist,
                            uint8_t max_volume,
                            bool loop,
                            bool enable_pan)
  {
    if (!sfx)
      return -1;

    for (uint8_t i = 0; i < config3d::MAX_SOUND_SOURCES; ++i)
    {
      if (!_sources[i].enabled)
      {
        if (min_dist < 0.0f)
          min_dist = 0.0f;
        if (max_dist < min_dist + 0.1f)
          max_dist = min_dist + 0.1f;

        const uint8_t clamped_vol = (max_volume > 100) ? 100 : max_volume;
        uint8_t init_vol = 0;
        int8_t init_pan = 0;

        if (_has_listener)
        {
          const Vec3 delta = pos - _last_listener_pos;
          const float dist_sq = delta.lengthSq();
          const float max_d_sq = max_dist * max_dist;
          if (dist_sq < max_d_sq)
          {
            const float dist = sqrtf(dist_sq);
            float atten = 1.0f;
            if (dist > min_dist && max_dist > min_dist)
            {
              const float t = 1.0f - (dist - min_dist) / (max_dist - min_dist);
              atten = t * t;
            }

            init_vol = static_cast<uint8_t>(static_cast<float>(clamped_vol) * atten + 0.5f);
            if (enable_pan && dist > 0.1f)
            {
              const float dot_r = _last_listener_right.dot(delta) / dist;
              init_pan = static_cast<int8_t>(fmaxf(-100.0f, fminf(100.0f, dot_r * 100.0f)));
            }
          }
        }

        sfx->setOnRepeat(loop);
        sfx->setVolume(init_vol);
        sfx->setPan(init_pan);
        sfx->play();

        const uint16_t track_id = _sfx_player.addSFX(sfx);
        SoundSource3D& src = _sources[i];
        src.position = pos;
        src.min_dist = min_dist;
        src.max_dist = max_dist;
        src.track_id = track_id;
        src.max_volume = clamped_vol;
        src.enable_pan = enable_pan;
        src.enabled = true;
        return static_cast<int8_t>(i);
      }
    }

    delete sfx;
    return -1;
  }

  int8_t Audio3D::playOneShot(const SFX& template_sfx,
                              const Vec3& pos,
                              float max_dist,
                              float min_dist,
                              uint8_t max_volume)
  {
    return addSource(template_sfx.clone(), pos, max_dist, min_dist, max_volume, false, true);
  }

  void Audio3D::setMasterVolume(uint8_t volume)
  {
    _sfx_player.setMasterVolume(volume);
  }

  uint8_t Audio3D::getMasterVolume() const
  {
    return _sfx_player.getMasterVolume();
  }

  void Audio3D::setSourceVolume(int8_t slot, uint8_t volume)
  {
    if (slot < 0 || slot >= config3d::MAX_SOUND_SOURCES || !_sources[slot].enabled)
      return;

    _sources[slot].max_volume = (volume > 100) ? 100 : volume;
  }

  SoundSource3D* Audio3D::getSource(int8_t slot)
  {
    if (slot < 0 || slot >= config3d::MAX_SOUND_SOURCES || !_sources[slot].enabled)
      return nullptr;

    return &_sources[slot];
  }

  void Audio3D::removeSource(int8_t slot)
  {
    if (slot < 0 || slot >= config3d::MAX_SOUND_SOURCES || !_sources[slot].enabled)
      return;

    if (_sources[slot].track_id != 0)
      _sfx_player.removeSFX(_sources[slot].track_id);

    _sources[slot].track_id = 0;
    _sources[slot].enabled = false;
  }

  void Audio3D::clear()
  {
    for (uint8_t i = 0; i < config3d::MAX_SOUND_SOURCES; ++i)
    {
      if (_sources[i].enabled)
        removeSource(static_cast<int8_t>(i));
    }
  }

  void Audio3D::update(const Camera3D& listener)
  {
    const Vec3 listener_pos = listener.getPosition();
    const Vec3 listener_right = listener.getRight();
    _last_listener_pos = listener_pos;
    _last_listener_right = listener_right;
    _has_listener = true;

    for (uint8_t i = 0; i < config3d::MAX_SOUND_SOURCES; ++i)
    {
      SoundSource3D& src = _sources[i];
      if (!src.enabled || src.track_id == 0)
        continue;

      const Vec3 delta = src.position - listener_pos;
      const float dist_sq = delta.lengthSq();
      const float max_d_sq = src.max_dist * src.max_dist;

      uint8_t vol = 0;
      int8_t pan = 0;

      if (dist_sq < max_d_sq)
      {
        const float dist = sqrtf(dist_sq);
        float atten = 1.0f;

        if (dist > src.min_dist && src.max_dist > src.min_dist)
        {
          const float t = 1.0f - (dist - src.min_dist) / (src.max_dist - src.min_dist);
          atten = t * t;
        }

        vol = static_cast<uint8_t>(static_cast<float>(src.max_volume) * atten + 0.5f);

        if (src.enable_pan && dist > 0.1f)
        {
          const float dot_r = listener_right.dot(delta) / dist;
          const float pan_f = fmaxf(-100.0f, fminf(100.0f, dot_r * 100.0f));
          pan = static_cast<int8_t>(pan_f);
        }
      }

      if (!_sfx_player.setTrackSpatial(src.track_id, vol, pan))
      {
        // Одноразовий звук завершився і був автоматично видалений мікшером
        src.track_id = 0;
        src.enabled = false;
      }
    }
  }

  uint8_t Audio3D::getActiveCount() const
  {
    uint8_t cnt = 0;
    for (uint8_t i = 0; i < config3d::MAX_SOUND_SOURCES; ++i)
    {
      if (_sources[i].enabled)
        ++cnt;
    }

    return cnt;
  }
}  // namespace pixeler
