#include "SynthInternal.h"

static constexpr float CHORUS_RATE_HZ{0.65f};
static constexpr float CHORUS_BASE_SEC{0.011f};
static constexpr float CHORUS_DEPTH_SEC{0.005f};
static constexpr float MAX_CHORUS_MIX{0.70f};

static constexpr float MAX_DELAY_FEEDBACK{0.82f};
static constexpr float MAX_DELAY_MIX{0.80f};
static constexpr float DELAY_LP_COEFF{0.35f};
static constexpr float DELAY_TIME_SMOOTH{0.0025f};

static constexpr float REVERB_INPUT_GAIN{0.14f};
static constexpr float REVERB_COMB_OUT_SCALE{0.25f};
static constexpr float REVERB_MIN_FEEDBACK{0.60f};
static constexpr float REVERB_FEEDBACK_SPAN{0.30f};
static constexpr float REVERB_MIN_DAMP{0.10f};
static constexpr float REVERB_DAMP_SPAN{0.65f};
static constexpr float ALLPASS_FEEDBACK{0.5f};

static constexpr float METRO_ACCENT_HZ{1200.0f};
static constexpr float METRO_BEAT_HZ{800.0f};
static constexpr float METRO_GAIN{0.45f};

static constexpr float MASTER_MAKEUP_GAIN{3.15f};
static constexpr float LIMITER_THRESH{0.75f};
static constexpr float LIMITER_HEAD{0.20f};
static constexpr float INV_LIMITER_HEAD{1.0f / 0.20f};
static constexpr float DC_BLOCKER_R{0.9985f};
static constexpr float INV_PCM16_SCALE{1.0f / 32768.0f};

namespace pixeler
{
  void SynthGenerator::__clearReverb()
  {
    DspState& dsp = *_dsp;
    memset(dsp.reverb_mem, 0, dsp.reverb_total_samples * sizeof(float));
    for (uint32_t i{0u}; i < SYNTH_REVERB_NUM_COMBS; ++i)
    {
      dsp.comb_l[i].filter_store = 0.0f;
      dsp.comb_l[i].idx = 0u;
      dsp.comb_r[i].filter_store = 0.0f;
      dsp.comb_r[i].idx = 0u;
    }
    for (uint32_t i{0u}; i < SYNTH_REVERB_NUM_ALLPASS; ++i)
    {
      dsp.ap_l[i].idx = 0u;
      dsp.ap_r[i].idx = 0u;
    }
    dsp.reverb_active = false;
  }

  void SynthGenerator::__processEffects()
  {
    DspState& dsp = *_dsp;
    const SynthTargetParams& tgt = dsp.block_tgt;
    const float sr_f = static_cast<float>(_sample_rate);

    if (dsp.smooth_drive > SYNTH_EFFECT_OFF_THRESHOLD)
    {
      const float pre_gain = 1.0f + dsp.smooth_drive * 6.5f;
      const float post_gain = 1.0f / (1.0f + dsp.smooth_drive * 1.65f);
      for (uint32_t s{0u}; s < SYNTH_BLOCK_FRAMES; ++s)
      {
        dsp.synth_l[s] = synthFastTanh(dsp.synth_l[s] * pre_gain) * post_gain;
        dsp.synth_r[s] = synthFastTanh(dsp.synth_r[s] * pre_gain) * post_gain;
      }
    }

    if (dsp.smooth_bitcrush > SYNTH_EFFECT_OFF_THRESHOLD)
    {
      const float hold_step = 1.0f + dsp.smooth_bitcrush * dsp.smooth_bitcrush * 22.0f;
      const float levels = 128.0f * powf(2.0f, -dsp.smooth_bitcrush * 5.0f);
      const float inv_levels = 1.0f / levels;
      float bc_phase = dsp.bc_phase;
      float bc_hold_l = dsp.bc_hold_l;
      float bc_hold_r = dsp.bc_hold_r;

      for (uint32_t s{0u}; s < SYNTH_BLOCK_FRAMES; ++s)
      {
        bc_phase += 1.0f;
        if (bc_phase >= hold_step)
        {
          bc_phase -= hold_step;
          bc_hold_l = roundf(dsp.synth_l[s] * levels) * inv_levels;
          bc_hold_r = roundf(dsp.synth_r[s] * levels) * inv_levels;
        }
        dsp.synth_l[s] = bc_hold_l;
        dsp.synth_r[s] = bc_hold_r;
      }

      dsp.bc_phase = bc_phase;
      dsp.bc_hold_l = bc_hold_l;
      dsp.bc_hold_r = bc_hold_r;
    }

    if (dsp.smooth_chorus_mix > SYNTH_EFFECT_OFF_THRESHOLD)
      dsp.chorus_active = true;

    if (!dsp.chorus_active)
    {
      memcpy(dsp.live_l, dsp.synth_l, sizeof(dsp.live_l));
      memcpy(dsp.live_r, dsp.synth_r, sizeof(dsp.live_r));
    }
    else if (dsp.smooth_chorus_mix <= SYNTH_EFFECT_OFF_THRESHOLD && tgt.chorus_mix == 0.0f)
    {
      memcpy(dsp.live_l, dsp.synth_l, sizeof(dsp.live_l));
      memcpy(dsp.live_r, dsp.synth_r, sizeof(dsp.live_r));
      memset(dsp.chorus_buf, 0, SYNTH_CHORUS_BUF_LEN * sizeof(float));
      dsp.chorus_write_idx = 0u;
      dsp.chorus_active = false;
    }
    else
    {
      const float base_d = CHORUS_BASE_SEC * sr_f;
      const float depth_d = CHORUS_DEPTH_SEC * sr_f;
      const float lfo_inc = CHORUS_RATE_HZ * dsp.inv_sample_rate;
      const float mix = dsp.smooth_chorus_mix * MAX_CHORUS_MIX;
      const float dry_g = 1.0f - mix * 0.45f;
      float* cbuf = dsp.chorus_buf;
      const float* sine_lut = dsp.sine_lut;
      uint32_t w_idx = dsp.chorus_write_idx;
      float c_phase = dsp.chorus_lfo_phase;

      for (uint32_t s{0u}; s < SYNTH_BLOCK_FRAMES; ++s)
      {
        const float dry_l = dsp.synth_l[s];
        const float dry_r = dsp.synth_r[s];
        cbuf[w_idx] = (dry_l + dry_r) * 0.5f;

        const float lfo_s = synthSampleSineLut(sine_lut, c_phase);

        const float dl = base_d + depth_d * lfo_s;
        const uint32_t dl_i = static_cast<uint32_t>(dl);
        const float dl_f = dl - static_cast<float>(dl_i);
        const uint32_t rl0 = (w_idx - dl_i) & SYNTH_CHORUS_BUF_MASK;
        const uint32_t rl1 = (rl0 - 1u) & SYNTH_CHORUS_BUF_MASK;
        const float wet_l = cbuf[rl0] + (cbuf[rl1] - cbuf[rl0]) * dl_f;

        const float dr = base_d - depth_d * lfo_s;
        const uint32_t dr_i = static_cast<uint32_t>(dr);
        const float dr_f = dr - static_cast<float>(dr_i);
        const uint32_t rr0 = (w_idx - dr_i) & SYNTH_CHORUS_BUF_MASK;
        const uint32_t rr1 = (rr0 - 1u) & SYNTH_CHORUS_BUF_MASK;
        const float wet_r = cbuf[rr0] + (cbuf[rr1] - cbuf[rr0]) * dr_f;

        dsp.live_l[s] = dry_l * dry_g + wet_l * mix;
        dsp.live_r[s] = dry_r * dry_g + wet_r * mix;

        w_idx = (w_idx + 1u) & SYNTH_CHORUS_BUF_MASK;
        c_phase += lfo_inc;
        if (c_phase >= 1.0f)
          c_phase -= 1.0f;
      }

      dsp.chorus_write_idx = w_idx;
      dsp.chorus_lfo_phase = c_phase;
    }

    __renderDrums(dsp.drum_l, dsp.drum_r, SYNTH_BLOCK_FRAMES);
    if (tgt.drum_send_to_fx)
    {
      for (uint32_t s{0u}; s < SYNTH_BLOCK_FRAMES; ++s)
      {
        dsp.live_l[s] += dsp.drum_l[s];
        dsp.live_r[s] += dsp.drum_r[s];
      }
    }

    if (dsp.smooth_delay_mix > SYNTH_EFFECT_OFF_THRESHOLD)
      dsp.delay_active = true;

    if (dsp.delay_active)
    {
      if (dsp.smooth_delay_mix <= SYNTH_EFFECT_OFF_THRESHOLD && tgt.delay_mix == 0.0f)
      {
        memset(dsp.delay_buf_l, 0, dsp.delay_buf_len * sizeof(float));
        memset(dsp.delay_buf_r, 0, dsp.delay_buf_len * sizeof(float));
        dsp.delay_lp_l = 0.0f;
        dsp.delay_lp_r = 0.0f;
        dsp.delay_write_idx = 0u;
        dsp.delay_active = false;
      }
      else
      {
        float delay_sec = SYNTH_MIN_DELAY_SEC + (SYNTH_MAX_DELAY_SEC - SYNTH_MIN_DELAY_SEC) * dsp.smooth_delay_time;
        if (tgt.delay_sync == QuantizeGrid::STEP_16TH)
          delay_sec = 15.0f / tgt.bpm;
        else if (tgt.delay_sync == QuantizeGrid::STEP_8TH)
          delay_sec = 30.0f / tgt.bpm;
        else if (tgt.delay_sync == QuantizeGrid::BEAT)
          delay_sec = 60.0f / tgt.bpm;
        else if (tgt.delay_sync == QuantizeGrid::BAR)
          delay_sec = 240.0f / tgt.bpm;

        const float target_delay_samples = synthClampFloat(delay_sec * sr_f, 1.0f, static_cast<float>(dsp.delay_buf_len - 2u));
        const float fb = dsp.smooth_delay_fb * MAX_DELAY_FEEDBACK;
        const float mix = dsp.smooth_delay_mix * MAX_DELAY_MIX;
        const float dry_g = 1.0f - mix * 0.25f;
        const uint32_t buf_len = dsp.delay_buf_len;
        float* buf_l = dsp.delay_buf_l;
        float* buf_r = dsp.delay_buf_r;
        uint32_t w_idx = dsp.delay_write_idx;
        float lp_l = dsp.delay_lp_l;
        float lp_r = dsp.delay_lp_r;
        float cur_d = dsp.cur_delay_samples;
        const bool ping_pong = tgt.delay_ping_pong;
        const bool delay_moving = fabsf(target_delay_samples - cur_d) >= 1.0e-3f;
        if (!delay_moving)
          cur_d = target_delay_samples;

        uint32_t d_int = static_cast<uint32_t>(cur_d);
        float d_frac = cur_d - static_cast<float>(d_int);

        for (uint32_t s{0u}; s < SYNTH_BLOCK_FRAMES; ++s)
        {
          if (delay_moving)
          {
            cur_d += (target_delay_samples - cur_d) * DELAY_TIME_SMOOTH;
            d_int = static_cast<uint32_t>(cur_d);
            d_frac = cur_d - static_cast<float>(d_int);
          }

          const uint32_t r0 = (w_idx >= d_int) ? (w_idx - d_int) : (w_idx + buf_len - d_int);
          const uint32_t r1 = (r0 == 0u) ? (buf_len - 1u) : (r0 - 1u);

          const float del_l = buf_l[r0] + (buf_l[r1] - buf_l[r0]) * d_frac;
          const float del_r = buf_r[r0] + (buf_r[r1] - buf_r[r0]) * d_frac;
          lp_l += (del_l - lp_l) * DELAY_LP_COEFF;
          lp_r += (del_r - lp_r) * DELAY_LP_COEFF;

          const float dry_l = dsp.live_l[s];
          const float dry_r = dsp.live_r[s];

          if (ping_pong)
          {
            const float mono_in = (dry_l + dry_r) * 0.5f;
            buf_l[w_idx] = synthFlushDenormal(synthSoftClipHeadroom(mono_in + lp_r * fb));
            buf_r[w_idx] = synthFlushDenormal(synthSoftClipHeadroom(lp_l * fb));
          }
          else
          {
            buf_l[w_idx] = synthFlushDenormal(synthSoftClipHeadroom(dry_l + lp_l * fb));
            buf_r[w_idx] = synthFlushDenormal(synthSoftClipHeadroom(dry_r + lp_r * fb));
          }

          dsp.live_l[s] = dry_l * dry_g + del_l * mix;
          dsp.live_r[s] = dry_r * dry_g + del_r * mix;

          if (++w_idx >= buf_len)
            w_idx = 0u;
        }

        dsp.delay_write_idx = w_idx;
        dsp.delay_lp_l = synthFlushDenormal(lp_l);
        dsp.delay_lp_r = synthFlushDenormal(lp_r);
        dsp.cur_delay_samples = cur_d;
      }
    }

    if (dsp.smooth_reverb_mix > SYNTH_EFFECT_OFF_THRESHOLD)
      dsp.reverb_active = true;

    if (dsp.reverb_active)
    {
      if (dsp.smooth_reverb_mix <= SYNTH_EFFECT_OFF_THRESHOLD && tgt.reverb_mix == 0.0f)
      {
        __clearReverb();
      }
      else
      {
        memset(dsp.rev_l, 0, sizeof(dsp.rev_l));
        memset(dsp.rev_r, 0, sizeof(dsp.rev_r));

        const float in_scale = 0.5f * REVERB_INPUT_GAIN;
        for (uint32_t s{0u}; s < SYNTH_BLOCK_FRAMES; ++s)
          dsp.rev_in[s] = (dsp.live_l[s] + dsp.live_r[s]) * in_scale;

        const float fb = REVERB_MIN_FEEDBACK + dsp.smooth_reverb_room * REVERB_FEEDBACK_SPAN;
        const float damp1 = REVERB_MIN_DAMP + dsp.smooth_reverb_damp * REVERB_DAMP_SPAN;
        const float damp2 = 1.0f - damp1;

        for (uint32_t i{0u}; i < SYNTH_REVERB_NUM_COMBS; ++i)
        {
          SynthCombFilter& cl = dsp.comb_l[i];
          float* buf_l = cl.buf;
          const uint32_t len_l = cl.len;
          uint32_t idx_l = cl.idx;
          float store_l = cl.filter_store;

          for (uint32_t s{0u}; s < SYNTH_BLOCK_FRAMES; ++s)
          {
            const float out = buf_l[idx_l];
            store_l = out * damp2 + store_l * damp1;
            buf_l[idx_l] = synthFlushDenormal(dsp.rev_in[s] + store_l * fb);
            dsp.rev_l[s] += out;
            if (++idx_l >= len_l)
              idx_l = 0u;
          }
          cl.idx = idx_l;
          cl.filter_store = synthFlushDenormal(store_l);

          SynthCombFilter& cr = dsp.comb_r[i];
          float* buf_r = cr.buf;
          const uint32_t len_r = cr.len;
          uint32_t idx_r = cr.idx;
          float store_r = cr.filter_store;

          for (uint32_t s{0u}; s < SYNTH_BLOCK_FRAMES; ++s)
          {
            const float out = buf_r[idx_r];
            store_r = out * damp2 + store_r * damp1;
            buf_r[idx_r] = synthFlushDenormal(dsp.rev_in[s] + store_r * fb);
            dsp.rev_r[s] += out;
            if (++idx_r >= len_r)
              idx_r = 0u;
          }
          cr.idx = idx_r;
          cr.filter_store = synthFlushDenormal(store_r);
        }

        for (uint32_t i{0u}; i < SYNTH_REVERB_NUM_ALLPASS; ++i)
        {
          SynthAllpassFilter& al = dsp.ap_l[i];
          float* buf_l = al.buf;
          const uint32_t len_l = al.len;
          uint32_t idx_l = al.idx;

          for (uint32_t s{0u}; s < SYNTH_BLOCK_FRAMES; ++s)
          {
            const float in_val = dsp.rev_l[s];
            const float buf_out = buf_l[idx_l];
            const float v = in_val + buf_out * ALLPASS_FEEDBACK;
            dsp.rev_l[s] = buf_out - v * ALLPASS_FEEDBACK;
            buf_l[idx_l] = synthFlushDenormal(v);
            if (++idx_l >= len_l)
              idx_l = 0u;
          }
          al.idx = idx_l;

          SynthAllpassFilter& ar = dsp.ap_r[i];
          float* buf_r = ar.buf;
          const uint32_t len_r = ar.len;
          uint32_t idx_r = ar.idx;

          for (uint32_t s{0u}; s < SYNTH_BLOCK_FRAMES; ++s)
          {
            const float in_val = dsp.rev_r[s];
            const float buf_out = buf_r[idx_r];
            const float v = in_val + buf_out * ALLPASS_FEEDBACK;
            dsp.rev_r[s] = buf_out - v * ALLPASS_FEEDBACK;
            buf_r[idx_r] = synthFlushDenormal(v);
            if (++idx_r >= len_r)
              idx_r = 0u;
          }
          ar.idx = idx_r;
        }

        const float wet = dsp.smooth_reverb_mix * REVERB_COMB_OUT_SCALE;
        const float dry_gain = 1.0f - dsp.smooth_reverb_mix * 0.40f;
        for (uint32_t s{0u}; s < SYNTH_BLOCK_FRAMES; ++s)
        {
          dsp.live_l[s] = dsp.live_l[s] * dry_gain + dsp.rev_l[s] * wet;
          dsp.live_r[s] = dsp.live_r[s] * dry_gain + dsp.rev_r[s] * wet;
        }
      }
    }

    if (!tgt.drum_send_to_fx)
    {
      for (uint32_t s{0u}; s < SYNTH_BLOCK_FRAMES; ++s)
      {
        dsp.live_l[s] += dsp.drum_l[s];
        dsp.live_r[s] += dsp.drum_r[s];
      }
    }
  }

  void SynthGenerator::__processMasterOut(int32_t metro_trigger_offset, bool metro_trigger_accent, uint8_t active_voices)
  {
    DspState& dsp = *_dsp;
    const SynthTargetParams& tgt = dsp.block_tgt;

    if (metro_trigger_offset >= 0 || dsp.metro_env > SYNTH_EFFECT_OFF_THRESHOLD)
    {
      const float metro_vol = tgt.metro_vol * METRO_GAIN;
      for (uint32_t s{0u}; s < SYNTH_BLOCK_FRAMES; ++s)
      {
        if (static_cast<int32_t>(s) == metro_trigger_offset)
        {
          dsp.metro_phase = 0.0f;
          dsp.metro_freq = metro_trigger_accent ? METRO_ACCENT_HZ : METRO_BEAT_HZ;
          dsp.metro_env = metro_trigger_accent ? 1.0f : 0.65f;
        }

        if (dsp.metro_env > SYNTH_EFFECT_OFF_THRESHOLD)
        {
          const float click = synthSampleSineLut(dsp.sine_lut, dsp.metro_phase) * dsp.metro_env * metro_vol;
          dsp.live_l[s] += click;
          dsp.live_r[s] += click;

          dsp.metro_phase += dsp.metro_freq * dsp.inv_sample_rate;
          if (dsp.metro_phase >= 1.0f)
            dsp.metro_phase -= 1.0f;

          dsp.metro_env *= dsp.metro_decay_mult;
        }
      }

      if (dsp.metro_env <= SYNTH_EFFECT_OFF_THRESHOLD)
        dsp.metro_env = 0.0f;
    }

    int16_t pcm[SYNTH_BLOCK_FRAMES / 4u];
    int16_t pcm32[SYNTH_BLOCK_FRAMES * 2u];
    uint32_t pcm8_read{0u};
    uint32_t pcm32_read{0u};

    portENTER_CRITICAL(&_state_mux);
    const float synth_level = _synth_level;
    const float pcm8_level = _pcm8_level;
    const float pcm32_level = _pcm32_level;

    if (_pcm_count > 0u)
    {
      pcm8_read = (_pcm_count < SYNTH_BLOCK_FRAMES / 4u) ? _pcm_count : (SYNTH_BLOCK_FRAMES / 4u);
      const uint32_t first = (640u - _pcm_tail < pcm8_read) ? (640u - _pcm_tail) : pcm8_read;
      memcpy(pcm, _pcm_8k + _pcm_tail, first * sizeof(int16_t));
      if (pcm8_read > first)
        memcpy(pcm + first, _pcm_8k, (pcm8_read - first) * sizeof(int16_t));

      _pcm_tail = static_cast<uint16_t>((_pcm_tail + pcm8_read) % 640u);
      _pcm_count = static_cast<uint16_t>(_pcm_count - pcm8_read);
    }

    if (_pcm32_count > 0u)
    {
      pcm32_read = (_pcm32_count < SYNTH_BLOCK_FRAMES) ? _pcm32_count : SYNTH_BLOCK_FRAMES;
      const uint32_t first = (1024u - _pcm32_tail < pcm32_read) ? (1024u - _pcm32_tail) : pcm32_read;
      memcpy(pcm32, _pcm_32k + _pcm32_tail * 2u, first * 2u * sizeof(int16_t));
      if (pcm32_read > first)
        memcpy(pcm32 + first * 2u, _pcm_32k, (pcm32_read - first) * 2u * sizeof(int16_t));

      _pcm32_tail = static_cast<uint16_t>((_pcm32_tail + pcm32_read) & 1023u);
      _pcm32_count = static_cast<uint16_t>(_pcm32_count - pcm32_read);
    }
    portEXIT_CRITICAL(&_state_mux);

    if (pcm8_read > 0u || pcm32_read > 0u)
    {
      if (pcm8_read < SYNTH_BLOCK_FRAMES / 4u)
        memset(pcm + pcm8_read, 0, (SYNTH_BLOCK_FRAMES / 4u - pcm8_read) * sizeof(int16_t));
      if (pcm32_read < SYNTH_BLOCK_FRAMES)
        memset(pcm32 + pcm32_read * 2u, 0, (SYNTH_BLOCK_FRAMES - pcm32_read) * 2u * sizeof(int16_t));

      const float pcm8_scale = pcm8_level * INV_PCM16_SCALE;
      const float pcm32_scale = pcm32_level * INV_PCM16_SCALE;
      for (uint32_t i{0u}; i < SYNTH_BLOCK_FRAMES; ++i)
      {
        const float sample = static_cast<float>(pcm[i >> 2u]) * pcm8_scale;
        dsp.live_l[i] = dsp.live_l[i] * synth_level + sample + static_cast<float>(pcm32[i * 2u]) * pcm32_scale;
        dsp.live_r[i] = dsp.live_r[i] * synth_level + sample + static_cast<float>(pcm32[i * 2u + 1u]) * pcm32_scale;
      }
    }
    else if (synth_level != 1.0f)
    {
      for (uint32_t i{0u}; i < SYNTH_BLOCK_FRAMES; ++i)
      {
        dsp.live_l[i] *= synth_level;
        dsp.live_r[i] *= synth_level;
      }
    }

    const float master_vol = dsp.smooth_master_vol * MASTER_MAKEUP_GAIN;
    float dc_in_l = dsp.dc_prev_in_l;
    float dc_out_l = dsp.dc_prev_out_l;
    float dc_in_r = dsp.dc_prev_in_r;
    float dc_out_r = dsp.dc_prev_out_r;
    float lim_env = dsp.lim_env;
    const float lim_att = dsp.lim_attack_coeff;
    const float lim_rel = dsp.lim_release_coeff;
    float block_peak{0.0f};

    for (uint32_t s{0u}; s < SYNTH_BLOCK_FRAMES; ++s)
    {
      const float x_l = dsp.live_l[s] * master_vol;
      const float x_r = dsp.live_r[s] * master_vol;

      const float dc_l = x_l - dc_in_l + DC_BLOCKER_R * dc_out_l;
      dc_in_l = x_l;
      dc_out_l = dc_l;

      const float dc_r = x_r - dc_in_r + DC_BLOCKER_R * dc_out_r;
      dc_in_r = x_r;
      dc_out_r = dc_r;

      const float mag = fmaxf(fabsf(dc_l), fabsf(dc_r));
      if (mag > lim_env)
        lim_env += (mag - lim_env) * lim_att;
      else
        lim_env += (mag - lim_env) * lim_rel;

      float lim_gain{1.0f};
      if (lim_env > LIMITER_THRESH)
      {
        const float excess = (lim_env - LIMITER_THRESH) * INV_LIMITER_HEAD;
        const float target_lvl = LIMITER_THRESH + LIMITER_HEAD * (excess / (1.0f + excess));
        lim_gain = target_lvl / lim_env;
      }

      const float out_l = synthSoftLimitUnit(dc_l * lim_gain);
      const float out_r = synthSoftLimitUnit(dc_r * lim_gain);
      const float out_mag = fmaxf(fabsf(out_l), fabsf(out_r));
      if (out_mag > block_peak)
        block_peak = out_mag;

      const uint32_t out_off = s * 2u;
      dsp.i2s_buf[out_off] = static_cast<int16_t>(out_l * SYNTH_PCM16_MAX_F);
      dsp.i2s_buf[out_off + 1u] = static_cast<int16_t>(out_r * SYNTH_PCM16_MAX_F);
    }

    dsp.dc_prev_in_l = dc_in_l;
    dsp.dc_prev_out_l = synthFlushDenormal(dc_out_l);
    dsp.dc_prev_in_r = dc_in_r;
    dsp.dc_prev_out_r = synthFlushDenormal(dc_out_r);
    dsp.lim_env = synthFlushDenormal(lim_env);

    portENTER_CRITICAL(&_state_mux);
    dsp.snap_active_voices = active_voices;
    dsp.snap_beat = static_cast<uint8_t>(dsp.clock_step_16th >> 2u);
    dsp.snap_seq_step = dsp.seq_step;
    dsp.snap_drum_step = dsp.drum_step;
    dsp.snap_peak_level = (block_peak > dsp.snap_peak_level) ? block_peak : (dsp.snap_peak_level * 0.88f);
    portEXIT_CRITICAL(&_state_mux);
  }
}  // namespace pixeler
