#include "SynthInternal.h"

#include <iterator>

static constexpr uint32_t SVF_SUBBLOCK_FRAMES{16u};
static constexpr float VOICE_GAIN{0.22f};
static constexpr float SUB_OSC_GAIN{0.48f};
static constexpr float NOISE_LAYER_GAIN{0.42f};
static constexpr float SUPERSAW_NORM_GAIN{0.46f};
static constexpr float STEAL_FADE_STEP{1.0f / 64.0f};
static constexpr float SUSTAIN_SMOOTH_COEFF{0.008f};
static constexpr float STRING_DETUNE{1.003f};

static constexpr float MIN_ATTACK_SEC{0.002f};
static constexpr float MAX_ATTACK_SEC{2.0f};
static constexpr float MIN_DECAY_SEC{0.005f};
static constexpr float MAX_DECAY_SEC{3.0f};
static constexpr float MIN_RELEASE_SEC{0.003f};
static constexpr float MAX_RELEASE_SEC{4.0f};
static constexpr float MAX_GLIDE_SEC{0.35f};

static constexpr float MAX_RESONANCE_FACTOR{1.78f};
static constexpr float FILTER_ENV_SPAN{1.35f};
static constexpr float SVF_STATE_LIMIT{4.0f};

static constexpr float MIN_LFO_HZ{0.1f};
static constexpr float MAX_LFO_HZ{18.0f};
static constexpr float LFO_MAX_PITCH_SEMITONES{2.0f};
static constexpr float LFO_MAX_CUTOFF_MOD{0.45f};
static constexpr float LFO_MAX_PW_MOD{0.40f};

static constexpr float VOICE_PAN_TABLE[pixeler::SYNTH_MAX_VOICES]{-0.65f, 0.65f, -0.30f, 0.30f, -0.90f, 0.90f, -0.15f, 0.15f};

namespace
{
  enum class OscMode : uint8_t
  {
    SINE,
    TRIANGLE,
    SAW,
    SQUARE,
    PULSE,
    SUPERSAW,
    NOISE,
    STRINGS,
    PERCUSSIVE,
    SOUND_FX,
    GUNSHOT
  };

  inline float polyBlep(float t, float dt)
  {
    if (dt <= 0.0f || dt >= 0.5f)
      return 0.0f;

    if (t < dt)
    {
      const float x = t / dt;
      return x + x - x * x - 1.0f;
    }

    if (t > 1.0f - dt)
    {
      const float x = (t - 1.0f) / dt;
      return x * x + x + x + 1.0f;
    }

    return 0.0f;
  }

  inline OscMode resolveOscMode(pixeler::NoteTimbre timbre, pixeler::WaveType wave)
  {
    if (timbre == pixeler::NoteTimbre::GUNSHOT)
      return OscMode::GUNSHOT;
    if (timbre == pixeler::NoteTimbre::SOUND_EFFECTS)
      return OscMode::SOUND_FX;
    if (timbre == pixeler::NoteTimbre::PERCUSSIVE)
      return OscMode::PERCUSSIVE;
    if (timbre == pixeler::NoteTimbre::STRINGS)
      return OscMode::STRINGS;

    switch (wave)
    {
      case pixeler::WaveType::SINE:
        return OscMode::SINE;
      case pixeler::WaveType::TRIANGLE:
        return OscMode::TRIANGLE;
      case pixeler::WaveType::SAW:
        return OscMode::SAW;
      case pixeler::WaveType::SQUARE:
        return OscMode::SQUARE;
      case pixeler::WaveType::PULSE:
        return OscMode::PULSE;
      case pixeler::WaveType::SUPERSAW:
        return OscMode::SUPERSAW;
      default:
        return OscMode::NOISE;
    }
  }
}  // namespace

namespace pixeler
{
  const SynthTimbreProfile SYNTH_TIMBRE_PROFILES[static_cast<uint8_t>(NoteTimbre::COUNT)] = {
      {0.0f, 0.0f, 0.0f, 0.0f, WaveType::SINE},
      {0.12f, 0.15f, 1.00f, 0.16f, WaveType::SINE},
      {0.004f, 1.20f, 0.00f, 0.12f, WaveType::TRIANGLE},
      {0.002f, 0.65f, 0.00f, 0.10f, WaveType::SINE},
      {0.012f, 0.15f, 0.90f, 0.08f, WaveType::SQUARE},
      {0.003f, 0.85f, 0.00f, 0.10f, WaveType::TRIANGLE},
      {0.006f, 0.50f, 0.60f, 0.08f, WaveType::TRIANGLE},
      {0.003f, 0.60f, 0.00f, 0.10f, WaveType::TRIANGLE},
      {0.10f, 0.20f, 0.80f, 0.18f, WaveType::TRIANGLE},
      {0.045f, 0.20f, 0.80f, 0.09f, WaveType::SAW},
      {0.035f, 0.20f, 0.75f, 0.08f, WaveType::PULSE},
      {0.03f, 0.15f, 0.80f, 0.08f, WaveType::SINE},
      {0.008f, 0.20f, 0.80f, 0.10f, WaveType::SQUARE},
      {0.18f, 0.25f, 0.85f, 0.28f, WaveType::TRIANGLE},
      {0.10f, 0.80f, 0.55f, 0.30f, WaveType::SUPERSAW},
      {0.01f, 0.70f, 0.35f, 0.12f, WaveType::TRIANGLE},
      {0.002f, 0.45f, 0.00f, 0.08f, WaveType::SINE},
      {0.012f, 0.55f, 0.25f, 0.25f, WaveType::NOISE},
      {0.001f, 0.26f, 0.00f, 0.18f, WaveType::NOISE}};

  static_assert(std::size(SYNTH_TIMBRE_PROFILES) == static_cast<uint8_t>(NoteTimbre::COUNT), "Missing timbre profile");

  void SynthGenerator::__triggerVoice(uint8_t src, uint8_t id, float freq_hz, float vel, uint32_t auto_off_samples, bool use_base_freq, bool slide)
  {
    DspState& dsp = *_dsp;

    if (src == SYNTH_VOICE_SRC_MANUAL && dsp.block_tgt.mono_mode)
    {
      int32_t held_manual_idx{-1};
      int32_t rel_manual_idx{-1};
      int32_t idle_idx{-1};
      int32_t steal_rel_idx{-1};
      float steal_rel_env{2.0f};
      int32_t oldest_idx{0};
      uint32_t oldest_age{0xFFFFFFFFu};

      for (uint32_t v{0u}; v < SYNTH_MAX_VOICES; ++v)
      {
        const SynthVoice& voice = dsp.voices[v];
        if (voice.src == SYNTH_VOICE_SRC_MANUAL && voice.gate && voice.id == id)
          return;

        if (voice.src == SYNTH_VOICE_SRC_MANUAL && voice.stage != SYNTH_ENV_IDLE)
        {
          if (voice.gate && held_manual_idx < 0)
            held_manual_idx = static_cast<int32_t>(v);
          else if (!voice.gate && rel_manual_idx < 0)
            rel_manual_idx = static_cast<int32_t>(v);
        }

        if (voice.stage == SYNTH_ENV_IDLE && idle_idx < 0)
          idle_idx = static_cast<int32_t>(v);

        if (voice.stage == SYNTH_ENV_RELEASE && voice.env < steal_rel_env)
        {
          steal_rel_env = voice.env;
          steal_rel_idx = static_cast<int32_t>(v);
        }

        if (voice.age < oldest_age)
        {
          oldest_age = voice.age;
          oldest_idx = static_cast<int32_t>(v);
        }
      }

      const int32_t manual_idx = (held_manual_idx >= 0) ? held_manual_idx : rel_manual_idx;
      if (manual_idx >= 0)
      {
        SynthVoice& v = dsp.voices[manual_idx];
        v.timbre = NoteTimbre::GLOBAL;
        const bool legato = v.gate;
        v.id = id;
        v.target_freq_hz = freq_hz;
        v.vel = vel;
        v.auto_off_samples = auto_off_samples;
        if (!legato)
          v.stage = SYNTH_ENV_ATTACK;

        v.gate = true;
        v.use_base_freq = use_base_freq;
        v.slide = slide;
        v.age = ++dsp.voice_age_counter;
        return;
      }

      int32_t target_idx = idle_idx;
      if (target_idx < 0)
        target_idx = steal_rel_idx;
      if (target_idx < 0)
        target_idx = oldest_idx;

      SynthVoice& v = dsp.voices[target_idx];
      v.timbre = NoteTimbre::GLOBAL;
      const bool is_idle = (v.stage == SYNTH_ENV_IDLE);
      v.id = id;
      v.src = SYNTH_VOICE_SRC_MANUAL;
      v.target_freq_hz = freq_hz;
      synthResetVoice(v, freq_hz, is_idle);
      v.vel = vel;
      v.auto_off_samples = auto_off_samples;
      v.stage = SYNTH_ENV_ATTACK;
      v.gate = true;
      v.use_base_freq = use_base_freq;
      v.slide = slide;
      v.age = ++dsp.voice_age_counter;
      return;
    }

    int32_t reuse_idx{-1};
    int32_t slide_src_idx{-1};
    int32_t idle_idx{-1};
    int32_t steal_rel_idx{-1};
    float steal_rel_env{2.0f};
    int32_t oldest_idx{0};
    uint32_t oldest_age{0xFFFFFFFFu};

    for (uint32_t v{0u}; v < SYNTH_MAX_VOICES; ++v)
    {
      const SynthVoice& voice = dsp.voices[v];
      if (voice.gate && voice.src == src && voice.id == id)
        return;

      if (slide && src == SYNTH_VOICE_SRC_SEQ && voice.src == SYNTH_VOICE_SRC_SEQ && voice.stage != SYNTH_ENV_IDLE && slide_src_idx < 0)
        slide_src_idx = static_cast<int32_t>(v);

      if (voice.stage == SYNTH_ENV_IDLE && idle_idx < 0)
        idle_idx = static_cast<int32_t>(v);
      else if (voice.src == src && voice.id == id && voice.stage == SYNTH_ENV_RELEASE)
        reuse_idx = static_cast<int32_t>(v);

      if (voice.stage == SYNTH_ENV_RELEASE && voice.env < steal_rel_env)
      {
        steal_rel_env = voice.env;
        steal_rel_idx = static_cast<int32_t>(v);
      }

      if (voice.age < oldest_age)
      {
        oldest_age = voice.age;
        oldest_idx = static_cast<int32_t>(v);
      }
    }

    if (slide && slide_src_idx >= 0)
    {
      SynthVoice& v = dsp.voices[slide_src_idx];
      v.timbre = NoteTimbre::GLOBAL;
      v.id = id;
      v.target_freq_hz = freq_hz;
      v.vel = vel;
      v.auto_off_samples = auto_off_samples;
      v.gate = true;
      v.slide = true;
      v.stage = (v.stage == SYNTH_ENV_RELEASE) ? SYNTH_ENV_ATTACK : v.stage;
      v.age = ++dsp.voice_age_counter;
      return;
    }

    int32_t target_idx = reuse_idx;
    if (target_idx < 0)
      target_idx = idle_idx;
    if (target_idx < 0)
      target_idx = steal_rel_idx;
    if (target_idx < 0)
      target_idx = oldest_idx;

    SynthVoice& v = dsp.voices[target_idx];
    v.timbre = NoteTimbre::GLOBAL;
    const bool is_retrigger = (v.stage != SYNTH_ENV_IDLE);
    const bool keep_smooth_retrigger = (reuse_idx >= 0 && target_idx == reuse_idx);

    v.id = id;
    v.src = src;
    v.target_freq_hz = freq_hz;

    if (is_retrigger && keep_smooth_retrigger)
    {
      if (!use_base_freq)
        v.freq_hz = freq_hz;
    }
    else
    {
      synthResetVoice(v, freq_hz, !is_retrigger);
    }

    v.vel = vel;
    v.auto_off_samples = auto_off_samples;
    v.stage = SYNTH_ENV_ATTACK;
    v.gate = true;
    v.use_base_freq = use_base_freq;
    v.slide = slide;
    v.age = ++dsp.voice_age_counter;
  }

  void SynthGenerator::__releaseVoice(uint8_t src, int32_t id)
  {
    DspState& dsp = *_dsp;
    for (uint32_t v{0u}; v < SYNTH_MAX_VOICES; ++v)
    {
      SynthVoice& voice = dsp.voices[v];
      if (!voice.gate || voice.src != src)
        continue;

      if (id != SYNTH_VOICE_ID_ALL && voice.id != id)
        continue;

      synthReleaseVoice(voice);
    }
  }

  uint8_t SynthGenerator::__renderVoices()
  {
    DspState& dsp = *_dsp;
    const SynthTargetParams& tgt = dsp.block_tgt;
    const float sr_f = static_cast<float>(_sample_rate);
    const float inv_sr = dsp.inv_sample_rate;

    float lfo_val{0.0f};
    if (tgt.lfo_target != LfoTarget::OFF && dsp.smooth_lfo_depth > SYNTH_EFFECT_OFF_THRESHOLD)
    {
      const float lfo_hz = synthMapQuadratic(dsp.smooth_lfo_rate, MIN_LFO_HZ, MAX_LFO_HZ);
      dsp.lfo_phase += lfo_hz * static_cast<float>(SYNTH_BLOCK_FRAMES) * inv_sr;
      if (dsp.lfo_phase >= 1.0f)
      {
        dsp.lfo_phase -= floorf(dsp.lfo_phase);
        dsp.lfo_sh_val = static_cast<float>(static_cast<int32_t>(synthNextXorshift(dsp.noise_state))) * SYNTH_INV_INT32_MAX_F;
      }

      if (tgt.lfo_wave == LfoWave::SINE)
        lfo_val = synthSampleSineLut(dsp.sine_lut, dsp.lfo_phase);
      else if (tgt.lfo_wave == LfoWave::TRIANGLE)
        lfo_val = (dsp.lfo_phase < 0.5f) ? (4.0f * dsp.lfo_phase - 1.0f) : (3.0f - 4.0f * dsp.lfo_phase);
      else if (tgt.lfo_wave == LfoWave::SQUARE)
        lfo_val = (dsp.lfo_phase < 0.5f) ? 1.0f : -1.0f;
      else
        lfo_val = dsp.lfo_sh_val;

      lfo_val *= dsp.smooth_lfo_depth;
    }

    if (tgt.filter_type != dsp.prev_filter_type)
    {
      if (dsp.prev_filter_type == FilterType::BYPASS)
      {
        for (uint32_t v{0u}; v < SYNTH_MAX_VOICES; ++v)
        {
          dsp.voices[v].svf_ic1eq = 0.0f;
          dsp.voices[v].svf_ic2eq = 0.0f;
          dsp.voices[v].last_cutoff = -1.0f;
        }
      }
      dsp.prev_filter_type = tgt.filter_type;
    }

    float semitones = (dsp.smooth_detune - 0.5f) * 2.0f;
    if (tgt.lfo_target == LfoTarget::PITCH)
      semitones += lfo_val * LFO_MAX_PITCH_SEMITONES;

    const float detune_mult = (fabsf(semitones) > 1.0e-5f) ? powf(2.0f, semitones / 12.0f) : 1.0f;
    const float pitch_mult = ldexpf(1.0f, tgt.octave_shift) * detune_mult;

    float pw = 0.05f + 0.90f * dsp.smooth_pulse_width;
    if (tgt.lfo_target == LfoTarget::PULSE_WIDTH)
      pw = synthClampFloat(pw + lfo_val * LFO_MAX_PW_MOD, 0.05f, 0.95f);

    const float pw_dc_offset = 2.0f * pw - 1.0f;
    const float ss_detune = 0.004f + 0.024f * dsp.smooth_pulse_width;
    const float ss_mult_up = 1.0f + ss_detune;
    const float ss_mult_dn = 1.0f - ss_detune;
    const float sub_gain = dsp.smooth_sub_level * SUB_OSC_GAIN;
    const float noise_gain = dsp.smooth_noise_level * NOISE_LAYER_GAIN;
    const bool use_sub = (sub_gain > SYNTH_EFFECT_OFF_THRESHOLD);
    const bool use_noise = (noise_gain > SYNTH_EFFECT_OFF_THRESHOLD);

    const float glide_sec = dsp.smooth_glide * dsp.smooth_glide * MAX_GLIDE_SEC;
    const float base_glide_coeff = (glide_sec > 0.0005f) ? (1.0f - expf(-1.0f / (glide_sec * sr_f))) : 1.0f;
    const float slide_glide_coeff = dsp.slide_glide_coeff;

    const float sustain_lvl = dsp.smooth_sustain;
    const float attack_samples = synthMapQuadratic(tgt.attack, MIN_ATTACK_SEC, MAX_ATTACK_SEC) * sr_f;
    const float attack_inc = (attack_samples > 1.0f) ? (1.0f / attack_samples) : 1.0f;
    const float decay_sec = synthMapQuadratic(tgt.decay, MIN_DECAY_SEC, MAX_DECAY_SEC);
    const float decay_mult = synthCalcExpDecayMult(decay_sec, sr_f);
    const float release_sec = synthMapQuadratic(tgt.release, MIN_RELEASE_SEC, MAX_RELEASE_SEC);
    const float release_mult = synthCalcExpDecayMult(release_sec, sr_f);

    memset(dsp.synth_l, 0, sizeof(dsp.synth_l));
    memset(dsp.synth_r, 0, sizeof(dsp.synth_r));

    const bool use_filter = (tgt.filter_type != FilterType::BYPASS);
    const FilterType filter_type = tgt.filter_type;
    const float smooth_cutoff = dsp.smooth_cutoff;
    const float smooth_res = dsp.smooth_resonance;
    const float filter_env_depth = (dsp.smooth_filter_env - 0.5f) * FILTER_ENV_SPAN;
    const float lfo_cut_mod = (tgt.lfo_target == LfoTarget::CUTOFF) ? (lfo_val * LFO_MAX_CUTOFF_MOD) : 0.0f;
    const float res_comp = 1.0f / (1.0f + 1.15f * smooth_res);
    const float spread = dsp.smooth_stereo_spread;
    const float max_freq = dsp.max_freq_hz;
    const float* sine_lut = dsp.sine_lut;
    const float* svf_g_lut = dsp.svf_g_lut;
    uint32_t noise_state = dsp.noise_state;
    uint8_t active_voices{0u};

    for (uint32_t v{0u}; v < SYNTH_MAX_VOICES; ++v)
    {
      SynthVoice& voice = dsp.voices[v];
      if (voice.stage == SYNTH_ENV_IDLE)
        continue;

      ++active_voices;
      if (voice.use_base_freq)
        voice.target_freq_hz = tgt.base_freq_hz;

      const float target_freq = voice.target_freq_hz;
      const float voice_glide = voice.slide ? fminf(base_glide_coeff, slide_glide_coeff) : base_glide_coeff;
      const float base_gain = VOICE_GAIN * voice.vel;
      const float pan = VOICE_PAN_TABLE[v] * spread;
      const float gain_l = base_gain * (0.7071f - 0.2929f * pan);
      const float gain_r = base_gain * (0.7071f + 0.2929f * pan);

      float phase = voice.phase;
      float phase2 = voice.phase2;
      float phase3 = voice.phase3;
      float sub_phase = voice.sub_phase;
      float freq_hz = voice.freq_hz;
      float env = voice.env;
      float ic1eq = voice.svf_ic1eq;
      float ic2eq = voice.svf_ic2eq;
      float a1 = voice.svf_a1;
      float a2 = voice.svf_a2;
      float a3 = voice.svf_a3;
      float k = voice.svf_k;
      float last_cutoff = voice.last_cutoff;
      float last_res = voice.last_res;
      float prev_sample = voice.prev_sample;
      const float steal_sample = voice.steal_sample;
      float steal_fade = voice.steal_fade;
      uint8_t stage = voice.stage;

      const uint8_t timbre = static_cast<uint8_t>(voice.timbre);
      const WaveType wave = timbre ? SYNTH_TIMBRE_PROFILES[timbre].wave : tgt.wave_type;
      const OscMode osc_mode = resolveOscMode(voice.timbre, wave);
      const float voice_attack_inc = timbre ? dsp.timbre_attack_inc[timbre] : attack_inc;
      const float voice_decay_mult = timbre ? dsp.timbre_decay_mult[timbre] : decay_mult;
      const float voice_sustain = timbre ? SYNTH_TIMBRE_PROFILES[timbre].sustain : sustain_lvl;
      const float voice_release_mult = timbre ? dsp.timbre_release_mult[timbre] : release_mult;

      const bool has_glide = (voice_glide < 1.0f && fabsf(target_freq - freq_hz) > 0.01f);
      if (!has_glide)
        freq_hz = target_freq;

      float eff_freq = synthClampFloat(freq_hz * pitch_mult, SYNTH_MIN_FREQ_HZ, max_freq);
      float dt = eff_freq * inv_sr;
      float ss_dt2 = fminf(dt * ss_mult_up, 0.48f);
      float ss_dt3 = fminf(dt * ss_mult_dn, 0.48f);

      for (uint32_t s{0u}; s < SYNTH_BLOCK_FRAMES; ++s)
      {
        if (has_glide)
        {
          if (fabsf(target_freq - freq_hz) > 0.01f)
            freq_hz += (target_freq - freq_hz) * voice_glide;
          else
            freq_hz = target_freq;

          eff_freq = synthClampFloat(freq_hz * pitch_mult, SYNTH_MIN_FREQ_HZ, max_freq);
          dt = eff_freq * inv_sr;
          if (osc_mode == OscMode::SUPERSAW)
          {
            ss_dt2 = fminf(dt * ss_mult_up, 0.48f);
            ss_dt3 = fminf(dt * ss_mult_dn, 0.48f);
          }
        }

        float sample{0.0f};
        switch (osc_mode)
        {
          case OscMode::SINE:
            sample = synthSampleSineLut(sine_lut, phase);
            break;

          case OscMode::TRIANGLE:
            sample = (phase < 0.5f) ? (4.0f * phase - 1.0f) : (3.0f - 4.0f * phase);
            break;

          case OscMode::SAW:
            sample = (2.0f * phase - 1.0f) - polyBlep(phase, dt);
            break;

          case OscMode::SQUARE:
          {
            float phase_half = phase + 0.5f;
            if (phase_half >= 1.0f)
              phase_half -= 1.0f;

            sample = ((phase < 0.5f) ? 1.0f : -1.0f) + polyBlep(phase, dt) - polyBlep(phase_half, dt);
            break;
          }

          case OscMode::PULSE:
          {
            float phase_pw = phase - pw;
            if (phase_pw < 0.0f)
              phase_pw += 1.0f;

            sample = ((phase < pw) ? 1.0f : -1.0f) + polyBlep(phase, dt) - polyBlep(phase_pw, dt) - pw_dc_offset;
            break;
          }

          case OscMode::SUPERSAW:
          {
            const float s1 = (2.0f * phase - 1.0f) - polyBlep(phase, dt);
            const float s2 = (2.0f * phase2 - 1.0f) - polyBlep(phase2, ss_dt2);
            const float s3 = (2.0f * phase3 - 1.0f) - polyBlep(phase3, ss_dt3);
            sample = (s1 + s2 + s3) * SUPERSAW_NORM_GAIN;

            phase2 += ss_dt2;
            if (phase2 >= 1.0f)
              phase2 -= 1.0f;

            phase3 += ss_dt3;
            if (phase3 >= 1.0f)
              phase3 -= 1.0f;
            break;
          }

          case OscMode::STRINGS:
          {
            float harmonic_phase = phase * 2.0f;
            if (harmonic_phase >= 1.0f)
              harmonic_phase -= 1.0f;

            sample = 0.52f * synthSampleSineLut(sine_lut, phase) +
                0.28f * synthSampleSineLut(sine_lut, phase2) +
                0.20f * synthSampleSineLut(sine_lut, harmonic_phase);
            phase2 += dt * STRING_DETUNE;
            if (phase2 >= 1.0f)
              phase2 -= 1.0f;
            break;
          }

          case OscMode::PERCUSSIVE:
          {
            const float env2 = env * env;
            const float body = synthSampleSineLut(sine_lut, phase2);
            phase2 += fminf(dt * (0.65f + 1.15f * env2), 0.45f);
            if (phase2 >= 1.0f)
              phase2 -= 1.0f;

            float transient = 0.0f;
            if (env > 0.55f)
            {
              const float raw_noise = static_cast<float>(static_cast<int32_t>(synthNextXorshift(noise_state))) * SYNTH_INV_INT32_MAX_F;
              phase3 += (raw_noise - phase3) * 0.35f;
              transient = phase3 * (env - 0.55f) * 0.75f;
            }
            sample = body + transient;
            break;
          }

          case OscMode::SOUND_FX:
          {
            const float raw_noise = static_cast<float>(static_cast<int32_t>(synthNextXorshift(noise_state))) * SYNTH_INV_INT32_MAX_F;
            const float lp_alpha = synthClampFloat(eff_freq * 0.0015f * (0.30f + 0.70f * env), 0.04f, 0.70f);
            phase3 += (raw_noise - phase3) * lp_alpha;
            const float noise_comp = phase3 * (1.15f / sqrtf(lp_alpha));
            const float rumble = synthSampleSineLut(sine_lut, phase2);
            phase2 += fminf(dt * (0.25f + 0.35f * env), 0.25f);
            if (phase2 >= 1.0f)
              phase2 -= 1.0f;

            sample = synthFastTanh((noise_comp + rumble * 0.45f * env) * 1.55f);
            break;
          }

          case OscMode::GUNSHOT:
          {
            const float env2 = env * env;
            const float body = synthSampleSineLut(sine_lut, phase2);
            phase2 += fminf(dt * (0.35f + 2.6f * env2), 0.45f);
            if (phase2 >= 1.0f)
              phase2 -= 1.0f;

            const float raw_noise = static_cast<float>(static_cast<int32_t>(synthNextXorshift(noise_state))) * SYNTH_INV_INT32_MAX_F;
            const float freq_scale = synthClampFloat(eff_freq * 0.004f, 0.45f, 1.8f);
            const float lp_alpha = synthClampFloat(0.08f + 0.78f * env2 * freq_scale, 0.08f, 0.90f);
            phase3 += (raw_noise - phase3) * lp_alpha;
            const float noise_comp = phase3 * (1.25f / sqrtf(lp_alpha));
            const float crack = (env > 0.7f) ? raw_noise * (env - 0.7f) * 2.5f : 0.0f;
            sample = synthFastTanh((noise_comp + crack + body * (0.85f + 0.65f * env)) * 1.8f);
            break;
          }

          default:
            sample = static_cast<float>(static_cast<int32_t>(synthNextXorshift(noise_state))) * SYNTH_INV_INT32_MAX_F;
            break;
        }

        if (use_sub)
        {
          sample += synthSampleSineLut(sine_lut, sub_phase) * sub_gain;
          sub_phase += dt * 0.5f;
          if (sub_phase >= 1.0f)
            sub_phase -= 1.0f;
        }

        if (use_noise)
        {
          const float n = static_cast<float>(static_cast<int32_t>(synthNextXorshift(noise_state))) * SYNTH_INV_INT32_MAX_F;
          sample += n * noise_gain;
        }

        phase += dt;
        if (phase >= 1.0f)
          phase -= 1.0f;

        if (stage == SYNTH_ENV_ATTACK)
        {
          env += voice_attack_inc;
          if (env >= 1.0f)
          {
            env = 1.0f;
            stage = SYNTH_ENV_DECAY;
          }
        }
        else if (stage == SYNTH_ENV_DECAY)
        {
          if (env > voice_sustain)
          {
            env = voice_sustain + (env - voice_sustain) * voice_decay_mult;
            if (env - voice_sustain <= SYNTH_ENV_SILENCE_THRESHOLD)
            {
              env = voice_sustain;
              stage = SYNTH_ENV_SUSTAIN;
            }
          }
          else
          {
            env = voice_sustain;
            stage = SYNTH_ENV_SUSTAIN;
          }
        }
        else if (stage == SYNTH_ENV_SUSTAIN)
        {
          const float diff = voice_sustain - env;
          if (fabsf(diff) > 1.0e-5f)
            env += diff * SUSTAIN_SMOOTH_COEFF;
          else
            env = voice_sustain;
        }
        else
        {
          env *= voice_release_mult;
          if (env <= SYNTH_ENV_SILENCE_THRESHOLD)
          {
            env = 0.0f;
            stage = SYNTH_ENV_IDLE;
            prev_sample = 0.0f;
            steal_fade = 0.0f;
            break;
          }
        }

        if (use_filter)
        {
          if ((s & (SVF_SUBBLOCK_FRAMES - 1u)) == 0u || last_cutoff < 0.0f)
          {
            const float eff_cutoff = synthClampFloat(smooth_cutoff + filter_env_depth * env + lfo_cut_mod, 0.0f, 1.0f);
            if (fabsf(eff_cutoff - last_cutoff) > 1.0e-4f || fabsf(smooth_res - last_res) > 1.0e-4f)
            {
              const float g_pos = eff_cutoff * SYNTH_SVF_G_LUT_SIZE_F;
              uint32_t g_idx = static_cast<uint32_t>(g_pos);
              if (g_idx >= SYNTH_SVF_G_LUT_SIZE)
                g_idx = SYNTH_SVF_G_LUT_SIZE - 1u;
              const float g_frac = g_pos - static_cast<float>(g_idx);
              const float g = svf_g_lut[g_idx] + (svf_g_lut[g_idx + 1u] - svf_g_lut[g_idx]) * g_frac;

              k = 2.0f - MAX_RESONANCE_FACTOR * smooth_res;
              a1 = 1.0f / (1.0f + g * (g + k));
              a2 = g * a1;
              a3 = g * a2;
              last_cutoff = eff_cutoff;
              last_res = smooth_res;
            }
          }

          const float fin = sample * res_comp;
          const float v3 = fin - ic2eq;
          const float v1 = a1 * ic1eq + a2 * v3;
          const float v2 = ic2eq + a2 * ic1eq + a3 * v3;
          ic1eq = 2.0f * v1 - ic1eq;
          ic2eq = 2.0f * v2 - ic2eq;

          if (fabsf(ic1eq) > SVF_STATE_LIMIT)
            ic1eq = (ic1eq > 0.0f) ? SVF_STATE_LIMIT : -SVF_STATE_LIMIT;
          if (fabsf(ic2eq) > SVF_STATE_LIMIT)
            ic2eq = (ic2eq > 0.0f) ? SVF_STATE_LIMIT : -SVF_STATE_LIMIT;

          if (filter_type == FilterType::LOW_PASS)
            sample = v2;
          else if (filter_type == FilterType::BAND_PASS)
            sample = v1;
          else
            sample = fin - k * v1 - v2;
        }

        float voiced = sample * env;
        if (steal_fade > 0.0f)
        {
          voiced = voiced * (1.0f - steal_fade) + steal_sample * steal_fade;
          steal_fade -= STEAL_FADE_STEP;
          if (steal_fade < 0.0f)
            steal_fade = 0.0f;
        }
        prev_sample = voiced;

        dsp.synth_l[s] += voiced * gain_l;
        dsp.synth_r[s] += voiced * gain_r;
      }

      voice.phase = phase;
      voice.phase2 = phase2;
      voice.phase3 = phase3;
      voice.sub_phase = sub_phase;
      voice.freq_hz = freq_hz;
      voice.env = env;
      voice.svf_ic1eq = synthFlushDenormal(ic1eq);
      voice.svf_ic2eq = synthFlushDenormal(ic2eq);
      voice.svf_k = k;
      voice.svf_a1 = a1;
      voice.svf_a2 = a2;
      voice.svf_a3 = a3;
      voice.last_cutoff = last_cutoff;
      voice.last_res = last_res;
      voice.prev_sample = prev_sample;
      voice.steal_fade = steal_fade;
      voice.stage = stage;
    }

    dsp.noise_state = noise_state;

    const float target_amp_gain = (tgt.lfo_target == LfoTarget::AMP) ? synthClampFloat(1.0f - 0.5f * (dsp.smooth_lfo_depth - lfo_val), 0.1f, 1.0f) : 1.0f;
    if (fabsf(target_amp_gain - 1.0f) > 1.0e-4f || fabsf(dsp.prev_lfo_amp_gain - 1.0f) > 1.0e-4f)
    {
      const float amp_step = (target_amp_gain - dsp.prev_lfo_amp_gain) / static_cast<float>(SYNTH_BLOCK_FRAMES);
      float cur_amp = dsp.prev_lfo_amp_gain;
      for (uint32_t s{0u}; s < SYNTH_BLOCK_FRAMES; ++s)
      {
        cur_amp += amp_step;
        dsp.synth_l[s] *= cur_amp;
        dsp.synth_r[s] *= cur_amp;
      }
      dsp.prev_lfo_amp_gain = target_amp_gain;
    }

    return active_voices;
  }
}  // namespace pixeler
