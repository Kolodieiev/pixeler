#include "SynthInternal.h"

static constexpr uint32_t LOOP_FADE_FRAMES{64u};

namespace pixeler
{
  bool SynthGenerator::startLoopRecord()
  {
    portENTER_CRITICAL(&_state_mux);
    const bool has_loop = _is_inited && _dsp && (_dsp->loop_buf != nullptr);
    portEXIT_CRITICAL(&_state_mux);
    if (!has_loop)
      return false;

    return __pushCmd(SYNTH_CMD_LOOP_REC_START, 0u, SYNTH_MIDI_NOTE_NONE, 0.0f);
  }

  void SynthGenerator::stopLoopRecord()
  {
    __pushCmd(SYNTH_CMD_LOOP_REC_STOP, 0u, SYNTH_MIDI_NOTE_NONE, 0.0f);
  }

  bool SynthGenerator::startOverdub()
  {
    portENTER_CRITICAL(&_state_mux);
    const bool can_overdub = _is_inited && _dsp && (_dsp->loop_buf != nullptr) &&
        (_dsp->snap_looper_state != LooperState::EMPTY);
    portEXIT_CRITICAL(&_state_mux);
    if (!can_overdub)
      return false;

    return __pushCmd(SYNTH_CMD_LOOP_OVERDUB_START, 0u, SYNTH_MIDI_NOTE_NONE, 0.0f);
  }

  void SynthGenerator::stopOverdub()
  {
    __pushCmd(SYNTH_CMD_LOOP_OVERDUB_STOP, 0u, SYNTH_MIDI_NOTE_NONE, 0.0f);
  }

  void SynthGenerator::playLoop()
  {
    __pushCmd(SYNTH_CMD_LOOP_PLAY, 0u, SYNTH_MIDI_NOTE_NONE, 0.0f);
  }

  void SynthGenerator::stopLoop()
  {
    __pushCmd(SYNTH_CMD_LOOP_STOP, 0u, SYNTH_MIDI_NOTE_NONE, 0.0f);
  }

  void SynthGenerator::clearLoop()
  {
    __pushCmd(SYNTH_CMD_LOOP_CLEAR, 0u, SYNTH_MIDI_NOTE_NONE, 0.0f);
  }

  void SynthGenerator::setLoopVolume(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.loop_vol, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setOverdubFeedback(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      synthUpdateNormParam(_dsp->target.overdub_fb, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setLoopSpeed(float speed)
  {
    if (std::isnan(speed) || std::isinf(speed))
      return;

    const float clamped = synthClampFloat(speed, SYNTH_MIN_LOOP_SPEED, SYNTH_MAX_LOOP_SPEED);
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
    {
      if (clamped == 1.0f || fabsf(clamped - _dsp->target.loop_speed) >= 0.002f)
        _dsp->target.loop_speed = clamped;
    }
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setLoopSpeedNorm(float norm)
  {
    if (std::isnan(norm) || std::isinf(norm))
      return;

    const float shaped = synthApplyCenterDeadzone(synthClampFloat(norm, 0.0f, 1.0f));
    const float speed = (shaped == 0.5f) ? 1.0f : powf(2.0f, (shaped - 0.5f) * 4.0f);
    setLoopSpeed(speed);
  }

  float SynthGenerator::getLoopSpeed() const
  {
    portENTER_CRITICAL(&_state_mux);
    const float speed = (_is_inited && _dsp) ? _dsp->target.loop_speed : 1.0f;
    portEXIT_CRITICAL(&_state_mux);
    return speed;
  }

  void SynthGenerator::setLoopReverse(bool reverse)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.loop_reverse = reverse;
    portEXIT_CRITICAL(&_state_mux);
  }

  bool SynthGenerator::isLoopReversed() const
  {
    portENTER_CRITICAL(&_state_mux);
    const bool rev = (_is_inited && _dsp) ? _dsp->target.loop_reverse : false;
    portEXIT_CRITICAL(&_state_mux);
    return rev;
  }

  void SynthGenerator::setLoopSyncToBpm(bool enabled)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.loop_sync_bpm = enabled;
    portEXIT_CRITICAL(&_state_mux);
  }

  bool SynthGenerator::isLoopSyncToBpm() const
  {
    portENTER_CRITICAL(&_state_mux);
    const bool sync = (_is_inited && _dsp) ? _dsp->target.loop_sync_bpm : false;
    portEXIT_CRITICAL(&_state_mux);
    return sync;
  }

  bool SynthGenerator::isLoopIoBusy() const
  {
    portENTER_CRITICAL(&_state_mux);
    const bool busy = (_is_inited && _dsp) ? _dsp->snap_loop_io_busy : false;
    portEXIT_CRITICAL(&_state_mux);
    return busy;
  }

  bool SynthGenerator::isLoopQuantizePending() const
  {
    portENTER_CRITICAL(&_state_mux);
    const bool pending = (_is_inited && _dsp) ? _dsp->snap_loop_pending : false;
    portEXIT_CRITICAL(&_state_mux);
    return pending;
  }

  LooperState SynthGenerator::getLooperState() const
  {
    portENTER_CRITICAL(&_state_mux);
    const LooperState state = (_is_inited && _dsp) ? _dsp->snap_looper_state : LooperState::EMPTY;
    portEXIT_CRITICAL(&_state_mux);
    return state;
  }

  uint32_t SynthGenerator::getLoopDurationMs() const
  {
    portENTER_CRITICAL(&_state_mux);
    if (!_is_inited || !_dsp || _sample_rate == 0u)
    {
      portEXIT_CRITICAL(&_state_mux);
      return 0u;
    }
    const uint32_t len_frames = _dsp->snap_loop_len_frames;
    const uint32_t sr = _sample_rate;
    portEXIT_CRITICAL(&_state_mux);

    return (len_frames / sr) * 1000u + ((len_frames % sr) * 1000u) / sr;
  }

  float SynthGenerator::getLoopProgress() const
  {
    portENTER_CRITICAL(&_state_mux);
    if (!_is_inited || !_dsp)
    {
      portEXIT_CRITICAL(&_state_mux);
      return 0.0f;
    }
    const LooperState state = _dsp->snap_looper_state;
    const uint32_t len_frames = _dsp->snap_loop_len_frames;
    const uint32_t pos_frame = _dsp->snap_loop_pos_frame;
    const uint32_t max_frames = _dsp->max_loop_frames;
    portEXIT_CRITICAL(&_state_mux);

    if (state == LooperState::RECORDING && max_frames > 0u)
      return synthClampFloat(static_cast<float>(len_frames) / static_cast<float>(max_frames), 0.0f, 1.0f);

    if (len_frames == 0u)
      return 0.0f;

    return synthClampFloat(static_cast<float>(pos_frame) / static_cast<float>(len_frames), 0.0f, 1.0f);
  }

  void SynthGenerator::__processLoopCommand(uint8_t cmd_type)
  {
    DspState& dsp = *_dsp;
    xSemaphoreTake(_loop_mutex, portMAX_DELAY);
    const bool mutating = (cmd_type == SYNTH_CMD_LOOP_REC_START) ||
        (cmd_type == SYNTH_CMD_LOOP_REC_STOP) || (cmd_type == SYNTH_CMD_LOOP_CLEAR);

    if (dsp.loop_buf && !dsp.loop_write_locked && (!dsp.loop_read_locked || !mutating))
    {
      const bool quantizable = (dsp.block_tgt.loop_quantize != QuantizeGrid::OFF) &&
          (cmd_type != SYNTH_CMD_LOOP_STOP) && (cmd_type != SYNTH_CMD_LOOP_CLEAR);

      if (quantizable)
      {
        if (cmd_type == SYNTH_CMD_LOOP_REC_STOP && dsp.pending_loop_cmd == SYNTH_CMD_LOOP_REC_START)
          dsp.pending_loop_cmd = 0u;
        else if (cmd_type == SYNTH_CMD_LOOP_OVERDUB_STOP && dsp.pending_loop_cmd == SYNTH_CMD_LOOP_OVERDUB_START)
          dsp.pending_loop_cmd = 0u;
        else
          dsp.pending_loop_cmd = cmd_type;
      }
      else
      {
        dsp.pending_loop_cmd = 0u;
        __executeLoopTransition(cmd_type);
      }
    }
    xSemaphoreGive(_loop_mutex);
  }

  void SynthGenerator::__executeLoopTransition(uint8_t cmd_type)
  {
    DspState& dsp = *_dsp;
    if (!dsp.loop_buf || dsp.loop_write_locked)
      return;

    const bool mutating = (cmd_type == SYNTH_CMD_LOOP_REC_START) ||
        (cmd_type == SYNTH_CMD_LOOP_REC_STOP) || (cmd_type == SYNTH_CMD_LOOP_CLEAR);
    if (dsp.loop_read_locked && mutating)
      return;

    if (cmd_type == SYNTH_CMD_LOOP_REC_START)
    {
      dsp.loop_len_frames = 0u;
      dsp.loop_pos_frame = 0u;
      dsp.loop_pos_frac = 0.0f;
      dsp.loop_base_bpm = dsp.block_tgt.bpm;
      dsp.looper_state = LooperState::RECORDING;
    }
    else if (cmd_type == SYNTH_CMD_LOOP_REC_STOP)
    {
      if (dsp.looper_state == LooperState::RECORDING)
        __finishLoopRecording(LooperState::PLAYING);
    }
    else if (cmd_type == SYNTH_CMD_LOOP_OVERDUB_START)
    {
      if (dsp.looper_state == LooperState::RECORDING)
        __finishLoopRecording(LooperState::OVERDUBBING);
      else if (dsp.loop_len_frames >= SYNTH_MIN_LOOP_FRAMES)
      {
        dsp.loop_pos_frac = 0.0f;
        dsp.looper_state = LooperState::OVERDUBBING;
      }
    }
    else if (cmd_type == SYNTH_CMD_LOOP_OVERDUB_STOP)
    {
      if (dsp.looper_state == LooperState::OVERDUBBING)
        dsp.looper_state = LooperState::PLAYING;
    }
    else if (cmd_type == SYNTH_CMD_LOOP_PLAY)
    {
      if (dsp.looper_state == LooperState::RECORDING)
        __finishLoopRecording(LooperState::PLAYING);
      else if (dsp.loop_len_frames >= SYNTH_MIN_LOOP_FRAMES)
      {
        dsp.looper_state = LooperState::PLAYING;
      }
    }
    else if (cmd_type == SYNTH_CMD_LOOP_STOP)
    {
      if (dsp.looper_state == LooperState::RECORDING)
        __finishLoopRecording(LooperState::STOPPED);
      else if (dsp.loop_len_frames >= SYNTH_MIN_LOOP_FRAMES)
      {
        dsp.loop_pos_frame = 0u;
        dsp.loop_pos_frac = 0.0f;
        dsp.looper_state = LooperState::STOPPED;
      }
    }
    else if (cmd_type == SYNTH_CMD_LOOP_CLEAR)
    {
      dsp.loop_len_frames = 0u;
      dsp.loop_pos_frame = 0u;
      dsp.loop_pos_frac = 0.0f;
      dsp.looper_state = LooperState::EMPTY;
    }
  }

  void SynthGenerator::__finishLoopRecording(LooperState next_state)
  {
    DspState& dsp = *_dsp;
    if (dsp.loop_len_frames >= SYNTH_MIN_LOOP_FRAMES)
    {
      __applyLoopSeamFade();
      dsp.looper_state = next_state;
    }
    else
    {
      dsp.loop_len_frames = 0u;
      dsp.looper_state = LooperState::EMPTY;
    }
    dsp.loop_pos_frame = 0u;
    dsp.loop_pos_frac = 0.0f;
  }

  void SynthGenerator::__applyLoopSeamFade()
  {
    DspState& dsp = *_dsp;
    if (!dsp.loop_buf || dsp.loop_len_frames < 4u)
      return;

    uint32_t fade_frames = LOOP_FADE_FRAMES;
    const uint32_t max_fade = dsp.loop_len_frames / 4u;
    if (fade_frames > max_fade)
      fade_frames = max_fade;

    if (fade_frames == 0u)
      return;

    const float inv_fade = 1.0f / static_cast<float>(fade_frames);
    for (uint32_t i{0u}; i < fade_frames; ++i)
    {
      const float gain = static_cast<float>(i) * inv_fade;
      const uint32_t start_off = i * 2u;
      const uint32_t end_off = (dsp.loop_len_frames - 1u - i) * 2u;

      dsp.loop_buf[start_off] = static_cast<int16_t>(static_cast<float>(dsp.loop_buf[start_off]) * gain);
      dsp.loop_buf[start_off + 1u] = static_cast<int16_t>(static_cast<float>(dsp.loop_buf[start_off + 1u]) * gain);
      dsp.loop_buf[end_off] = static_cast<int16_t>(static_cast<float>(dsp.loop_buf[end_off]) * gain);
      dsp.loop_buf[end_off + 1u] = static_cast<int16_t>(static_cast<float>(dsp.loop_buf[end_off + 1u]) * gain);
    }
  }

  void SynthGenerator::__processLooper(int32_t loop_trigger_offset)
  {
    DspState& dsp = *_dsp;
    const SynthTargetParams& tgt = dsp.block_tgt;
    const float loop_vol = dsp.smooth_loop_vol;
    const float overdub_fb = tgt.overdub_fb;

    xSemaphoreTake(_loop_mutex, portMAX_DELAY);
    float eff_loop_speed = dsp.smooth_loop_speed;
    if (tgt.loop_sync_bpm && dsp.loop_base_bpm > 1.0f)
      eff_loop_speed = synthClampFloat(eff_loop_speed * (tgt.bpm / dsp.loop_base_bpm), SYNTH_MIN_LOOP_SPEED, SYNTH_MAX_LOOP_SPEED);

    if (dsp.loop_buf && !dsp.loop_write_locked)
    {
      int16_t* loop_buf = dsp.loop_buf;
      const bool loop_reverse = tgt.loop_reverse;
      const float loop_scale = loop_vol * SYNTH_INV_LOOP_HEADROOM_SCALE;

      for (uint32_t s{0u}; s < SYNTH_BLOCK_FRAMES; ++s)
      {
        if (static_cast<int32_t>(s) == loop_trigger_offset && dsp.pending_loop_cmd != 0u)
        {
          const uint8_t cmd_to_run = dsp.pending_loop_cmd;
          const bool mutating = (cmd_to_run == SYNTH_CMD_LOOP_REC_START) ||
              (cmd_to_run == SYNTH_CMD_LOOP_REC_STOP) || (cmd_to_run == SYNTH_CMD_LOOP_CLEAR);
          if (!dsp.loop_read_locked || !mutating)
          {
            dsp.pending_loop_cmd = 0u;
            __executeLoopTransition(cmd_to_run);
          }
        }

        if (dsp.looper_state == LooperState::RECORDING)
        {
          if (!dsp.loop_read_locked)
          {
            const uint32_t offset = dsp.loop_len_frames * 2u;
            loop_buf[offset] = static_cast<int16_t>(synthSoftClipHeadroom(dsp.live_l[s]) * SYNTH_LOOP_HEADROOM_SCALE);
            loop_buf[offset + 1u] = static_cast<int16_t>(synthSoftClipHeadroom(dsp.live_r[s]) * SYNTH_LOOP_HEADROOM_SCALE);
            ++dsp.loop_len_frames;

            if (dsp.loop_len_frames >= dsp.max_loop_frames)
            {
              __applyLoopSeamFade();
              dsp.loop_pos_frame = 0u;
              dsp.loop_pos_frac = 0.0f;
              dsp.looper_state = LooperState::PLAYING;
              dsp.pending_loop_cmd = 0u;
            }
          }
        }
        else if (dsp.looper_state == LooperState::PLAYING)
        {
          const uint32_t len = dsp.loop_len_frames;
          if (len > 0u)
          {
            const uint32_t idx0 = dsp.loop_pos_frame;
            const uint32_t idx1 = (idx0 + 1u < len) ? (idx0 + 1u) : 0u;
            const float frac = dsp.loop_pos_frac;
            const float l0 = static_cast<float>(loop_buf[idx0 * 2u]);
            const float r0 = static_cast<float>(loop_buf[idx0 * 2u + 1u]);
            const float l1 = static_cast<float>(loop_buf[idx1 * 2u]);
            const float r1 = static_cast<float>(loop_buf[idx1 * 2u + 1u]);

            dsp.live_l[s] += (l0 + (l1 - l0) * frac) * loop_scale;
            dsp.live_r[s] += (r0 + (r1 - r0) * frac) * loop_scale;

            if (!loop_reverse)
            {
              const float next_frac = frac + eff_loop_speed;
              const uint32_t step_int = static_cast<uint32_t>(next_frac);
              dsp.loop_pos_frac = next_frac - static_cast<float>(step_int);
              uint32_t next_frame = idx0 + step_int;
              while (next_frame >= len)
                next_frame -= len;
              dsp.loop_pos_frame = next_frame;
            }
            else
            {
              const float next_frac = frac - eff_loop_speed;
              if (next_frac < 0.0f)
              {
                uint32_t borrow = static_cast<uint32_t>(-next_frac) + 1u;
                float wrapped = next_frac + static_cast<float>(borrow);
                if (wrapped >= 1.0f)
                {
                  wrapped = 0.0f;
                  --borrow;
                }
                dsp.loop_pos_frac = wrapped;
                while (borrow >= len)
                  borrow -= len;
                dsp.loop_pos_frame = (idx0 >= borrow) ? (idx0 - borrow) : (idx0 + len - borrow);
              }
              else
              {
                dsp.loop_pos_frac = next_frac;
              }
            }
          }
        }
        else if (dsp.looper_state == LooperState::OVERDUBBING)
        {
          if (dsp.loop_len_frames > 0u)
          {
            const uint32_t offset = dsp.loop_pos_frame * 2u;
            const float old_l = static_cast<float>(loop_buf[offset]) * SYNTH_INV_LOOP_HEADROOM_SCALE;
            const float old_r = static_cast<float>(loop_buf[offset + 1u]) * SYNTH_INV_LOOP_HEADROOM_SCALE;

            if (!dsp.loop_read_locked)
            {
              const float new_l = synthSoftClipHeadroom(old_l * overdub_fb + dsp.live_l[s]);
              const float new_r = synthSoftClipHeadroom(old_r * overdub_fb + dsp.live_r[s]);
              loop_buf[offset] = static_cast<int16_t>(new_l * SYNTH_LOOP_HEADROOM_SCALE);
              loop_buf[offset + 1u] = static_cast<int16_t>(new_r * SYNTH_LOOP_HEADROOM_SCALE);
            }

            dsp.live_l[s] += old_l * loop_vol;
            dsp.live_r[s] += old_r * loop_vol;

            if (++dsp.loop_pos_frame >= dsp.loop_len_frames)
              dsp.loop_pos_frame = 0u;
          }
        }
      }
    }

    portENTER_CRITICAL(&_state_mux);
    dsp.snap_looper_state = dsp.looper_state;
    dsp.snap_loop_len_frames = dsp.loop_len_frames;
    dsp.snap_loop_pos_frame = dsp.loop_pos_frame;
    dsp.snap_loop_pending = (dsp.pending_loop_cmd != 0u);
    portEXIT_CRITICAL(&_state_mux);
    xSemaphoreGive(_loop_mutex);
  }
}  // namespace pixeler
