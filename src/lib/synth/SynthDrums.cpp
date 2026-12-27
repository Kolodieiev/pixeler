#include "SynthInternal.h"

static constexpr float DRUM_BUS_GAIN{0.62f};
static constexpr float DRUM_CLAP_BURST_SEC{0.011f};

static constexpr float DRUM_PAN_TABLE[pixeler::SYNTH_DRUM_COUNT]{0.0f, 0.0f, -0.28f, -0.35f, 0.24f, -0.38f, 0.38f, 0.30f};

static constexpr uint8_t DRUM_KICK{1u << static_cast<uint8_t>(pixeler::DrumType::KICK)};
static constexpr uint8_t DRUM_SNARE{1u << static_cast<uint8_t>(pixeler::DrumType::SNARE)};
static constexpr uint8_t DRUM_CLOSED_HAT{1u << static_cast<uint8_t>(pixeler::DrumType::CLOSED_HAT)};
static constexpr uint8_t DRUM_OPEN_HAT{1u << static_cast<uint8_t>(pixeler::DrumType::OPEN_HAT)};
static constexpr uint8_t DRUM_CLAP{1u << static_cast<uint8_t>(pixeler::DrumType::CLAP)};
static constexpr uint8_t DRUM_TOM_LOW{1u << static_cast<uint8_t>(pixeler::DrumType::TOM_LOW)};
static constexpr uint8_t DRUM_TOM_HIGH{1u << static_cast<uint8_t>(pixeler::DrumType::TOM_HIGH)};
static constexpr uint8_t DRUM_COWBELL{1u << static_cast<uint8_t>(pixeler::DrumType::COWBELL)};
static constexpr uint8_t DRUM_PRESET_COUNT{6u};
static constexpr uint8_t DRUM_PRESET_LENGTH{16u};

static constexpr uint8_t DRUM_PRESET_MASKS[DRUM_PRESET_COUNT][DRUM_PRESET_LENGTH]{
    {DRUM_KICK, 0u, DRUM_OPEN_HAT, 0u, DRUM_KICK | DRUM_CLAP, 0u, DRUM_OPEN_HAT, DRUM_CLOSED_HAT,
     DRUM_KICK, 0u, DRUM_OPEN_HAT, 0u, DRUM_KICK | DRUM_CLAP, 0u, DRUM_OPEN_HAT, DRUM_CLOSED_HAT},
    {DRUM_KICK | DRUM_CLOSED_HAT, 0u, DRUM_CLOSED_HAT, 0u, DRUM_SNARE | DRUM_CLOSED_HAT, 0u, DRUM_CLOSED_HAT, DRUM_KICK,
     DRUM_CLOSED_HAT, 0u, DRUM_KICK | DRUM_CLOSED_HAT, 0u, DRUM_SNARE | DRUM_CLOSED_HAT, 0u, DRUM_OPEN_HAT, 0u},
    {DRUM_KICK | DRUM_CLOSED_HAT, 0u, DRUM_CLOSED_HAT, 0u, DRUM_SNARE | DRUM_CLOSED_HAT, 0u, DRUM_CLOSED_HAT, DRUM_SNARE,
     DRUM_CLOSED_HAT, DRUM_SNARE, DRUM_KICK | DRUM_CLOSED_HAT, 0u, DRUM_SNARE | DRUM_CLOSED_HAT, 0u, DRUM_OPEN_HAT, DRUM_CLOSED_HAT},
    {DRUM_KICK | DRUM_CLOSED_HAT, DRUM_CLOSED_HAT, DRUM_OPEN_HAT, DRUM_CLOSED_HAT, DRUM_KICK | DRUM_CLAP | DRUM_CLOSED_HAT, DRUM_CLOSED_HAT, DRUM_OPEN_HAT, DRUM_CLOSED_HAT,
     DRUM_KICK | DRUM_CLOSED_HAT, DRUM_CLOSED_HAT, DRUM_OPEN_HAT, DRUM_TOM_LOW, DRUM_KICK | DRUM_CLAP | DRUM_CLOSED_HAT, DRUM_CLOSED_HAT, DRUM_OPEN_HAT, DRUM_TOM_HIGH},
    {DRUM_KICK | DRUM_CLOSED_HAT, 0u, DRUM_CLOSED_HAT, 0u, DRUM_SNARE | DRUM_CLAP | DRUM_CLOSED_HAT, 0u, DRUM_CLOSED_HAT, 0u,
     DRUM_KICK | DRUM_CLOSED_HAT, 0u, DRUM_KICK | DRUM_CLOSED_HAT, 0u, DRUM_SNARE | DRUM_CLAP | DRUM_CLOSED_HAT, DRUM_TOM_HIGH, DRUM_TOM_LOW, DRUM_OPEN_HAT},
    {DRUM_KICK | DRUM_CLOSED_HAT, DRUM_CLOSED_HAT, DRUM_CLOSED_HAT, DRUM_COWBELL, DRUM_SNARE | DRUM_CLAP | DRUM_CLOSED_HAT, DRUM_CLOSED_HAT, DRUM_KICK | DRUM_CLOSED_HAT, DRUM_CLOSED_HAT,
     DRUM_CLOSED_HAT, DRUM_CLOSED_HAT, DRUM_KICK | DRUM_CLOSED_HAT, DRUM_COWBELL, DRUM_SNARE | DRUM_CLAP | DRUM_CLOSED_HAT, DRUM_CLOSED_HAT, DRUM_OPEN_HAT, DRUM_CLOSED_HAT}};

static constexpr uint8_t DRUM_PRESET_ACCENTS[DRUM_PRESET_COUNT][DRUM_PRESET_LENGTH]{
    {DRUM_KICK, 0u, 0u, 0u, DRUM_CLAP, 0u, 0u, 0u, 0u, 0u, 0u, 0u, DRUM_CLAP},
    {DRUM_KICK, 0u, 0u, 0u, DRUM_SNARE, 0u, 0u, 0u, 0u, 0u, 0u, 0u, DRUM_SNARE},
    {DRUM_KICK, 0u, 0u, 0u, DRUM_SNARE, 0u, 0u, 0u, 0u, 0u, 0u, 0u, DRUM_SNARE},
    {DRUM_KICK, 0u, 0u, 0u, DRUM_KICK, 0u, 0u, 0u, DRUM_KICK, 0u, 0u, 0u, DRUM_KICK},
    {0u, 0u, 0u, 0u, DRUM_SNARE, 0u, 0u, 0u, 0u, 0u, 0u, 0u, DRUM_SNARE},
    {DRUM_KICK, 0u, 0u, 0u, DRUM_SNARE, 0u, 0u, 0u, 0u, 0u, 0u, 0u, DRUM_SNARE}};

namespace pixeler
{
  void SynthGenerator::triggerDrum(DrumType drum, float velocity)
  {
    const uint8_t idx = static_cast<uint8_t>(drum);
    if (idx >= SYNTH_DRUM_COUNT || std::isnan(velocity) || std::isinf(velocity))
      return;

    const float vel = synthClampFloat(velocity, 0.05f, 1.5f);
    __pushCmd(SYNTH_CMD_DRUM_TRIGGER, idx, 0u, vel);
  }

  void SynthGenerator::setDrumEnabled(bool enabled)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.drum_enabled = enabled;
    portEXIT_CRITICAL(&_state_mux);
  }

  bool SynthGenerator::isDrumEnabled() const
  {
    portENTER_CRITICAL(&_state_mux);
    const bool enabled = (_is_inited && _dsp) ? _dsp->target.drum_enabled : false;
    portEXIT_CRITICAL(&_state_mux);
    return enabled;
  }

  void SynthGenerator::setDrumRecord(bool enabled)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.drum_record = enabled;
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setDrumLength(uint8_t steps)
  {
    uint8_t clamped = steps;
    if (clamped < 1u)
      clamped = 1u;
    else if (clamped > SYNTH_MAX_SEQ_STEPS)
      clamped = SYNTH_MAX_SEQ_STEPS;

    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.drum_len = clamped;
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setDrumVolume(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.drum_vol, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setDrumSendToFx(bool enabled)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.drum_send_to_fx = enabled;
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setDrumTrackVolume(DrumType drum, float norm)
  {
    const uint8_t idx = static_cast<uint8_t>(drum);
    if (idx >= SYNTH_DRUM_COUNT)
      return;

    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.drum_track_vol[idx], norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setDrumTrackTune(DrumType drum, float norm)
  {
    const uint8_t idx = static_cast<uint8_t>(drum);
    if (idx >= SYNTH_DRUM_COUNT || std::isnan(norm) || std::isinf(norm))
      return;

    const float shaped = synthApplyCenterDeadzone(synthClampFloat(norm, 0.0f, 1.0f));
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.drum_track_tune[idx], shaped);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setDrumTrackDecay(DrumType drum, float norm)
  {
    const uint8_t idx = static_cast<uint8_t>(drum);
    if (idx >= SYNTH_DRUM_COUNT)
      return;

    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.drum_track_decay[idx], norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setDrumTrackMute(DrumType drum, bool muted)
  {
    const uint8_t idx = static_cast<uint8_t>(drum);
    if (idx >= SYNTH_DRUM_COUNT)
      return;

    const uint8_t bit = static_cast<uint8_t>(1u << idx);
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
    {
      if (muted)
        _dsp->target.drum_mute_mask |= bit;
      else
        _dsp->target.drum_mute_mask = static_cast<uint8_t>(_dsp->target.drum_mute_mask & ~bit);
    }
    portEXIT_CRITICAL(&_state_mux);
  }

  bool SynthGenerator::setDrumStep(uint8_t step, DrumType drum, bool active, bool accent)
  {
    const uint8_t idx = static_cast<uint8_t>(drum);
    if (step >= SYNTH_MAX_SEQ_STEPS || idx >= SYNTH_DRUM_COUNT)
      return false;

    const uint8_t bit = static_cast<uint8_t>(1u << idx);
    bool ok{false};

    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
    {
      SynthDrumStep& ds = _dsp->drum_steps[step];
      if (active)
      {
        ds.mask |= bit;
        if (accent)
          ds.accent_mask |= bit;
        else
          ds.accent_mask = static_cast<uint8_t>(ds.accent_mask & ~bit);
      }
      else
      {
        ds.mask = static_cast<uint8_t>(ds.mask & ~bit);
        ds.accent_mask = static_cast<uint8_t>(ds.accent_mask & ~bit);
      }
      ok = true;
    }
    portEXIT_CRITICAL(&_state_mux);

    return ok;
  }

  bool SynthGenerator::toggleDrumStep(uint8_t step, DrumType drum)
  {
    const uint8_t idx = static_cast<uint8_t>(drum);
    if (step >= SYNTH_MAX_SEQ_STEPS || idx >= SYNTH_DRUM_COUNT)
      return false;

    const uint8_t bit = static_cast<uint8_t>(1u << idx);
    bool ok{false};

    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
    {
      SynthDrumStep& ds = _dsp->drum_steps[step];
      if ((ds.mask & bit) != 0u)
      {
        ds.mask = static_cast<uint8_t>(ds.mask & ~bit);
        ds.accent_mask = static_cast<uint8_t>(ds.accent_mask & ~bit);
      }
      else
      {
        ds.mask |= bit;
      }
      ok = true;
    }
    portEXIT_CRITICAL(&_state_mux);

    return ok;
  }

  void SynthGenerator::clearDrumTrack(DrumType drum)
  {
    const uint8_t idx = static_cast<uint8_t>(drum);
    if (idx >= SYNTH_DRUM_COUNT)
      return;

    const uint8_t inv_bit = static_cast<uint8_t>(~(1u << idx));
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
    {
      for (uint32_t s{0u}; s < SYNTH_MAX_SEQ_STEPS; ++s)
      {
        _dsp->drum_steps[s].mask &= inv_bit;
        _dsp->drum_steps[s].accent_mask &= inv_bit;
      }
    }
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::clearDrumPattern()
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      memset(_dsp->drum_steps, 0, sizeof(_dsp->drum_steps));
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::loadDrumPreset(uint8_t preset_idx)
  {
    portENTER_CRITICAL(&_state_mux);
    if (!_is_inited || !_dsp)
    {
      portEXIT_CRITICAL(&_state_mux);
      return;
    }

    memset(_dsp->drum_steps, 0, sizeof(_dsp->drum_steps));
    _dsp->target.drum_len = DRUM_PRESET_LENGTH;

    const uint8_t idx = preset_idx % DRUM_PRESET_COUNT;
    for (uint8_t i{0u}; i < DRUM_PRESET_LENGTH; ++i)
    {
      _dsp->drum_steps[i].mask = DRUM_PRESET_MASKS[idx][i];
      _dsp->drum_steps[i].accent_mask = DRUM_PRESET_ACCENTS[idx][i];
    }

    portEXIT_CRITICAL(&_state_mux);
  }

  uint8_t SynthGenerator::getDrumStepMask(uint8_t step) const
  {
    if (step >= SYNTH_MAX_SEQ_STEPS)
      return 0u;

    portENTER_CRITICAL(&_state_mux);
    const uint8_t mask = (_is_inited && _dsp) ? _dsp->drum_steps[step].mask : 0u;
    portEXIT_CRITICAL(&_state_mux);
    return mask;
  }

  uint8_t SynthGenerator::getDrumStepAccentMask(uint8_t step) const
  {
    if (step >= SYNTH_MAX_SEQ_STEPS)
      return 0u;

    portENTER_CRITICAL(&_state_mux);
    const uint8_t mask = (_is_inited && _dsp) ? _dsp->drum_steps[step].accent_mask : 0u;
    portEXIT_CRITICAL(&_state_mux);
    return mask;
  }

  uint8_t SynthGenerator::getCurrentDrumStep() const
  {
    portENTER_CRITICAL(&_state_mux);
    const uint8_t step = (_is_inited && _dsp) ? _dsp->snap_drum_step : 0u;
    portEXIT_CRITICAL(&_state_mux);
    return step;
  }

  void SynthGenerator::__triggerDrum(uint8_t drum_idx, float vel)
  {
    if (drum_idx >= SYNTH_DRUM_COUNT)
      return;

    DspState& dsp = *_dsp;
    const SynthTargetParams& tgt = dsp.block_tgt;
    const float sr_f = static_cast<float>(_sample_rate);
    const float track_vol = tgt.drum_track_vol[drum_idx];
    if (track_vol <= SYNTH_EFFECT_OFF_THRESHOLD)
      return;

    // Закритий хет миттєво приглушує відкритий (Hi-Hat Choke)
    if (drum_idx == static_cast<uint8_t>(DrumType::CLOSED_HAT))
    {
      SynthDrumVoice& oh = dsp.drums[static_cast<uint8_t>(DrumType::OPEN_HAT)];
      if (oh.active)
        oh.decay_mult = synthCalcExpDecayMult(0.004f, sr_f);
    }

    SynthDrumVoice& dv = dsp.drums[drum_idx];
    const float tune_norm = tgt.drum_track_tune[drum_idx];
    const float decay_norm = tgt.drum_track_decay[drum_idx];
    const float tune_mult = powf(2.0f, (tune_norm - 0.5f) * 2.0f);

    dv.phase = 0.0f;
    dv.phase2 = 0.0f;
    dv.env = 1.0f;
    dv.pitch_env = 1.0f;
    dv.click_env = 1.0f;
    dv.hp_state = 0.0f;
    dv.hp_prev_in = 0.0f;
    dv.lp_state = 0.0f;
    dv.vel = synthClampFloat(vel, 0.05f, 1.5f) * track_vol;
    dv.tune_mult = tune_mult;
    dv.clap_timer = 0.0f;
    dv.clap_bursts = 0u;
    dv.active = true;

    const DrumType type = static_cast<DrumType>(drum_idx);
    if (type == DrumType::KICK)
    {
      const float decay_sec = 0.08f + 0.52f * (decay_norm * decay_norm);
      dv.decay_mult = synthCalcExpDecayMult(decay_sec, sr_f);
      dv.pitch_decay_mult = synthCalcExpDecayMult(0.032f, sr_f);
    }
    else if (type == DrumType::SNARE)
    {
      const float decay_sec = 0.06f + 0.34f * (decay_norm * decay_norm);
      dv.decay_mult = synthCalcExpDecayMult(decay_sec, sr_f);
      dv.pitch_decay_mult = synthCalcExpDecayMult(0.045f, sr_f);
    }
    else if (type == DrumType::CLOSED_HAT)
    {
      const float decay_sec = 0.020f + 0.095f * (decay_norm * decay_norm);
      dv.decay_mult = synthCalcExpDecayMult(decay_sec, sr_f);
      dv.pitch_decay_mult = 0.0f;
    }
    else if (type == DrumType::OPEN_HAT)
    {
      const float decay_sec = 0.14f + 0.56f * (decay_norm * decay_norm);
      dv.decay_mult = synthCalcExpDecayMult(decay_sec, sr_f);
      dv.pitch_decay_mult = 0.0f;
    }
    else if (type == DrumType::CLAP)
    {
      const float decay_sec = 0.09f + 0.34f * (decay_norm * decay_norm);
      dv.decay_mult = synthCalcExpDecayMult(decay_sec, sr_f);
      dv.pitch_decay_mult = synthCalcExpDecayMult(0.015f, sr_f);
      dv.clap_timer = DRUM_CLAP_BURST_SEC * sr_f;
      dv.clap_bursts = 3u;
    }
    else if (type == DrumType::TOM_LOW)
    {
      const float decay_sec = 0.10f + 0.48f * (decay_norm * decay_norm);
      dv.decay_mult = synthCalcExpDecayMult(decay_sec, sr_f);
      dv.pitch_decay_mult = synthCalcExpDecayMult(0.045f, sr_f);
    }
    else if (type == DrumType::TOM_HIGH)
    {
      const float decay_sec = 0.08f + 0.38f * (decay_norm * decay_norm);
      dv.decay_mult = synthCalcExpDecayMult(decay_sec, sr_f);
      dv.pitch_decay_mult = synthCalcExpDecayMult(0.038f, sr_f);
    }
    else
    {
      const float decay_sec = 0.07f + 0.35f * (decay_norm * decay_norm);
      dv.decay_mult = synthCalcExpDecayMult(decay_sec, sr_f);
      dv.pitch_decay_mult = synthCalcExpDecayMult(0.018f, sr_f);
    }
  }

  void SynthGenerator::__renderDrums(float* out_l, float* out_r, uint32_t frames)
  {
    DspState& dsp = *_dsp;
    memset(out_l, 0, frames * sizeof(float));
    memset(out_r, 0, frames * sizeof(float));

    const float level = dsp.smooth_drum_vol * DRUM_BUS_GAIN;
    const float drum_gain = (level <= SYNTH_EFFECT_OFF_THRESHOLD) ? 0.0f : level;
    if (drum_gain == 0.0f)
    {
      bool active{false};
      for (uint32_t d{0u}; d < SYNTH_DRUM_COUNT; ++d)
        active |= dsp.drums[d].active;

      if (!active)
        return;
    }

    const float sr_f = static_cast<float>(_sample_rate);
    const float inv_sr = dsp.inv_sample_rate;
    const float max_freq = dsp.max_freq_hz;
    const float click_decay = dsp.drum_click_decay;
    const float clap_burst_samples = DRUM_CLAP_BURST_SEC * sr_f;
    const float* sine_lut = dsp.sine_lut;
    uint32_t noise_state = dsp.noise_state;

    for (uint32_t d{0u}; d < SYNTH_DRUM_COUNT; ++d)
    {
      SynthDrumVoice& dv = dsp.drums[d];
      if (!dv.active)
        continue;

      const DrumType type = static_cast<DrumType>(d);
      const float pan = DRUM_PAN_TABLE[d];
      const float gain_l = dv.vel * drum_gain * (0.7071f - 0.2929f * pan);
      const float gain_r = dv.vel * drum_gain * (0.7071f + 0.2929f * pan);

      float phase = dv.phase;
      float phase2 = dv.phase2;
      float env = dv.env;
      float pitch_env = dv.pitch_env;
      float click_env = dv.click_env;
      float hp_state = dv.hp_state;
      float hp_prev_in = dv.hp_prev_in;
      float lp_state = dv.lp_state;
      float clap_timer = dv.clap_timer;
      uint8_t clap_bursts = dv.clap_bursts;
      const float tune = dv.tune_mult;
      const float decay_m = dv.decay_mult;
      const float p_decay_m = dv.pitch_decay_mult;

      switch (type)
      {
        case DrumType::KICK:
        {
          const float click_inc = 1400.0f * inv_sr;
          for (uint32_t s{0u}; s < frames; ++s)
          {
            const float freq = synthClampFloat((46.0f + 135.0f * pitch_env * pitch_env) * tune, SYNTH_MIN_FREQ_HZ, max_freq);
            const float body = synthSampleSineLut(sine_lut, phase);
            const float click = synthSampleSineLut(sine_lut, phase2) * click_env * 0.28f;
            const float sample = synthFastTanh((body * env + click) * 1.45f);

            phase += freq * inv_sr;
            if (phase >= 1.0f)
              phase -= 1.0f;

            phase2 += click_inc;
            if (phase2 >= 1.0f)
              phase2 -= 1.0f;

            pitch_env *= p_decay_m;
            click_env *= click_decay;

            out_l[s] += sample * gain_l;
            out_r[s] += sample * gain_r;

            env *= decay_m;
            if (env <= SYNTH_ENV_SILENCE_THRESHOLD)
            {
              env = 0.0f;
              dv.active = false;
              break;
            }
          }
          break;
        }

        case DrumType::SNARE:
        {
          for (uint32_t s{0u}; s < frames; ++s)
          {
            const float body_freq = synthClampFloat((175.0f + 95.0f * pitch_env) * tune, SYNTH_MIN_FREQ_HZ, max_freq);
            const float body = synthSampleSineLut(sine_lut, phase) * pitch_env * 0.65f;
            const float noise = static_cast<float>(static_cast<int32_t>(synthNextXorshift(noise_state))) * SYNTH_INV_INT32_MAX_F;
            hp_state = 0.78f * (hp_state + noise - hp_prev_in);
            hp_prev_in = noise;
            const float sample = synthFastTanh((body + hp_state * 0.95f) * env * 1.25f);

            phase += body_freq * inv_sr;
            if (phase >= 1.0f)
              phase -= 1.0f;

            pitch_env *= p_decay_m;

            out_l[s] += sample * gain_l;
            out_r[s] += sample * gain_r;

            env *= decay_m;
            if (env <= SYNTH_ENV_SILENCE_THRESHOLD)
            {
              env = 0.0f;
              dv.active = false;
              break;
            }
          }
          break;
        }

        case DrumType::CLOSED_HAT:
        case DrumType::OPEN_HAT:
        {
          const float inc1 = synthClampFloat(3150.0f * tune, 500.0f, max_freq) * inv_sr;
          const float inc2 = synthClampFloat(4680.0f * tune, 700.0f, max_freq) * inv_sr;
          for (uint32_t s{0u}; s < frames; ++s)
          {
            const float noise = static_cast<float>(static_cast<int32_t>(synthNextXorshift(noise_state))) * SYNTH_INV_INT32_MAX_F;
            const float sq1 = (phase < 0.5f) ? 1.0f : -1.0f;
            const float sq2 = (phase2 < 0.5f) ? 1.0f : -1.0f;
            const float metal = (sq1 * sq2) * 0.35f + noise * 0.65f;
            hp_state = 0.86f * (hp_state + metal - hp_prev_in);
            hp_prev_in = metal;
            const float sample = hp_state * env * 0.80f;

            phase += inc1;
            if (phase >= 1.0f)
              phase -= 1.0f;

            phase2 += inc2;
            if (phase2 >= 1.0f)
              phase2 -= 1.0f;

            out_l[s] += sample * gain_l;
            out_r[s] += sample * gain_r;

            env *= decay_m;
            if (env <= SYNTH_ENV_SILENCE_THRESHOLD)
            {
              env = 0.0f;
              dv.active = false;
              break;
            }
          }
          break;
        }

        case DrumType::CLAP:
        {
          for (uint32_t s{0u}; s < frames; ++s)
          {
            const float noise = static_cast<float>(static_cast<int32_t>(synthNextXorshift(noise_state))) * SYNTH_INV_INT32_MAX_F;
            hp_state = 0.72f * (hp_state + noise - hp_prev_in);
            hp_prev_in = noise;
            lp_state += (hp_state - lp_state) * 0.42f;

            if (clap_bursts > 0u)
            {
              clap_timer -= 1.0f;
              if (clap_timer <= 0.0f)
              {
                --clap_bursts;
                clap_timer = clap_burst_samples;
                pitch_env = 1.0f;
              }
            }

            const float burst_env = (clap_bursts > 0u) ? pitch_env : env;
            const float sample = synthFastTanh(lp_state * burst_env * 1.6f) * 0.85f;
            pitch_env *= p_decay_m;

            out_l[s] += sample * gain_l;
            out_r[s] += sample * gain_r;

            if (clap_bursts == 0u)
            {
              env *= decay_m;
              if (env <= SYNTH_ENV_SILENCE_THRESHOLD)
              {
                env = 0.0f;
                dv.active = false;
                break;
              }
            }
          }
          break;
        }

        case DrumType::TOM_LOW:
        case DrumType::TOM_HIGH:
        {
          const float base_hz = (type == DrumType::TOM_LOW) ? 74.0f : 128.0f;
          const float sweep_hz = (type == DrumType::TOM_LOW) ? 62.0f : 96.0f;
          const float click_inc = 1100.0f * inv_sr;
          for (uint32_t s{0u}; s < frames; ++s)
          {
            const float freq = synthClampFloat((base_hz + sweep_hz * pitch_env) * tune, SYNTH_MIN_FREQ_HZ, max_freq);
            const float body = synthSampleSineLut(sine_lut, phase);
            const float click = synthSampleSineLut(sine_lut, phase2) * click_env * 0.16f;
            const float sample = synthFastTanh((body + click) * env * 1.15f);

            phase += freq * inv_sr;
            if (phase >= 1.0f)
              phase -= 1.0f;

            phase2 += click_inc;
            if (phase2 >= 1.0f)
              phase2 -= 1.0f;

            pitch_env *= p_decay_m;
            click_env *= click_decay;

            out_l[s] += sample * gain_l;
            out_r[s] += sample * gain_r;

            env *= decay_m;
            if (env <= SYNTH_ENV_SILENCE_THRESHOLD)
            {
              env = 0.0f;
              dv.active = false;
              break;
            }
          }
          break;
        }

        default:
        {
          const float inc1 = synthClampFloat(540.0f * tune, SYNTH_MIN_FREQ_HZ, max_freq) * inv_sr;
          const float inc2 = synthClampFloat(800.0f * tune, SYNTH_MIN_FREQ_HZ, max_freq) * inv_sr;
          for (uint32_t s{0u}; s < frames; ++s)
          {
            const float sq1 = (phase < 0.5f) ? 1.0f : -1.0f;
            const float sq2 = (phase2 < 0.5f) ? 1.0f : -1.0f;
            const float raw = (sq1 + sq2) * 0.5f;
            hp_state = 0.65f * (hp_state + raw - hp_prev_in);
            hp_prev_in = raw;
            lp_state += (hp_state - lp_state) * 0.32f;
            const float shaped_env = env * 0.72f + pitch_env * 0.28f;
            const float sample = lp_state * shaped_env * 0.85f;

            phase += inc1;
            if (phase >= 1.0f)
              phase -= 1.0f;

            phase2 += inc2;
            if (phase2 >= 1.0f)
              phase2 -= 1.0f;

            pitch_env *= p_decay_m;

            out_l[s] += sample * gain_l;
            out_r[s] += sample * gain_r;

            env *= decay_m;
            if (env <= SYNTH_ENV_SILENCE_THRESHOLD)
            {
              env = 0.0f;
              dv.active = false;
              break;
            }
          }
          break;
        }
      }

      dv.phase = phase;
      dv.phase2 = phase2;
      dv.env = env;
      dv.pitch_env = synthFlushDenormal(pitch_env);
      dv.click_env = synthFlushDenormal(click_env);
      dv.hp_state = synthFlushDenormal(hp_state);
      dv.hp_prev_in = synthFlushDenormal(hp_prev_in);
      dv.lp_state = synthFlushDenormal(lp_state);
      dv.clap_timer = clap_timer;
      dv.clap_bursts = clap_bursts;
    }

    dsp.noise_state = noise_state;
  }
}  // namespace pixeler
