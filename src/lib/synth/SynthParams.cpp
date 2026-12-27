#include "SynthInternal.h"

namespace pixeler
{
  void SynthGenerator::noteOn()
  {
    __pushCmd(SYNTH_CMD_NOTE_ON_BASE, 0u, SYNTH_MIDI_NOTE_NONE, 0.0f);
  }

  void SynthGenerator::noteOn(uint8_t note_id, float freq_hz)
  {
    if (std::isnan(freq_hz) || std::isinf(freq_hz))
      return;

    portENTER_CRITICAL(&_state_mux);
    if (!_is_inited || !_dsp)
    {
      portEXIT_CRITICAL(&_state_mux);
      return;
    }
    const float max_freq = _dsp->max_freq_hz;
    portEXIT_CRITICAL(&_state_mux);

    const float clamped = synthClampFloat(freq_hz, SYNTH_MIN_FREQ_HZ, max_freq);
    __pushCmd(SYNTH_CMD_NOTE_ON, note_id, synthFreqToMidi(clamped), clamped);
  }

  void SynthGenerator::noteOnMidi(uint8_t midi_note)
  {
    const uint8_t clamped = (midi_note > 127u) ? 127u : midi_note;

    portENTER_CRITICAL(&_state_mux);
    if (!_is_inited || !_dsp)
    {
      portEXIT_CRITICAL(&_state_mux);
      return;
    }
    const ScaleType scale = _dsp->target.scale_type;
    const uint8_t root = _dsp->target.scale_root;
    const float max_freq = _dsp->max_freq_hz;
    portEXIT_CRITICAL(&_state_mux);

    const uint8_t snapped = synthSnapMidiToScale(clamped, scale, root);
    const float freq_hz = synthClampFloat(synthMidiToFreq(snapped), SYNTH_MIN_FREQ_HZ, max_freq);
    __pushCmd(SYNTH_CMD_NOTE_ON, clamped, snapped, freq_hz);
  }

  void SynthGenerator::setNoteLevel(uint8_t note_id, float level)
  {
    if (!std::isfinite(level))
      return;

    __pushCmd(SYNTH_CMD_NOTE_LEVEL, note_id, SYNTH_MIDI_NOTE_NONE, synthClampFloat(level, 0.0f, 1.0f));
  }

  void SynthGenerator::setNoteTimbre(uint8_t note_id, NoteTimbre timbre)
  {
    if (static_cast<uint8_t>(timbre) >= static_cast<uint8_t>(NoteTimbre::COUNT))
      return;

    __pushCmd(SYNTH_CMD_NOTE_TIMBRE, note_id, static_cast<uint8_t>(timbre), 0.0f);
  }

  void SynthGenerator::noteOff()
  {
    __pushCmd(SYNTH_CMD_NOTE_OFF, 0u, SYNTH_MIDI_NOTE_NONE, 0.0f);
  }

  void SynthGenerator::noteOff(uint8_t note_id)
  {
    __pushCmd(SYNTH_CMD_NOTE_OFF, note_id, SYNTH_MIDI_NOTE_NONE, 0.0f);
  }

  void SynthGenerator::noteOffMidi(uint8_t midi_note)
  {
    const uint8_t clamped = (midi_note > 127u) ? 127u : midi_note;
    __pushCmd(SYNTH_CMD_NOTE_OFF, clamped, SYNTH_MIDI_NOTE_NONE, 0.0f);
  }

  void SynthGenerator::allNotesOff()
  {
    __pushCmd(SYNTH_CMD_ALL_NOTES_OFF, 0u, SYNTH_MIDI_NOTE_NONE, 0.0f);
  }

  void SynthGenerator::stopAllSound()
  {
    __pushCmd(SYNTH_CMD_STOP_ALL_SOUND, 0u, SYNTH_MIDI_NOTE_NONE, 0.0f);
  }

  void SynthGenerator::setFrequency(float freq_hz)
  {
    if (std::isnan(freq_hz) || std::isinf(freq_hz))
      return;

    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
    {
      const float clamped = synthClampFloat(freq_hz, SYNTH_MIN_FREQ_HZ, _dsp->max_freq_hz);
      if (fabsf(clamped - _dsp->target.base_freq_hz) >= 0.05f)
        _dsp->target.base_freq_hz = clamped;
    }
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setWaveType(WaveType type)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.wave_type = type;
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setOctaveShift(int8_t octaves)
  {
    int8_t clamped = octaves;
    if (clamped < -3)
      clamped = -3;
    else if (clamped > 3)
      clamped = 3;

    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.octave_shift = clamped;
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setDetune(float norm)
  {
    if (std::isnan(norm) || std::isinf(norm))
      return;

    const float shaped = synthApplyCenterDeadzone(synthClampFloat(norm, 0.0f, 1.0f));
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.detune, shaped);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setPulseWidth(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.pulse_width, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setSubOscLevel(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.sub_osc_level, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setNoiseLevel(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.noise_level, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setStereoSpread(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.stereo_spread, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setMonoMode(bool mono)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.mono_mode = mono;
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setGlide(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.glide, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setScale(ScaleType scale, uint8_t root_note)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
    {
      _dsp->target.scale_type = scale;
      _dsp->target.scale_root = static_cast<uint8_t>(root_note % 12u);
    }
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::loadSynthPreset(uint8_t preset_idx)
  {
    portENTER_CRITICAL(&_state_mux);
    if (!_is_inited || !_dsp)
    {
      portEXIT_CRITICAL(&_state_mux);
      return;
    }

    SynthTargetParams& t = _dsp->target;
    const uint8_t idx = static_cast<uint8_t>(preset_idx % 8u);

    t.detune = 0.5f;
    t.pulse_width = 0.5f;
    t.sub_osc_level = 0.0f;
    t.noise_level = 0.0f;
    t.stereo_spread = 0.25f;
    t.glide = 0.0f;
    t.lfo_target = LfoTarget::OFF;
    t.lfo_wave = LfoWave::SINE;
    t.lfo_rate = 0.35f;
    t.lfo_depth = 0.0f;
    t.drive = 0.0f;
    t.bitcrush = 0.0f;
    t.chorus_mix = 0.0f;
    t.delay_mix = 0.0f;
    t.reverb_mix = 0.0f;
    t.mono_mode = false;

    if (idx == 0u)
    {
      t.wave_type = WaveType::SAW;
      t.filter_type = FilterType::LOW_PASS;
      t.cutoff = 0.85f;
      t.resonance = 0.0f;
      t.filter_env = 0.5f;
      t.attack = 0.02f;
      t.decay = 0.25f;
      t.sustain = 0.75f;
      t.release = 0.20f;
    }
    else if (idx == 1u)
    {
      t.wave_type = WaveType::SUPERSAW;
      t.pulse_width = 0.45f;
      t.sub_osc_level = 0.25f;
      t.stereo_spread = 0.70f;
      t.filter_type = FilterType::LOW_PASS;
      t.cutoff = 0.52f;
      t.resonance = 0.12f;
      t.filter_env = 0.62f;
      t.attack = 0.48f;
      t.decay = 0.55f;
      t.sustain = 0.80f;
      t.release = 0.58f;
      t.chorus_mix = 0.45f;
      t.reverb_room = 0.72f;
      t.reverb_damp = 0.45f;
      t.reverb_mix = 0.38f;
    }
    else if (idx == 2u)
    {
      t.wave_type = WaveType::SAW;
      t.sub_osc_level = 0.35f;
      t.mono_mode = true;
      t.glide = 0.28f;
      t.filter_type = FilterType::LOW_PASS;
      t.cutoff = 0.30f;
      t.resonance = 0.68f;
      t.filter_env = 0.84f;
      t.attack = 0.01f;
      t.decay = 0.34f;
      t.sustain = 0.18f;
      t.release = 0.14f;
      t.drive = 0.32f;
    }
    else if (idx == 3u)
    {
      t.wave_type = WaveType::PULSE;
      t.pulse_width = 0.28f;
      t.stereo_spread = 0.45f;
      t.filter_type = FilterType::LOW_PASS;
      t.cutoff = 0.38f;
      t.resonance = 0.20f;
      t.filter_env = 0.80f;
      t.attack = 0.0f;
      t.decay = 0.28f;
      t.sustain = 0.05f;
      t.release = 0.22f;
      t.delay_time = 0.34f;
      t.delay_feedback = 0.40f;
      t.delay_mix = 0.30f;
      t.delay_ping_pong = true;
    }
    else if (idx == 4u)
    {
      t.wave_type = WaveType::SQUARE;
      t.filter_type = FilterType::BYPASS;
      t.cutoff = 1.0f;
      t.resonance = 0.0f;
      t.filter_env = 0.5f;
      t.attack = 0.0f;
      t.decay = 0.22f;
      t.sustain = 0.50f;
      t.release = 0.10f;
      t.bitcrush = 0.18f;
    }
    else if (idx == 5u)
    {
      t.wave_type = WaveType::SUPERSAW;
      t.pulse_width = 0.65f;
      t.stereo_spread = 0.85f;
      t.filter_type = FilterType::LOW_PASS;
      t.cutoff = 0.78f;
      t.resonance = 0.10f;
      t.filter_env = 0.60f;
      t.attack = 0.03f;
      t.decay = 0.35f;
      t.sustain = 0.75f;
      t.release = 0.30f;
      t.chorus_mix = 0.35f;
      t.reverb_mix = 0.22f;
    }
    else if (idx == 6u)
    {
      t.wave_type = WaveType::TRIANGLE;
      t.sub_osc_level = 0.75f;
      t.mono_mode = true;
      t.glide = 0.22f;
      t.stereo_spread = 0.0f;
      t.filter_type = FilterType::LOW_PASS;
      t.cutoff = 0.42f;
      t.resonance = 0.05f;
      t.filter_env = 0.5f;
      t.attack = 0.02f;
      t.decay = 0.30f;
      t.sustain = 0.85f;
      t.release = 0.22f;
      t.drive = 0.15f;
    }
    else
    {
      t.wave_type = WaveType::TRIANGLE;
      t.noise_level = 0.06f;
      t.stereo_spread = 0.50f;
      t.filter_type = FilterType::LOW_PASS;
      t.cutoff = 0.68f;
      t.resonance = 0.0f;
      t.filter_env = 0.65f;
      t.attack = 0.02f;
      t.decay = 0.48f;
      t.sustain = 0.35f;
      t.release = 0.40f;
      t.chorus_mix = 0.25f;
      t.reverb_room = 0.58f;
      t.reverb_mix = 0.28f;
    }

    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setAttack(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.attack, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setDecay(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.decay, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setSustain(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.sustain, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setRelease(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.release, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setFilterType(FilterType type)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.filter_type = type;
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setFilterCutoff(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.cutoff, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setFilterResonance(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.resonance, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setFilterEnvAmount(float norm)
  {
    if (std::isnan(norm) || std::isinf(norm))
      return;

    const float shaped = synthApplyCenterDeadzone(synthClampFloat(norm, 0.0f, 1.0f));
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.filter_env, shaped);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setLfoTarget(LfoTarget target)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.lfo_target = target;
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setLfoWave(LfoWave wave)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.lfo_wave = wave;
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setLfoRate(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.lfo_rate, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setLfoDepth(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.lfo_depth, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setDrive(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.drive, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setBitcrush(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.bitcrush, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setChorusMix(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.chorus_mix, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setDelayTime(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.delay_time, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setDelaySync(QuantizeGrid grid)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.delay_sync = grid;
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setDelayPingPong(bool enabled)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.delay_ping_pong = enabled;
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setDelayFeedback(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.delay_feedback, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setDelayMix(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.delay_mix, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setReverbRoomSize(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.reverb_room, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setReverbDamping(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.reverb_damp, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setReverbMix(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.reverb_mix, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setMasterVolume(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.master_vol, norm);
    portEXIT_CRITICAL(&_state_mux);
  }
}  // namespace pixeler
