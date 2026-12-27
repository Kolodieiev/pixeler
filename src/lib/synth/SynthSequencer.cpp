#include "SynthInternal.h"

static constexpr uint32_t TAP_TIMEOUT_MS{2000u};
static constexpr uint32_t TAP_MIN_INTERVAL_MS{180u};
static constexpr float QUANTIZE_GRACE_SEC{0.012f};
static constexpr float QUANTIZE_TAP_HOLD_SEC{0.055f};
static constexpr float SEQ_ACCENT_VEL{1.25f};
static constexpr float DRUM_ACCENT_VEL{1.30f};

namespace pixeler
{
  void SynthGenerator::resetTransport()
  {
    __pushCmd(SYNTH_CMD_RESET_TRANSPORT, 0u, 0u, 0.0f);
  }

  void SynthGenerator::setBpm(float bpm)
  {
    if (std::isnan(bpm) || std::isinf(bpm))
      return;

    const float clamped = synthClampFloat(bpm, SYNTH_MIN_BPM, SYNTH_MAX_BPM);
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp && fabsf(clamped - _dsp->target.bpm) >= 0.05f)
      _dsp->target.bpm = clamped;
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setBpmNorm(float norm)
  {
    if (std::isnan(norm) || std::isinf(norm))
      return;

    const float clamped = synthClampFloat(norm, 0.0f, 1.0f);
    setBpm(SYNTH_MIN_BPM + (SYNTH_MAX_BPM - SYNTH_MIN_BPM) * clamped);
  }

  float SynthGenerator::getBpm() const
  {
    portENTER_CRITICAL(&_state_mux);
    const float bpm = (_is_inited && _dsp) ? _dsp->target.bpm : SYNTH_DEFAULT_BPM;
    portEXIT_CRITICAL(&_state_mux);
    return bpm;
  }

  void SynthGenerator::tapTempo()
  {
    const uint32_t now_ms = millis();

    portENTER_CRITICAL(&_state_mux);
    if (!_is_inited || !_dsp)
    {
      portEXIT_CRITICAL(&_state_mux);
      return;
    }

    const uint32_t dt = now_ms - _last_tap_ms;
    if (_last_tap_ms == 0u || dt > TAP_TIMEOUT_MS)
    {
      _tap_count = 0u;
      _tap_idx = 0u;
      _last_tap_ms = now_ms;
      portEXIT_CRITICAL(&_state_mux);
      return;
    }

    if (dt >= TAP_MIN_INTERVAL_MS)
    {
      _last_tap_ms = now_ms;
      _tap_intervals[_tap_idx] = dt;
      _tap_idx = static_cast<uint8_t>((_tap_idx + 1u) & 3u);
      if (_tap_count < 4u)
        ++_tap_count;

      uint32_t sum_ms{0u};
      for (uint8_t i{0u}; i < _tap_count; ++i)
        sum_ms += _tap_intervals[i];

      if (sum_ms > 0u)
      {
        const float avg_ms = static_cast<float>(sum_ms) / static_cast<float>(_tap_count);
        _dsp->target.bpm = synthClampFloat(60000.0f / avg_ms, SYNTH_MIN_BPM, SYNTH_MAX_BPM);
      }
    }
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setSwing(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.swing, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setMetronome(bool enabled)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.metro_enabled = enabled;
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setMetronomeVolume(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.metro_vol, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setNoteQuantize(QuantizeGrid grid)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.note_quantize = grid;
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setLoopQuantize(QuantizeGrid grid)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.loop_quantize = grid;
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setSeqEnabled(bool enabled)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.seq_enabled = enabled;
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setSeqRecord(bool enabled)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.seq_record = enabled;
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setSeqLength(uint8_t steps)
  {
    uint8_t clamped = steps;
    if (clamped < 1u)
      clamped = 1u;
    else if (clamped > SYNTH_MAX_SEQ_STEPS)
      clamped = SYNTH_MAX_SEQ_STEPS;

    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.seq_len = clamped;
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setSeqGate(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.seq_gate, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setSeqTranspose(int8_t semitones)
  {
    int8_t clamped = semitones;
    if (clamped < -24)
      clamped = -24;
    else if (clamped > 24)
      clamped = 24;

    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.seq_transpose = clamped;
    portEXIT_CRITICAL(&_state_mux);
  }

  bool SynthGenerator::setSeqStep(uint8_t step, uint8_t midi_note, bool accent)
  {
    if (step >= SYNTH_MAX_SEQ_STEPS)
      return false;

    const uint8_t clamped = (midi_note > 127u) ? 127u : midi_note;
    bool ok{false};

    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
    {
      SynthSeqStep& st = _dsp->seq_steps[step];
      memset(st.notes, SYNTH_MIDI_NOTE_NONE, sizeof(st.notes));
      st.notes[0] = clamped;
      st.count = 1u;
      st.accent = accent;
      ok = true;
    }
    portEXIT_CRITICAL(&_state_mux);

    return ok;
  }

  bool SynthGenerator::setSeqStepSlide(uint8_t step, bool slide)
  {
    if (step >= SYNTH_MAX_SEQ_STEPS)
      return false;

    bool ok{false};
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
    {
      _dsp->seq_steps[step].slide = slide;
      ok = true;
    }
    portEXIT_CRITICAL(&_state_mux);

    return ok;
  }

  bool SynthGenerator::toggleSeqStepNote(uint8_t step, uint8_t midi_note)
  {
    if (step >= SYNTH_MAX_SEQ_STEPS)
      return false;

    const uint8_t clamped = (midi_note > 127u) ? 127u : midi_note;
    bool ok{false};

    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
    {
      SynthSeqStep& st = _dsp->seq_steps[step];
      int32_t found{-1};
      for (uint8_t i{0u}; i < st.count; ++i)
      {
        if (st.notes[i] == clamped)
        {
          found = static_cast<int32_t>(i);
          break;
        }
      }

      if (found >= 0)
      {
        for (uint8_t i = static_cast<uint8_t>(found); i + 1u < st.count; ++i)
          st.notes[i] = st.notes[i + 1u];

        --st.count;
        st.notes[st.count] = SYNTH_MIDI_NOTE_NONE;
        if (st.count == 0u)
          st.slide = false;
        ok = true;
      }
      else if (st.count < SYNTH_MAX_SEQ_STEP_NOTES)
      {
        st.notes[st.count++] = clamped;
        ok = true;
      }
    }
    portEXIT_CRITICAL(&_state_mux);

    return ok;
  }

  void SynthGenerator::clearSeqStep(uint8_t step)
  {
    if (step >= SYNTH_MAX_SEQ_STEPS)
      return;

    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthClearSeqStepData(_dsp->seq_steps[step]);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::clearSeq()
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
    {
      for (uint32_t s{0u}; s < SYNTH_MAX_SEQ_STEPS; ++s)
        synthClearSeqStepData(_dsp->seq_steps[s]);
    }
    portEXIT_CRITICAL(&_state_mux);
  }

  uint8_t SynthGenerator::getSeqStepNoteCount(uint8_t step) const
  {
    if (step >= SYNTH_MAX_SEQ_STEPS)
      return 0u;

    portENTER_CRITICAL(&_state_mux);
    const uint8_t count = (_is_inited && _dsp) ? _dsp->seq_steps[step].count : 0u;
    portEXIT_CRITICAL(&_state_mux);
    return count;
  }

  void SynthGenerator::setArpMode(ArpMode mode)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.arp_mode = mode;
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setArpRate(QuantizeGrid rate)
  {
    QuantizeGrid valid = rate;
    if (valid == QuantizeGrid::OFF || valid == QuantizeGrid::BAR)
      valid = QuantizeGrid::STEP_16TH;

    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.arp_rate = valid;
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setArpOctaves(uint8_t octaves)
  {
    uint8_t clamped = octaves;
    if (clamped < 1u)
      clamped = 1u;
    else if (clamped > 3u)
      clamped = 3u;

    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.arp_octaves = clamped;
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setArpLatch(bool enabled)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.arp_latch = enabled;
    portEXIT_CRITICAL(&_state_mux);
  }

  uint8_t SynthGenerator::getCurrentBeat() const
  {
    portENTER_CRITICAL(&_state_mux);
    const uint8_t beat = (_is_inited && _dsp) ? _dsp->snap_beat : 0u;
    portEXIT_CRITICAL(&_state_mux);
    return beat;
  }

  uint8_t SynthGenerator::getCurrentSeqStep() const
  {
    portENTER_CRITICAL(&_state_mux);
    const uint8_t step = (_is_inited && _dsp) ? _dsp->snap_seq_step : 0u;
    portEXIT_CRITICAL(&_state_mux);
    return step;
  }

  void SynthGenerator::__clearHeldNotes()
  {
    DspState& dsp = *_dsp;
    dsp.held_key_count = 0u;
    dsp.physical_key_count = 0u;
    for (uint32_t p{0u}; p < SYNTH_MAX_VOICES; ++p)
      dsp.pending_notes[p].active = false;
  }

  void SynthGenerator::__resetTransport()
  {
    DspState& dsp = *_dsp;
    const SynthTargetParams& tgt = dsp.block_tgt;
    dsp.clock_step_16th = 15u;
    dsp.seq_step = (tgt.seq_len > 0u) ? static_cast<uint8_t>(tgt.seq_len - 1u) : 0u;
    dsp.drum_step = (tgt.drum_len > 0u) ? static_cast<uint8_t>(tgt.drum_len - 1u) : 0u;
    dsp.arp_index = 0;
    dsp.arp_dir = 1;
    dsp.cur_step_len = synthCalcStepSamples(_sample_rate, tgt.bpm, tgt.swing, 15u);
    dsp.step_sample_pos = dsp.cur_step_len;

    xSemaphoreTake(_loop_mutex, portMAX_DELAY);
    if (dsp.loop_buf && !dsp.loop_write_locked && dsp.looper_state != LooperState::RECORDING)
    {
      dsp.loop_pos_frame = (tgt.loop_reverse && dsp.loop_len_frames > 0u) ? (dsp.loop_len_frames - 1u) : 0u;
      dsp.loop_pos_frac = 0.0f;
    }
    xSemaphoreGive(_loop_mutex);
  }

  void SynthGenerator::__processCommands()
  {
    DspState& dsp = *_dsp;
    uint8_t cmd_count{0u};

    portENTER_CRITICAL(&_state_mux);
    while (dsp.cmd_tail != dsp.cmd_head && cmd_count < SYNTH_CMD_QUEUE_SIZE)
    {
      dsp.local_cmds[cmd_count++] = dsp.cmd_queue[dsp.cmd_tail];
      dsp.cmd_tail = static_cast<uint8_t>((dsp.cmd_tail + 1u) & SYNTH_CMD_QUEUE_MASK);
    }
    portEXIT_CRITICAL(&_state_mux);

    const SynthTargetParams& tgt = dsp.block_tgt;
    const float sr_f = static_cast<float>(_sample_rate);
    const float grace_samples = QUANTIZE_GRACE_SEC * sr_f;

    for (uint8_t c{0u}; c < cmd_count; ++c)
    {
      const SynthAudioCmd& cmd = dsp.local_cmds[c];

      if (cmd.type == SYNTH_CMD_NOTE_ON || cmd.type == SYNTH_CMD_NOTE_ON_BASE)
      {
        const bool is_base = (cmd.type == SYNTH_CMD_NOTE_ON_BASE);
        const float note_freq = is_base ? tgt.base_freq_hz : cmd.value;
        const uint8_t rec_midi = (cmd.param <= 127u) ? cmd.param : synthFreqToMidi(note_freq);

        if (tgt.seq_enabled && tgt.seq_record && tgt.seq_len > 0u)
        {
          const uint8_t rec_step = synthNearestRecordStep(dsp.seq_step, tgt.seq_len, dsp.step_sample_pos, dsp.cur_step_len);

          portENTER_CRITICAL(&_state_mux);
          SynthSeqStep& st = dsp.seq_steps[rec_step];
          bool exists{false};
          for (uint8_t i{0u}; i < st.count; ++i)
          {
            if (st.notes[i] == rec_midi)
            {
              exists = true;
              break;
            }
          }
          if (!exists)
          {
            if (st.count < SYNTH_MAX_SEQ_STEP_NOTES)
              st.notes[st.count++] = rec_midi;
            else
              st.notes[SYNTH_MAX_SEQ_STEP_NOTES - 1u] = rec_midi;
          }
          portEXIT_CRITICAL(&_state_mux);
        }

        if (tgt.arp_mode != ArpMode::OFF)
        {
          if (tgt.arp_latch && dsp.physical_key_count == 0u)
            dsp.held_key_count = 0u;

          bool exists{false};
          for (uint8_t i{0u}; i < dsp.held_key_count; ++i)
          {
            if (dsp.held_keys[i].id == cmd.id)
            {
              if (!dsp.held_keys[i].pressed)
              {
                dsp.held_keys[i].pressed = true;
                ++dsp.physical_key_count;
              }
              exists = true;
              break;
            }
          }

          if (!exists && dsp.held_key_count < SYNTH_MAX_HELD_KEYS)
          {
            uint8_t pos = dsp.held_key_count;
            while (pos > 0u && dsp.held_keys[pos - 1u].freq_hz > note_freq)
            {
              dsp.held_keys[pos] = dsp.held_keys[pos - 1u];
              --pos;
            }
            dsp.held_keys[pos].id = cmd.id;
            dsp.held_keys[pos].freq_hz = note_freq;
            dsp.held_keys[pos].pressed = true;
            ++dsp.held_key_count;
            ++dsp.physical_key_count;
          }
          continue;
        }

        const bool on_beat_grace = (tgt.note_quantize == QuantizeGrid::OFF) ||
            (synthMatchesGrid(dsp.clock_step_16th, tgt.note_quantize) && dsp.step_sample_pos <= grace_samples);

        if (on_beat_grace)
        {
          __triggerVoice(SYNTH_VOICE_SRC_MANUAL, cmd.id, note_freq, 1.0f, 0u, is_base, false);
        }
        else
        {
          bool already_held{false};
          for (uint32_t v{0u}; v < SYNTH_MAX_VOICES; ++v)
          {
            if (dsp.voices[v].gate && dsp.voices[v].src == SYNTH_VOICE_SRC_MANUAL && dsp.voices[v].id == cmd.id)
            {
              already_held = true;
              break;
            }
          }

          int32_t free_slot{-1};
          for (uint32_t p{0u}; p < SYNTH_MAX_VOICES; ++p)
          {
            SynthPendingNote& pn = dsp.pending_notes[p];
            if (pn.active && pn.id == cmd.id)
            {
              if (pn.released_early)
              {
                pn.released_early = false;
                pn.freq_hz = note_freq;
                pn.use_base_freq = is_base;
              }
              already_held = true;
              break;
            }
            if (!pn.active && free_slot < 0)
              free_slot = static_cast<int32_t>(p);
          }

          if (!already_held && free_slot >= 0)
          {
            SynthPendingNote& pn = dsp.pending_notes[free_slot];
            pn.freq_hz = note_freq;
            pn.id = cmd.id;
            pn.active = true;
            pn.released_early = false;
            pn.use_base_freq = is_base;
          }
        }
      }
      else if (cmd.type == SYNTH_CMD_NOTE_LEVEL)
      {
        for (uint32_t v{0u}; v < SYNTH_MAX_VOICES; ++v)
          if (dsp.voices[v].src == SYNTH_VOICE_SRC_MANUAL && dsp.voices[v].id == cmd.id && dsp.voices[v].stage != SYNTH_ENV_IDLE)
            dsp.voices[v].vel = cmd.value;
      }
      else if (cmd.type == SYNTH_CMD_NOTE_TIMBRE)
      {
        const NoteTimbre new_timbre = static_cast<NoteTimbre>(cmd.param);
        const bool uses_noise_lp = (new_timbre == NoteTimbre::GUNSHOT) ||
            (new_timbre == NoteTimbre::SOUND_EFFECTS) || (new_timbre == NoteTimbre::PERCUSSIVE);
        for (uint32_t v{0u}; v < SYNTH_MAX_VOICES; ++v)
        {
          SynthVoice& voice = dsp.voices[v];
          if (voice.src == SYNTH_VOICE_SRC_MANUAL && voice.id == cmd.id && voice.stage != SYNTH_ENV_IDLE)
          {
            if (uses_noise_lp && voice.timbre != new_timbre)
              voice.phase3 = 0.0f;

            voice.timbre = new_timbre;
          }
        }
      }
      else if (cmd.type == SYNTH_CMD_NOTE_OFF)
      {
        if (tgt.arp_mode != ArpMode::OFF)
        {
          for (uint8_t i{0u}; i < dsp.held_key_count; ++i)
          {
            if (dsp.held_keys[i].id != cmd.id)
              continue;

            if (dsp.held_keys[i].pressed)
            {
              dsp.held_keys[i].pressed = false;
              --dsp.physical_key_count;
            }

            if (!tgt.arp_latch)
            {
              for (uint8_t j = i; j + 1u < dsp.held_key_count; ++j)
                dsp.held_keys[j] = dsp.held_keys[j + 1u];

              --dsp.held_key_count;
            }
            break;
          }

          if (!tgt.arp_latch && dsp.held_key_count == 0u)
            __releaseVoice(SYNTH_VOICE_SRC_ARP, SYNTH_VOICE_ID_ALL);
        }

        for (uint32_t p{0u}; p < SYNTH_MAX_VOICES; ++p)
        {
          if (dsp.pending_notes[p].active && dsp.pending_notes[p].id == cmd.id)
            dsp.pending_notes[p].released_early = true;
        }

        __releaseVoice(SYNTH_VOICE_SRC_MANUAL, cmd.id);
      }
      else if (cmd.type == SYNTH_CMD_DRUM_TRIGGER)
      {
        const uint8_t drum_idx = cmd.id;
        if (drum_idx < SYNTH_DRUM_COUNT)
        {
          __triggerDrum(drum_idx, cmd.value);

          if (tgt.drum_enabled && tgt.drum_record && tgt.drum_len > 0u)
          {
            const uint8_t rec_step = synthNearestRecordStep(dsp.drum_step, tgt.drum_len, dsp.step_sample_pos, dsp.cur_step_len);
            const uint8_t bit = static_cast<uint8_t>(1u << drum_idx);

            portENTER_CRITICAL(&_state_mux);
            dsp.drum_steps[rec_step].mask |= bit;
            if (cmd.value >= 1.15f)
              dsp.drum_steps[rec_step].accent_mask |= bit;
            portEXIT_CRITICAL(&_state_mux);
          }
        }
      }
      else if (cmd.type == SYNTH_CMD_ALL_NOTES_OFF)
      {
        __clearHeldNotes();

        __releaseVoice(SYNTH_VOICE_SRC_MANUAL, SYNTH_VOICE_ID_ALL);
        __releaseVoice(SYNTH_VOICE_SRC_SEQ, SYNTH_VOICE_ID_ALL);
        __releaseVoice(SYNTH_VOICE_SRC_ARP, SYNTH_VOICE_ID_ALL);
      }
      else if (cmd.type == SYNTH_CMD_STOP_ALL_SOUND)
      {
        __stopSound();
      }
      else if (cmd.type == SYNTH_CMD_RESET_TRANSPORT)
      {
        __resetTransport();
      }
      else if (cmd.type >= SYNTH_CMD_LOOP_REC_START && cmd.type <= SYNTH_CMD_LOOP_CLEAR)
      {
        __processLoopCommand(cmd.type);
      }
    }
  }

  void SynthGenerator::__triggerPendingNotes()
  {
    DspState& dsp = *_dsp;
    const uint32_t tap_hold = static_cast<uint32_t>(QUANTIZE_TAP_HOLD_SEC * static_cast<float>(_sample_rate));
    for (uint32_t p{0u}; p < SYNTH_MAX_VOICES; ++p)
    {
      SynthPendingNote& pn = dsp.pending_notes[p];
      if (!pn.active)
        continue;

      const float freq_hz = pn.use_base_freq ? dsp.block_tgt.base_freq_hz : pn.freq_hz;
      __triggerVoice(SYNTH_VOICE_SRC_MANUAL, pn.id, freq_hz, 1.0f, pn.released_early ? tap_hold : 0u, pn.use_base_freq, false);
      pn.active = false;
    }
  }

  void SynthGenerator::__advanceClock(int32_t& metro_trigger_offset, bool& metro_trigger_accent, int32_t& loop_trigger_offset)
  {
    DspState& dsp = *_dsp;
    const SynthTargetParams& tgt = dsp.block_tgt;

    if (tgt.arp_mode != dsp.prev_arp_mode)
    {
      if (tgt.arp_mode == ArpMode::OFF)
      {
        dsp.held_key_count = 0u;
        dsp.physical_key_count = 0u;
        __releaseVoice(SYNTH_VOICE_SRC_ARP, SYNTH_VOICE_ID_ALL);
      }
      dsp.arp_index = 0;
      dsp.arp_dir = 1;
      dsp.prev_arp_mode = tgt.arp_mode;
    }

    if (!tgt.arp_latch && dsp.physical_key_count == 0u && dsp.held_key_count > 0u)
    {
      dsp.held_key_count = 0u;
      __releaseVoice(SYNTH_VOICE_SRC_ARP, SYNTH_VOICE_ID_ALL);
    }

    if (tgt.seq_enabled != dsp.prev_seq_enabled)
    {
      if (!tgt.seq_enabled)
        __releaseVoice(SYNTH_VOICE_SRC_SEQ, SYNTH_VOICE_ID_ALL);
      else
        dsp.seq_step = static_cast<uint8_t>(tgt.seq_len - 1u);

      dsp.prev_seq_enabled = tgt.seq_enabled;
    }

    if (tgt.drum_enabled != dsp.prev_drum_enabled)
    {
      if (tgt.drum_enabled)
        dsp.drum_step = static_cast<uint8_t>(tgt.drum_len - 1u);

      dsp.prev_drum_enabled = tgt.drum_enabled;
    }

    if (tgt.note_quantize == QuantizeGrid::OFF)
      __triggerPendingNotes();

    for (uint32_t v{0u}; v < SYNTH_MAX_VOICES; ++v)
    {
      SynthVoice& voice = dsp.voices[v];
      if (!voice.gate || voice.auto_off_samples == 0u)
        continue;

      if (voice.auto_off_samples <= SYNTH_BLOCK_FRAMES)
        synthReleaseVoice(voice);
      else
        voice.auto_off_samples -= SYNTH_BLOCK_FRAMES;
    }

    dsp.cur_step_len = synthCalcStepSamples(_sample_rate, tgt.bpm, tgt.swing, dsp.clock_step_16th);
    metro_trigger_offset = -1;
    metro_trigger_accent = false;
    loop_trigger_offset = (tgt.loop_quantize == QuantizeGrid::OFF) ? 0 : -1;

    if (dsp.step_sample_pos + static_cast<float>(SYNTH_BLOCK_FRAMES) >= dsp.cur_step_len)
    {
      int32_t tick_offset = static_cast<int32_t>(dsp.cur_step_len - dsp.step_sample_pos);
      if (tick_offset < 0)
      {
        tick_offset = 0;
        dsp.step_sample_pos = 0.0f;
      }
      else
      {
        dsp.step_sample_pos = dsp.step_sample_pos + static_cast<float>(SYNTH_BLOCK_FRAMES) - dsp.cur_step_len;
      }

      if (tick_offset >= static_cast<int32_t>(SYNTH_BLOCK_FRAMES))
        tick_offset = static_cast<int32_t>(SYNTH_BLOCK_FRAMES - 1u);

      dsp.clock_step_16th = static_cast<uint8_t>((dsp.clock_step_16th + 1u) & 15u);
      dsp.cur_step_len = synthCalcStepSamples(_sample_rate, tgt.bpm, tgt.swing, dsp.clock_step_16th);

      if (tgt.metro_enabled && (dsp.clock_step_16th & 3u) == 0u)
      {
        metro_trigger_offset = tick_offset;
        metro_trigger_accent = (dsp.clock_step_16th == 0u);
      }

      if (tgt.loop_quantize != QuantizeGrid::OFF && synthMatchesGrid(dsp.clock_step_16th, tgt.loop_quantize))
        loop_trigger_offset = tick_offset;

      if (tgt.note_quantize != QuantizeGrid::OFF && synthMatchesGrid(dsp.clock_step_16th, tgt.note_quantize))
        __triggerPendingNotes();

      const float gate_ratio = 0.10f + 0.85f * tgt.seq_gate;

      if (tgt.seq_enabled && tgt.seq_len > 0u)
      {
        dsp.seq_step = static_cast<uint8_t>((dsp.seq_step + 1u) % tgt.seq_len);

        portENTER_CRITICAL(&_state_mux);
        const SynthSeqStep st = dsp.seq_steps[dsp.seq_step];
        portEXIT_CRITICAL(&_state_mux);

        if (st.count > 0u)
        {
          if (!st.slide)
            __releaseVoice(SYNTH_VOICE_SRC_SEQ, SYNTH_VOICE_ID_ALL);

          const uint32_t gate_samples = static_cast<uint32_t>(dsp.cur_step_len * (st.slide ? 1.05f : gate_ratio));
          const float vel = st.accent ? SEQ_ACCENT_VEL : 1.0f;

          for (uint8_t i{0u}; i < st.count; ++i)
          {
            const uint8_t raw_note = st.notes[i];
            if (raw_note <= 127u)
            {
              int32_t transposed = static_cast<int32_t>(raw_note) + static_cast<int32_t>(tgt.seq_transpose);
              if (transposed < 0)
                transposed = 0;
              else if (transposed > 127)
                transposed = 127;

              const uint8_t snapped = synthSnapMidiToScale(static_cast<uint8_t>(transposed), tgt.scale_type, tgt.scale_root);
              const float f = synthClampFloat(synthMidiToFreq(snapped), SYNTH_MIN_FREQ_HZ, dsp.max_freq_hz);
              __triggerVoice(SYNTH_VOICE_SRC_SEQ, raw_note, f, vel, (gate_samples > SYNTH_BLOCK_FRAMES) ? gate_samples : SYNTH_BLOCK_FRAMES, false, st.slide && (i == 0u));
            }
          }
        }
      }

      if (tgt.drum_enabled && tgt.drum_len > 0u)
      {
        dsp.drum_step = static_cast<uint8_t>((dsp.drum_step + 1u) % tgt.drum_len);

        portENTER_CRITICAL(&_state_mux);
        const SynthDrumStep ds = dsp.drum_steps[dsp.drum_step];
        portEXIT_CRITICAL(&_state_mux);

        const uint8_t active_mask = static_cast<uint8_t>(ds.mask & ~tgt.drum_mute_mask);
        if (active_mask != 0u)
        {
          for (uint8_t d{0u}; d < SYNTH_DRUM_COUNT; ++d)
          {
            const uint8_t bit = static_cast<uint8_t>(1u << d);
            if ((active_mask & bit) != 0u)
            {
              const float vel = ((ds.accent_mask & bit) != 0u) ? DRUM_ACCENT_VEL : 1.0f;
              __triggerDrum(d, vel);
            }
          }
        }
      }

      if (tgt.arp_mode != ArpMode::OFF && dsp.held_key_count > 0u && synthMatchesGrid(dsp.clock_step_16th, tgt.arp_rate))
      {
        const int32_t total = static_cast<int32_t>(dsp.held_key_count) * static_cast<int32_t>(tgt.arp_octaves);
        if (total > 0)
        {
          int32_t idx = dsp.arp_index;
          if (idx < 0 || idx >= total)
            idx = 0;

          if (tgt.arp_mode == ArpMode::RANDOM)
            idx = static_cast<int32_t>(synthNextXorshift(dsp.noise_state) % static_cast<uint32_t>(total));

          const uint8_t key_idx = static_cast<uint8_t>(idx % dsp.held_key_count);
          const int32_t oct = idx / dsp.held_key_count;
          const float arp_freq = synthClampFloat(dsp.held_keys[key_idx].freq_hz * ldexpf(1.0f, oct), SYNTH_MIN_FREQ_HZ, dsp.max_freq_hz);

          float arp_step_samples = dsp.cur_step_len;
          if (tgt.arp_rate == QuantizeGrid::STEP_8TH)
            arp_step_samples *= 2.0f;
          else if (tgt.arp_rate == QuantizeGrid::BEAT)
            arp_step_samples *= 4.0f;

          const uint32_t arp_gate = static_cast<uint32_t>(arp_step_samples * gate_ratio);
          __releaseVoice(SYNTH_VOICE_SRC_ARP, SYNTH_VOICE_ID_ALL);
          __triggerVoice(SYNTH_VOICE_SRC_ARP, 0u, arp_freq, 1.0f, (arp_gate > SYNTH_BLOCK_FRAMES) ? arp_gate : SYNTH_BLOCK_FRAMES, false, false);

          if (tgt.arp_mode == ArpMode::UP)
          {
            dsp.arp_index = static_cast<int8_t>((idx + 1) % total);
          }
          else if (tgt.arp_mode == ArpMode::DOWN)
          {
            dsp.arp_index = static_cast<int8_t>((idx > 0) ? (idx - 1) : (total - 1));
          }
          else if (tgt.arp_mode == ArpMode::UP_DOWN)
          {
            if (total <= 1)
            {
              dsp.arp_index = 0;
              dsp.arp_dir = 1;
            }
            else
            {
              int32_t next_idx = idx + dsp.arp_dir;
              if (next_idx >= total)
              {
                dsp.arp_dir = -1;
                next_idx = total - 2;
              }
              else if (next_idx < 0)
              {
                dsp.arp_dir = 1;
                next_idx = 1;
              }
              dsp.arp_index = static_cast<int8_t>(next_idx);
            }
          }
        }
      }
    }
    else
    {
      dsp.step_sample_pos += static_cast<float>(SYNTH_BLOCK_FRAMES);
    }
  }
}  // namespace pixeler
