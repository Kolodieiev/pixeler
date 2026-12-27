#pragma once

#include <cmath>
#include <cstring>

#include "SynthGenerator.h"

namespace pixeler
{
  inline constexpr uint32_t SYNTH_BLOCK_FRAMES{128u};
  inline constexpr uint32_t SYNTH_SINE_LUT_SIZE{256u};
  inline constexpr float SYNTH_SINE_LUT_SIZE_F{256.0f};
  inline constexpr uint32_t SYNTH_SVF_G_LUT_SIZE{256u};
  inline constexpr float SYNTH_SVF_G_LUT_SIZE_F{256.0f};
  inline constexpr uint32_t SYNTH_MAX_VOICES{8u};
  inline constexpr uint32_t SYNTH_DRUM_COUNT{8u};
  inline constexpr uint32_t SYNTH_MAX_HELD_KEYS{8u};
  inline constexpr uint32_t SYNTH_MAX_SEQ_STEPS{32u};
  inline constexpr uint32_t SYNTH_MAX_SEQ_STEP_NOTES{4u};
  inline constexpr uint32_t SYNTH_CMD_QUEUE_SIZE{64u};
  inline constexpr uint32_t SYNTH_CMD_QUEUE_MASK{SYNTH_CMD_QUEUE_SIZE - 1u};
  inline constexpr uint32_t SYNTH_CHORUS_BUF_LEN{2048u};
  inline constexpr uint32_t SYNTH_CHORUS_BUF_MASK{SYNTH_CHORUS_BUF_LEN - 1u};
  inline constexpr uint32_t SYNTH_REVERB_NUM_COMBS{4u};
  inline constexpr uint32_t SYNTH_REVERB_NUM_ALLPASS{2u};
  inline constexpr uint32_t SYNTH_MIN_LOOP_FRAMES{256u};

  inline constexpr float SYNTH_PI_F{3.14159265f};
  inline constexpr float SYNTH_TWO_PI_F{6.28318530f};
  inline constexpr float SYNTH_LN_1000_F{6.90775528f};
  inline constexpr float SYNTH_INV_INT32_MAX_F{4.65661287e-10f};
  inline constexpr float SYNTH_MIN_FREQ_HZ{20.0f};
  inline constexpr float SYNTH_PARAM_DEADBAND{0.002f};
  inline constexpr float SYNTH_CENTER_DEADZONE{0.025f};
  inline constexpr float SYNTH_DENORMAL_THRESHOLD{1.0e-18f};
  inline constexpr float SYNTH_EFFECT_OFF_THRESHOLD{0.0005f};
  inline constexpr float SYNTH_ENV_SILENCE_THRESHOLD{1.0e-4f};

  inline constexpr float SYNTH_MIN_BPM{40.0f};
  inline constexpr float SYNTH_MAX_BPM{240.0f};
  inline constexpr float SYNTH_DEFAULT_BPM{120.0f};
  inline constexpr float SYNTH_MAX_SWING_AMOUNT{0.36f};

  inline constexpr float SYNTH_MIN_DELAY_SEC{0.02f};
  inline constexpr float SYNTH_MAX_DELAY_SEC{0.95f};

  inline constexpr float SYNTH_MIN_LOOP_SPEED{0.25f};
  inline constexpr float SYNTH_MAX_LOOP_SPEED{4.0f};
  inline constexpr float SYNTH_LOOP_HEADROOM_SCALE{16383.0f};
  inline constexpr float SYNTH_INV_LOOP_HEADROOM_SCALE{1.0f / 16383.0f};
  inline constexpr float SYNTH_PCM16_MAX_F{32767.0f};
  inline constexpr float SYNTH_WAV_LIMIT_KNEE{0.78f};
  inline constexpr float SYNTH_WAV_LIMIT_HEAD{0.20f};
  inline constexpr float SYNTH_INV_WAV_LIMIT_HEAD{1.0f / 0.20f};

  inline constexpr uint8_t SYNTH_MIDI_NOTE_NONE{0xFFu};

  inline constexpr uint8_t SYNTH_VOICE_SRC_MANUAL{0u};
  inline constexpr uint8_t SYNTH_VOICE_SRC_SEQ{1u};
  inline constexpr uint8_t SYNTH_VOICE_SRC_ARP{2u};
  inline constexpr int32_t SYNTH_VOICE_ID_ALL{-1};

  inline constexpr uint8_t SYNTH_CMD_NOTE_ON{1u};
  inline constexpr uint8_t SYNTH_CMD_NOTE_ON_BASE{2u};
  inline constexpr uint8_t SYNTH_CMD_NOTE_OFF{3u};
  inline constexpr uint8_t SYNTH_CMD_ALL_NOTES_OFF{4u};
  inline constexpr uint8_t SYNTH_CMD_STOP_ALL_SOUND{5u};
  inline constexpr uint8_t SYNTH_CMD_LOOP_REC_START{6u};
  inline constexpr uint8_t SYNTH_CMD_LOOP_REC_STOP{7u};
  inline constexpr uint8_t SYNTH_CMD_LOOP_OVERDUB_START{8u};
  inline constexpr uint8_t SYNTH_CMD_LOOP_OVERDUB_STOP{9u};
  inline constexpr uint8_t SYNTH_CMD_LOOP_PLAY{10u};
  inline constexpr uint8_t SYNTH_CMD_LOOP_STOP{11u};
  inline constexpr uint8_t SYNTH_CMD_LOOP_CLEAR{12u};
  inline constexpr uint8_t SYNTH_CMD_DRUM_TRIGGER{13u};
  inline constexpr uint8_t SYNTH_CMD_RESET_TRANSPORT{14u};
  inline constexpr uint8_t SYNTH_CMD_NOTE_LEVEL{15u};
  inline constexpr uint8_t SYNTH_CMD_NOTE_TIMBRE{16u};

  inline constexpr uint8_t SYNTH_ENV_IDLE{0u};
  inline constexpr uint8_t SYNTH_ENV_ATTACK{1u};
  inline constexpr uint8_t SYNTH_ENV_DECAY{2u};
  inline constexpr uint8_t SYNTH_ENV_SUSTAIN{3u};
  inline constexpr uint8_t SYNTH_ENV_RELEASE{4u};

  inline constexpr uint16_t SYNTH_SCALE_MASKS[6]{0x0FFFu, 0x0AB5u, 0x05ADu, 0x04A9u, 0x0295u, 0x06ADu};

  struct SynthTimbreProfile
  {
    float attack;
    float decay;
    float sustain;
    float release;
    WaveType wave;
  };

  extern const SynthTimbreProfile SYNTH_TIMBRE_PROFILES[static_cast<uint8_t>(NoteTimbre::COUNT)];

  struct SynthVoice
  {
    float phase;
    float phase2;
    float phase3;
    float sub_phase;
    float freq_hz;
    float target_freq_hz;
    float env;
    float vel;
    float svf_ic1eq;
    float svf_ic2eq;
    float svf_a1;
    float svf_a2;
    float svf_a3;
    float svf_k;
    float last_cutoff;
    float last_res;
    float prev_sample;
    float steal_sample;
    float steal_fade;
    uint32_t age;
    uint32_t auto_off_samples;
    uint8_t id;
    uint8_t src;
    uint8_t stage;
    NoteTimbre timbre;
    bool gate;
    bool use_base_freq;
    bool slide;
  };

  struct SynthDrumVoice
  {
    float phase;
    float phase2;
    float env;
    float pitch_env;
    float click_env;
    float hp_state;
    float hp_prev_in;
    float lp_state;
    float vel;
    float tune_mult;
    float decay_mult;
    float pitch_decay_mult;
    float clap_timer;
    uint8_t clap_bursts;
    bool active;
  };

  struct SynthPendingNote
  {
    float freq_hz;
    uint8_t id;
    bool active;
    bool released_early;
    bool use_base_freq;
  };

  struct SynthHeldKey
  {
    float freq_hz;
    uint8_t id;
    bool pressed;
  };

  struct SynthSeqStep
  {
    uint8_t notes[SYNTH_MAX_SEQ_STEP_NOTES];
    uint8_t count;
    bool accent;
    bool slide;
  };

  struct SynthDrumStep
  {
    uint8_t mask;
    uint8_t accent_mask;
  };

  struct SynthCombFilter
  {
    float* buf;
    float filter_store;
    uint32_t len;
    uint32_t idx;
  };

  struct SynthAllpassFilter
  {
    float* buf;
    uint32_t len;
    uint32_t idx;
  };

  struct SynthAudioCmd
  {
    float value;
    uint8_t type;
    uint8_t id;
    uint8_t param;
  };

  struct SynthTargetParams
  {
    float base_freq_hz;
    float bpm;
    float swing;
    float metro_vol;
    float seq_gate;
    float detune;
    float pulse_width;
    float sub_osc_level;
    float noise_level;
    float stereo_spread;
    float glide;
    float attack;
    float decay;
    float sustain;
    float release;
    float cutoff;
    float resonance;
    float filter_env;
    float lfo_rate;
    float lfo_depth;
    float drive;
    float bitcrush;
    float chorus_mix;
    float delay_time;
    float delay_feedback;
    float delay_mix;
    float reverb_room;
    float reverb_damp;
    float reverb_mix;
    float master_vol;
    float drum_vol;
    float drum_track_vol[SYNTH_DRUM_COUNT];
    float drum_track_tune[SYNTH_DRUM_COUNT];
    float drum_track_decay[SYNTH_DRUM_COUNT];
    float loop_vol;
    float overdub_fb;
    float loop_speed;
    int8_t octave_shift;
    int8_t seq_transpose;
    uint8_t scale_root;
    uint8_t seq_len;
    uint8_t drum_len;
    uint8_t arp_octaves;
    uint8_t drum_mute_mask;
    WaveType wave_type;
    FilterType filter_type;
    ScaleType scale_type;
    LfoTarget lfo_target;
    LfoWave lfo_wave;
    QuantizeGrid note_quantize;
    QuantizeGrid loop_quantize;
    QuantizeGrid delay_sync;
    QuantizeGrid arp_rate;
    ArpMode arp_mode;
    bool mono_mode;
    bool metro_enabled;
    bool seq_enabled;
    bool seq_record;
    bool arp_latch;
    bool drum_enabled;
    bool drum_record;
    bool drum_send_to_fx;
    bool delay_ping_pong;
    bool loop_reverse;
    bool loop_sync_bpm;
  };

  struct SynthGenerator::DspState
  {
    float sine_lut[SYNTH_SINE_LUT_SIZE + 1u];
    float svf_g_lut[SYNTH_SVF_G_LUT_SIZE + 1u];
    float synth_l[SYNTH_BLOCK_FRAMES];
    float synth_r[SYNTH_BLOCK_FRAMES];
    float drum_l[SYNTH_BLOCK_FRAMES];
    float drum_r[SYNTH_BLOCK_FRAMES];
    float live_l[SYNTH_BLOCK_FRAMES];
    float live_r[SYNTH_BLOCK_FRAMES];
    float rev_in[SYNTH_BLOCK_FRAMES];
    float rev_l[SYNTH_BLOCK_FRAMES];
    float rev_r[SYNTH_BLOCK_FRAMES];
    int16_t i2s_buf[SYNTH_BLOCK_FRAMES * 2u];

    SynthVoice voices[SYNTH_MAX_VOICES];
    SynthDrumVoice drums[SYNTH_DRUM_COUNT];
    SynthPendingNote pending_notes[SYNTH_MAX_VOICES];
    SynthHeldKey held_keys[SYNTH_MAX_HELD_KEYS];
    SynthSeqStep seq_steps[SYNTH_MAX_SEQ_STEPS];
    SynthDrumStep drum_steps[SYNTH_MAX_SEQ_STEPS];
    SynthAudioCmd cmd_queue[SYNTH_CMD_QUEUE_SIZE];
    SynthAudioCmd local_cmds[SYNTH_CMD_QUEUE_SIZE];
    SynthCombFilter comb_l[SYNTH_REVERB_NUM_COMBS];
    SynthCombFilter comb_r[SYNTH_REVERB_NUM_COMBS];
    SynthAllpassFilter ap_l[SYNTH_REVERB_NUM_ALLPASS];
    SynthAllpassFilter ap_r[SYNTH_REVERB_NUM_ALLPASS];
    SynthTargetParams target;
    SynthTargetParams block_tgt;

    float* chorus_buf;
    float* delay_buf_l;
    float* delay_buf_r;
    float* reverb_mem;
    int16_t* loop_buf;

    float inv_sample_rate;
    float max_freq_hz;
    float drum_click_decay;
    float slide_glide_coeff;
    float smooth_cutoff;
    float smooth_resonance;
    float smooth_filter_env;
    float smooth_lfo_rate;
    float smooth_lfo_depth;
    float smooth_drive;
    float smooth_bitcrush;
    float smooth_chorus_mix;
    float smooth_delay_time;
    float smooth_delay_fb;
    float smooth_delay_mix;
    float smooth_reverb_room;
    float smooth_reverb_damp;
    float smooth_reverb_mix;
    float smooth_master_vol;
    float smooth_drum_vol;
    float smooth_loop_vol;
    float smooth_loop_speed;
    float smooth_pulse_width;
    float smooth_sub_level;
    float smooth_noise_level;
    float smooth_stereo_spread;
    float smooth_detune;
    float smooth_glide;
    float smooth_sustain;

    float lfo_phase;
    float lfo_sh_val;
    float prev_lfo_amp_gain;

    float bc_phase;
    float bc_hold_l;
    float bc_hold_r;
    float chorus_lfo_phase;
    float delay_lp_l;
    float delay_lp_r;
    float cur_delay_samples;

    float step_sample_pos;
    float cur_step_len;
    float metro_phase;
    float metro_freq;
    float metro_env;
    float metro_decay_mult;

    float loop_pos_frac;
    float loop_base_bpm;

    float dc_prev_in_l;
    float dc_prev_out_l;
    float dc_prev_in_r;
    float dc_prev_out_r;
    float lim_env;
    float lim_attack_coeff;
    float lim_release_coeff;
    float timbre_attack_inc[static_cast<uint8_t>(NoteTimbre::COUNT)];
    float timbre_decay_mult[static_cast<uint8_t>(NoteTimbre::COUNT)];
    float timbre_release_mult[static_cast<uint8_t>(NoteTimbre::COUNT)];
    float snap_peak_level;

    uint32_t chorus_write_idx;
    uint32_t delay_buf_len;
    uint32_t delay_write_idx;
    uint32_t reverb_total_samples;
    uint32_t max_loop_frames;
    uint32_t loop_len_frames;
    uint32_t loop_pos_frame;
    uint32_t voice_age_counter;
    uint32_t noise_state;

    uint32_t snap_loop_len_frames;
    uint32_t snap_loop_pos_frame;

    int8_t arp_index;
    int8_t arp_dir;
    uint8_t held_key_count;
    uint8_t physical_key_count;
    uint8_t clock_step_16th;
    uint8_t seq_step;
    uint8_t drum_step;
    uint8_t pending_loop_cmd;
    uint8_t cmd_head;
    uint8_t cmd_tail;
    uint8_t snap_active_voices;
    uint8_t snap_beat;
    uint8_t snap_seq_step;
    uint8_t snap_drum_step;

    LooperState looper_state;
    LooperState snap_looper_state;
    FilterType prev_filter_type;
    ArpMode prev_arp_mode;
    bool prev_seq_enabled;
    bool prev_drum_enabled;
    bool chorus_active;
    bool delay_active;
    bool reverb_active;
    bool loop_write_locked;
    bool loop_read_locked;
    bool snap_loop_io_busy;
    bool snap_loop_pending;
  };

  inline float synthClampFloat(float val, float min_val, float max_val)
  {
    if (val < min_val)
      return min_val;
    if (val > max_val)
      return max_val;

    return val;
  }

  inline float synthFastTanh(float x)
  {
    if (x < -3.0f)
      return -1.0f;
    if (x > 3.0f)
      return 1.0f;

    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
  }

  inline float synthSoftClipHeadroom(float x)
  {
    const float ax = fabsf(x);
    return (2.0f * x) / (2.0f + ax);
  }

  inline float synthSoftLimitUnit(float x)
  {
    const float ax = fabsf(x);
    if (ax <= SYNTH_WAV_LIMIT_KNEE)
      return x;

    const float excess = (ax - SYNTH_WAV_LIMIT_KNEE) * SYNTH_INV_WAV_LIMIT_HEAD;
    const float limited = SYNTH_WAV_LIMIT_KNEE + SYNTH_WAV_LIMIT_HEAD * (excess / (1.0f + excess));
    return (x < 0.0f) ? -limited : limited;
  }

  inline float synthFlushDenormal(float x)
  {
    return (fabsf(x) < SYNTH_DENORMAL_THRESHOLD) ? 0.0f : x;
  }

  inline float synthApplyCenterDeadzone(float norm)
  {
    const float diff = norm - 0.5f;
    if (fabsf(diff) <= SYNTH_CENTER_DEADZONE)
      return 0.5f;

    const float sign = (diff > 0.0f) ? 1.0f : -1.0f;
    const float scaled = (fabsf(diff) - SYNTH_CENTER_DEADZONE) / (0.5f - SYNTH_CENTER_DEADZONE);
    return 0.5f + sign * 0.5f * scaled;
  }

  inline bool synthUpdateNormParam(float& target, float value)
  {
    if (std::isnan(value) || std::isinf(value))
      return false;

    if (value <= 0.0f)
    {
      if (target == 0.0f)
        return false;

      target = 0.0f;
      return true;
    }

    if (value >= 1.0f)
    {
      if (target == 1.0f)
        return false;

      target = 1.0f;
      return true;
    }

    if (fabsf(value - target) < SYNTH_PARAM_DEADBAND)
      return false;

    target = value;
    return true;
  }

  inline float synthMapQuadratic(float norm, float min_val, float max_val)
  {
    return min_val + (max_val - min_val) * (norm * norm);
  }

  inline float synthCalcExpDecayMult(float time_sec, float sample_rate_f)
  {
    const float samples = time_sec * sample_rate_f;
    if (samples <= 1.0f)
      return 0.0f;

    return expf(-SYNTH_LN_1000_F / samples);
  }

  inline float synthMidiToFreq(uint8_t midi_note)
  {
    return 440.0f * powf(2.0f, (static_cast<float>(midi_note) - 69.0f) / 12.0f);
  }

  inline uint8_t synthFreqToMidi(float freq_hz)
  {
    const float raw = 69.0f + 12.0f * log2f(synthClampFloat(freq_hz, SYNTH_MIN_FREQ_HZ, 12543.85f) / 440.0f);
    const int32_t rounded = static_cast<int32_t>(roundf(raw));
    if (rounded < 0)
      return 0u;
    if (rounded > 127)
      return 127u;

    return static_cast<uint8_t>(rounded);
  }

  inline uint8_t synthSnapMidiToScale(uint8_t midi_note, ScaleType scale, uint8_t root_note)
  {
    if (scale == ScaleType::CHROMATIC)
      return midi_note;

    const uint8_t idx = static_cast<uint8_t>(scale);
    const uint16_t mask = (idx < 6u) ? SYNTH_SCALE_MASKS[idx] : 0x0FFFu;
    const uint8_t root = static_cast<uint8_t>(root_note % 12u);
    const uint8_t rel = static_cast<uint8_t>((midi_note + 12u - root) % 12u);
    if ((mask & (1u << rel)) != 0u)
      return midi_note;

    for (uint8_t d{1u}; d <= 6u; ++d)
    {
      if (midi_note >= d)
      {
        const uint8_t down = static_cast<uint8_t>(midi_note - d);
        const uint8_t r_down = static_cast<uint8_t>((down + 12u - root) % 12u);
        if ((mask & (1u << r_down)) != 0u)
          return down;
      }

      if (midi_note + d <= 127u)
      {
        const uint8_t up = static_cast<uint8_t>(midi_note + d);
        const uint8_t r_up = static_cast<uint8_t>((up + 12u - root) % 12u);
        if ((mask & (1u << r_up)) != 0u)
          return up;
      }
    }

    return midi_note;
  }

  inline bool synthMatchesGrid(uint8_t step_in_bar, QuantizeGrid grid)
  {
    if (grid == QuantizeGrid::STEP_16TH)
      return true;
    else if (grid == QuantizeGrid::STEP_8TH)
      return (step_in_bar & 1u) == 0u;
    else if (grid == QuantizeGrid::BEAT)
      return (step_in_bar & 3u) == 0u;
    else if (grid == QuantizeGrid::BAR)
      return step_in_bar == 0u;
    else
      return false;
  }

  inline float synthCalcStepSamples(uint32_t sample_rate, float bpm, float swing_norm, uint8_t step_in_bar)
  {
    const float base_16th = (static_cast<float>(sample_rate) * 15.0f) / bpm;
    const float swing_amt = swing_norm * SYNTH_MAX_SWING_AMOUNT;
    return ((step_in_bar & 1u) == 0u) ? (base_16th * (1.0f + swing_amt)) : (base_16th * (1.0f - swing_amt));
  }

  inline uint8_t synthNearestRecordStep(uint8_t step, uint8_t length, float sample_pos, float step_length)
  {
    const float progress = (step_length > 0.0f) ? (sample_pos / step_length) : 0.0f;
    return (progress < 0.5f) ? static_cast<uint8_t>(step % length) : static_cast<uint8_t>((step + 1u) % length);
  }

  inline float synthSampleSineLut(const float* sine_lut, float phase)
  {
    const float pos = phase * SYNTH_SINE_LUT_SIZE_F;
    const uint32_t idx_raw = static_cast<uint32_t>(pos);
    const uint32_t idx = idx_raw & (SYNTH_SINE_LUT_SIZE - 1u);
    const float frac = pos - static_cast<float>(idx_raw);
    return sine_lut[idx] + (sine_lut[idx + 1u] - sine_lut[idx]) * frac;
  }

  inline uint32_t synthNextXorshift(uint32_t& state)
  {
    uint32_t x = state;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    state = x;
    return x;
  }

  inline void synthResetVoice(SynthVoice& voice, float freq_hz, bool idle)
  {
    voice.freq_hz = freq_hz;
    voice.phase = 0.0f;
    voice.phase2 = 0.33f;
    voice.phase3 = 0.67f;
    voice.sub_phase = 0.0f;
    voice.env = 0.0f;
    voice.svf_ic1eq = 0.0f;
    voice.svf_ic2eq = 0.0f;
    voice.last_cutoff = -1.0f;
    voice.last_res = -1.0f;
    if (idle)
    {
      voice.prev_sample = 0.0f;
      voice.steal_sample = 0.0f;
      voice.steal_fade = 0.0f;
    }
    else
    {
      voice.steal_sample = voice.prev_sample;
      voice.steal_fade = 1.0f;
    }
  }

  inline void synthReleaseVoice(SynthVoice& voice)
  {
    voice.gate = false;
    voice.auto_off_samples = 0u;
    if (voice.env <= SYNTH_ENV_SILENCE_THRESHOLD)
    {
      voice.env = 0.0f;
      voice.stage = SYNTH_ENV_IDLE;
    }
    else
    {
      voice.stage = SYNTH_ENV_RELEASE;
    }
  }

  inline void synthClearSeqStepData(SynthSeqStep& step)
  {
    memset(step.notes, SYNTH_MIDI_NOTE_NONE, sizeof(step.notes));
    step.count = 0u;
    step.accent = false;
    step.slide = false;
  }
}  // namespace pixeler
