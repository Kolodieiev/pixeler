#include "SynthInternal.h"

#include <iterator>

#include "bus/I2S_Out_Bus.h"

static constexpr uint32_t MIN_SAMPLE_RATE{8000u};
static constexpr uint32_t MAX_SAMPLE_RATE{48000u};
static constexpr uint32_t MAX_LOOP_SECONDS{120u};

static constexpr uint32_t AUDIO_TASK_STACK_BYTES{6144u};
static constexpr UBaseType_t AUDIO_TASK_PRIORITY{12u};
static constexpr BaseType_t AUDIO_TASK_CORE{0};
static constexpr uint32_t STOP_TIMEOUT_MS{2000u};
static constexpr char AUDIO_TASK_NAME[]{"synth_dsp"};

static constexpr float MAX_FREQ_RATIO{0.45f};
static constexpr float DEFAULT_BASE_FREQ_HZ{261.62558f};
static constexpr float BLOCK_SMOOTH_COEFF{0.18f};
static constexpr float ADC_EDGE_DEADZONE{0.01f};
static constexpr float METRO_DECAY_SEC{0.022f};
static constexpr float SEQ_SLIDE_GLIDE_SEC{0.065f};
static constexpr float DRUM_CLICK_DECAY_SEC{0.006f};
static constexpr float MIN_CUTOFF_HZ{30.0f};
static constexpr float CUTOFF_RATIO_MAX{533.3333f};
static constexpr float REVERB_REF_SR{44100.0f};
static constexpr float LIMITER_ATTACK_SEC{0.00015f};
static constexpr float LIMITER_RELEASE_SEC{0.065f};

static constexpr uint32_t COMB_TUNING_L[pixeler::SYNTH_REVERB_NUM_COMBS]{1116u, 1188u, 1277u, 1356u};
static constexpr uint32_t ALLPASS_TUNING_L[pixeler::SYNTH_REVERB_NUM_ALLPASS]{556u, 441u};
static constexpr uint32_t REVERB_STEREO_SPREAD{23u};
static constexpr float DRUM_DEFAULT_VOL[pixeler::SYNTH_DRUM_COUNT]{0.95f, 0.82f, 0.58f, 0.62f, 0.72f, 0.78f, 0.75f, 0.55f};
static constexpr float DRUM_DEFAULT_DECAY[pixeler::SYNTH_DRUM_COUNT]{0.45f, 0.40f, 0.32f, 0.48f, 0.42f, 0.45f, 0.40f, 0.35f};
static constexpr uint32_t NOISE_INIT_SEED{0x12345678u};

namespace pixeler
{
  SynthGenerator::~SynthGenerator()
  {
    deinit();
  }

  bool SynthGenerator::init(uint32_t sample_rate, uint32_t max_loop_sec)
  {
    portENTER_CRITICAL(&_state_mux);
    const bool already_inited = _is_inited;
    const bool has_stale_dsp = (_dsp != nullptr);
    portEXIT_CRITICAL(&_state_mux);

    if (already_inited)
      return true;

    if (has_stale_dsp)
    {
      log_e("SynthGenerator: попередня аудіо-задача ще не завершилася");
      return false;
    }

    if (sample_rate < MIN_SAMPLE_RATE || sample_rate > MAX_SAMPLE_RATE)
    {
      log_e("SynthGenerator: некоректна частота дискретизації %lu", static_cast<unsigned long>(sample_rate));
      return false;
    }

    if (max_loop_sec > MAX_LOOP_SECONDS)
    {
      log_e("SynthGenerator: завелика тривалість лупера %lu с", static_cast<unsigned long>(max_loop_sec));
      return false;
    }

    void* dsp_mem = calloc(1u, sizeof(DspState));

    if (!dsp_mem)
    {
      log_e("SynthGenerator: не вдалося виділити пам'ять для DspState");
      return false;
    }

    const float sr_f = static_cast<float>(sample_rate);
    _dsp = static_cast<DspState*>(dsp_mem);
    _dsp->inv_sample_rate = 1.0f / sr_f;
    _dsp->max_freq_hz = sr_f * MAX_FREQ_RATIO;
    _dsp->drum_click_decay = synthCalcExpDecayMult(DRUM_CLICK_DECAY_SEC, sr_f);
    _dsp->slide_glide_coeff = 1.0f - expf(-1.0f / (SEQ_SLIDE_GLIDE_SEC * sr_f));
    _dsp->noise_state = NOISE_INIT_SEED;
    _dsp->prev_lfo_amp_gain = 1.0f;
    _dsp->arp_dir = 1;
    _dsp->metro_decay_mult = expf(-1.0f / (METRO_DECAY_SEC * sr_f));
    _dsp->lim_attack_coeff = 1.0f - expf(-1.0f / (LIMITER_ATTACK_SEC * sr_f));
    _dsp->lim_release_coeff = 1.0f - expf(-1.0f / (LIMITER_RELEASE_SEC * sr_f));

    for (uint32_t i = 1u; i < std::size(SYNTH_TIMBRE_PROFILES); ++i)
    {
      _dsp->timbre_attack_inc[i] = fminf(1.0f, 1.0f / (SYNTH_TIMBRE_PROFILES[i].attack * sr_f));
      _dsp->timbre_decay_mult[i] = synthCalcExpDecayMult(SYNTH_TIMBRE_PROFILES[i].decay, sr_f);
      _dsp->timbre_release_mult[i] = synthCalcExpDecayMult(SYNTH_TIMBRE_PROFILES[i].release, sr_f);
    }

    for (uint32_t i{0u}; i < SYNTH_SINE_LUT_SIZE; ++i)
      _dsp->sine_lut[i] = sinf(SYNTH_TWO_PI_F * static_cast<float>(i) / SYNTH_SINE_LUT_SIZE_F);

    _dsp->sine_lut[SYNTH_SINE_LUT_SIZE] = 0.0f;

    for (uint32_t i{0u}; i <= SYNTH_SVF_G_LUT_SIZE; ++i)
    {
      const float norm = static_cast<float>(i) / SYNTH_SVF_G_LUT_SIZE_F;
      const float cutoff_hz = synthClampFloat(MIN_CUTOFF_HZ * powf(CUTOFF_RATIO_MAX, norm), SYNTH_MIN_FREQ_HZ, _dsp->max_freq_hz);
      _dsp->svf_g_lut[i] = tanf(SYNTH_PI_F * cutoff_hz * _dsp->inv_sample_rate);
    }

    for (uint32_t s{0u}; s < SYNTH_MAX_SEQ_STEPS; ++s)
      memset(_dsp->seq_steps[s].notes, SYNTH_MIDI_NOTE_NONE, sizeof(_dsp->seq_steps[s].notes));

    for (uint32_t v{0u}; v < SYNTH_MAX_VOICES; ++v)
    {
      _dsp->voices[v].last_cutoff = -1.0f;
      _dsp->voices[v].last_res = -1.0f;
    }

    SynthTargetParams& t = _dsp->target;
    t.base_freq_hz = DEFAULT_BASE_FREQ_HZ;
    t.bpm = SYNTH_DEFAULT_BPM;
    t.swing = 0.0f;
    t.metro_vol = 0.6f;
    t.seq_gate = 0.55f;
    t.detune = 0.5f;
    t.pulse_width = 0.5f;
    t.sub_osc_level = 0.0f;
    t.noise_level = 0.0f;
    t.stereo_spread = 0.25f;
    t.glide = 0.0f;
    t.attack = 0.02f;
    t.decay = 0.25f;
    t.sustain = 0.7f;
    t.release = 0.20f;
    t.cutoff = 0.85f;
    t.resonance = 0.0f;
    t.filter_env = 0.5f;
    t.lfo_rate = 0.35f;
    t.lfo_depth = 0.0f;
    t.drive = 0.0f;
    t.bitcrush = 0.0f;
    t.chorus_mix = 0.0f;
    t.delay_time = 0.35f;
    t.delay_feedback = 0.35f;
    t.delay_mix = 0.0f;
    t.reverb_room = 0.5f;
    t.reverb_damp = 0.4f;
    t.reverb_mix = 0.0f;
    t.master_vol = 0.8f;
    t.drum_vol = 0.85f;
    for (uint32_t d{0u}; d < SYNTH_DRUM_COUNT; ++d)
    {
      t.drum_track_vol[d] = DRUM_DEFAULT_VOL[d];
      t.drum_track_tune[d] = 0.5f;
      t.drum_track_decay[d] = DRUM_DEFAULT_DECAY[d];
    }
    t.loop_vol = 0.85f;
    t.overdub_fb = 1.0f;
    t.loop_speed = 1.0f;
    t.octave_shift = 0;
    t.seq_transpose = 0;
    t.scale_root = 0u;
    t.seq_len = 16u;
    t.drum_len = 16u;
    t.arp_octaves = 1u;
    t.drum_mute_mask = 0u;
    t.wave_type = WaveType::SAW;
    t.filter_type = FilterType::LOW_PASS;
    t.scale_type = ScaleType::CHROMATIC;
    t.lfo_target = LfoTarget::OFF;
    t.lfo_wave = LfoWave::SINE;
    t.note_quantize = QuantizeGrid::OFF;
    t.loop_quantize = QuantizeGrid::OFF;
    t.delay_sync = QuantizeGrid::OFF;
    t.arp_rate = QuantizeGrid::STEP_16TH;
    t.arp_mode = ArpMode::OFF;
    t.mono_mode = false;
    t.metro_enabled = false;
    t.seq_enabled = false;
    t.seq_record = false;
    t.arp_latch = false;
    t.drum_enabled = false;
    t.drum_record = false;
    t.drum_send_to_fx = false;
    t.delay_ping_pong = false;
    t.loop_reverse = false;
    t.loop_sync_bpm = false;

    _dsp->block_tgt = t;
    _dsp->smooth_sustain = t.sustain;
    _dsp->smooth_cutoff = t.cutoff;
    _dsp->smooth_resonance = t.resonance;
    _dsp->smooth_filter_env = t.filter_env;
    _dsp->smooth_lfo_rate = t.lfo_rate;
    _dsp->smooth_lfo_depth = t.lfo_depth;
    _dsp->smooth_drive = t.drive;
    _dsp->smooth_bitcrush = t.bitcrush;
    _dsp->smooth_chorus_mix = t.chorus_mix;
    _dsp->smooth_delay_time = t.delay_time;
    _dsp->smooth_delay_fb = t.delay_feedback;
    _dsp->smooth_delay_mix = t.delay_mix;
    _dsp->smooth_reverb_room = t.reverb_room;
    _dsp->smooth_reverb_damp = t.reverb_damp;
    _dsp->smooth_reverb_mix = t.reverb_mix;
    _dsp->smooth_master_vol = t.master_vol;
    _dsp->smooth_drum_vol = t.drum_vol;
    _dsp->smooth_loop_vol = t.loop_vol;
    _dsp->smooth_loop_speed = t.loop_speed;
    _dsp->smooth_pulse_width = t.pulse_width;
    _dsp->smooth_sub_level = t.sub_osc_level;
    _dsp->smooth_noise_level = t.noise_level;
    _dsp->smooth_stereo_spread = t.stereo_spread;
    _dsp->smooth_detune = t.detune;
    _dsp->smooth_glide = t.glide;
    _dsp->loop_base_bpm = t.bpm;
    _dsp->prev_filter_type = t.filter_type;
    _dsp->prev_arp_mode = t.arp_mode;
    _dsp->cur_step_len = synthCalcStepSamples(sample_rate, t.bpm, t.swing, 0u);
    _dsp->cur_delay_samples = (SYNTH_MIN_DELAY_SEC + (SYNTH_MAX_DELAY_SEC - SYNTH_MIN_DELAY_SEC) * t.delay_time) * sr_f;

    _dsp->chorus_buf = static_cast<float*>(malloc(SYNTH_CHORUS_BUF_LEN * sizeof(float)));
    if (!_dsp->chorus_buf)
    {
      log_e("SynthGenerator: не вдалося виділити буфер хорусу");
      __freeResources();
      return false;
    }
    memset(_dsp->chorus_buf, 0, SYNTH_CHORUS_BUF_LEN * sizeof(float));

    _dsp->delay_buf_len = sample_rate;
    _dsp->delay_buf_l = static_cast<float*>(malloc(_dsp->delay_buf_len * sizeof(float)));
    _dsp->delay_buf_r = static_cast<float*>(malloc(_dsp->delay_buf_len * sizeof(float)));
    if (!_dsp->delay_buf_l || !_dsp->delay_buf_r)
    {
      log_e("SynthGenerator: не вдалося виділити буфери ділею");
      __freeResources();
      return false;
    }
    memset(_dsp->delay_buf_l, 0, _dsp->delay_buf_len * sizeof(float));
    memset(_dsp->delay_buf_r, 0, _dsp->delay_buf_len * sizeof(float));

    const float sr_scale = sr_f / REVERB_REF_SR;
    uint32_t total_rev{0u};

    for (uint32_t i{0u}; i < SYNTH_REVERB_NUM_COMBS; ++i)
    {
      uint32_t len_l = static_cast<uint32_t>(static_cast<float>(COMB_TUNING_L[i]) * sr_scale + 0.5f);
      uint32_t len_r = static_cast<uint32_t>(static_cast<float>(COMB_TUNING_L[i] + REVERB_STEREO_SPREAD) * sr_scale + 0.5f);
      if (len_l < 16u)
        len_l = 16u;
      if (len_r < 16u)
        len_r = 16u;

      _dsp->comb_l[i].len = len_l;
      _dsp->comb_r[i].len = len_r;
      total_rev += len_l + len_r;
    }

    for (uint32_t i{0u}; i < SYNTH_REVERB_NUM_ALLPASS; ++i)
    {
      uint32_t len_l = static_cast<uint32_t>(static_cast<float>(ALLPASS_TUNING_L[i]) * sr_scale + 0.5f);
      uint32_t len_r = static_cast<uint32_t>(static_cast<float>(ALLPASS_TUNING_L[i] + REVERB_STEREO_SPREAD) * sr_scale + 0.5f);
      if (len_l < 16u)
        len_l = 16u;
      if (len_r < 16u)
        len_r = 16u;

      _dsp->ap_l[i].len = len_l;
      _dsp->ap_r[i].len = len_r;
      total_rev += len_l + len_r;
    }

    _dsp->reverb_total_samples = total_rev;
    _dsp->reverb_mem = static_cast<float*>(malloc(total_rev * sizeof(float)));
    if (!_dsp->reverb_mem)
    {
      log_e("SynthGenerator: не вдалося виділити буфер реверберації");
      __freeResources();
      return false;
    }
    memset(_dsp->reverb_mem, 0, total_rev * sizeof(float));

    float* rev_cursor = _dsp->reverb_mem;
    for (uint32_t i{0u}; i < SYNTH_REVERB_NUM_COMBS; ++i)
    {
      _dsp->comb_l[i].buf = rev_cursor;
      rev_cursor += _dsp->comb_l[i].len;
      _dsp->comb_r[i].buf = rev_cursor;
      rev_cursor += _dsp->comb_r[i].len;
    }

    for (uint32_t i{0u}; i < SYNTH_REVERB_NUM_ALLPASS; ++i)
    {
      _dsp->ap_l[i].buf = rev_cursor;
      rev_cursor += _dsp->ap_l[i].len;
      _dsp->ap_r[i].buf = rev_cursor;
      rev_cursor += _dsp->ap_r[i].len;
    }

    if (max_loop_sec > 0u)
    {
      _dsp->max_loop_frames = sample_rate * max_loop_sec;
      const uint32_t loop_bytes = _dsp->max_loop_frames * 2u * sizeof(int16_t);
      _dsp->loop_buf = static_cast<int16_t*>(malloc(loop_bytes));
      if (!_dsp->loop_buf)
      {
        log_e("SynthGenerator: не вдалося виділити буфер лупера (%lu байт)", static_cast<unsigned long>(loop_bytes));
        __freeResources();
        return false;
      }
    }

    _stop_sem = xSemaphoreCreateBinary();
    _loop_mutex = xSemaphoreCreateMutex();
    _io_mutex = xSemaphoreCreateMutex();
    if (!_stop_sem || !_loop_mutex || !_io_mutex)
    {
      log_e("SynthGenerator: не вдалося створити примітиви синхронізації FreeRTOS");
      __freeResources();
      return false;
    }

    const bool was_i2s_inited = _i2s_out.isInited();
    if (!was_i2s_inited && !_i2s_out.init(sample_rate))
    {
      log_e("SynthGenerator: не вдалося ініціалізувати I2S-вихід");
      __freeResources();
      return false;
    }

    if (was_i2s_inited)
    {
      _i2s_out.reconfigSampleRate(sample_rate);
    }
    else if (_i2s_out.enable() != ESP_OK)
    {
      log_e("SynthGenerator: не вдалося активувати I2S-вихід");
      _i2s_out.deinit();
      __freeResources();
      return false;
    }

    _sample_rate = sample_rate;
    _active_io_count = 0u;
    _last_tap_ms = 0u;
    _tap_count = 0u;
    _tap_idx = 0u;
    _stop_requested = false;

    const BaseType_t created = xTaskCreatePinnedToCore(
        __audioTask,
        AUDIO_TASK_NAME,
        AUDIO_TASK_STACK_BYTES,
        this,
        AUDIO_TASK_PRIORITY,
        &_audio_task,
        AUDIO_TASK_CORE);

    if (created != pdPASS)
    {
      log_e("SynthGenerator: не вдалося створити аудіо-задачу");
      _audio_task = nullptr;
      _sample_rate = 0u;
      _i2s_out.disable();
      if (!was_i2s_inited)
        _i2s_out.deinit();
      __freeResources();
      return false;
    }

    portENTER_CRITICAL(&_state_mux);
    _is_inited = true;
    portEXIT_CRITICAL(&_state_mux);

    log_i("SynthGenerator ініціалізовано (%lu Гц, лупер %lu с)", static_cast<unsigned long>(sample_rate), static_cast<unsigned long>(max_loop_sec));
    return true;
  }

  void SynthGenerator::deinit()
  {
    portENTER_CRITICAL(&_state_mux);
    if (!_is_inited || _stop_requested)
    {
      portEXIT_CRITICAL(&_state_mux);
      return;
    }
    _is_inited = false;
    _stop_requested = true;
    portEXIT_CRITICAL(&_state_mux);

    while (true)
    {
      portENTER_CRITICAL(&_state_mux);
      const uint32_t io_active = _active_io_count;
      portEXIT_CRITICAL(&_state_mux);

      if (io_active == 0u)
        break;

      delay(1u);
    }

    bool task_stopped{true};
    if (_stop_sem)
      task_stopped = (xSemaphoreTake(_stop_sem, pdMS_TO_TICKS(STOP_TIMEOUT_MS)) == pdTRUE);

    if (!task_stopped)
    {
      log_e("SynthGenerator: таймаут зупинки аудіо-задачі, перезапуск пристрою");
      esp_restart();
    }

    delay(2u);

    _audio_task = nullptr;
    _i2s_out.clearBuffer();
    _i2s_out.deinit();

    portENTER_CRITICAL(&_state_mux);
    DspState* old_dsp = _dsp;
    _dsp = nullptr;
    _sample_rate = 0u;
    _pcm_head = _pcm_tail = _pcm_count = 0u;
    _pcm32_head = _pcm32_tail = _pcm32_count = 0u;
    portEXIT_CRITICAL(&_state_mux);

    __freeResources(old_dsp);
  }

  bool SynthGenerator::isInited() const
  {
    portENTER_CRITICAL(&_state_mux);
    const bool inited = _is_inited;
    portEXIT_CRITICAL(&_state_mux);
    return inited;
  }

  float SynthGenerator::normalizeAdc(uint16_t raw_val, uint16_t max_val) const
  {
    if (max_val == 0u)
      return 0.0f;

    const float norm = synthClampFloat(static_cast<float>(raw_val) / static_cast<float>(max_val), 0.0f, 1.0f);
    if (norm <= ADC_EDGE_DEADZONE)
      return 0.0f;
    if (norm >= 1.0f - ADC_EDGE_DEADZONE)
      return 1.0f;

    return (norm - ADC_EDGE_DEADZONE) / (1.0f - 2.0f * ADC_EDGE_DEADZONE);
  }

  uint8_t SynthGenerator::commandSlotsFree() const
  {
    portENTER_CRITICAL(&_state_mux);
    const uint8_t free_slots = _is_inited && _dsp ? static_cast<uint8_t>((_dsp->cmd_tail - _dsp->cmd_head - 1u) & SYNTH_CMD_QUEUE_MASK) : 0u;
    portEXIT_CRITICAL(&_state_mux);
    return free_slots;
  }

  bool SynthGenerator::queuePcm8k(const int16_t* samples, uint16_t count)
  {
    if (!samples)
      return count == 0u;

    portENTER_CRITICAL(&_state_mux);
    const bool available = _is_inited && _sample_rate == 32000u && count <= 640u - _pcm_count;
    if (available && count > 0u)
    {
      const uint16_t first = (640u - _pcm_head < count) ? static_cast<uint16_t>(640u - _pcm_head) : count;
      memcpy(_pcm_8k + _pcm_head, samples, first * sizeof(int16_t));
      if (count > first)
        memcpy(_pcm_8k, samples + first, (count - first) * sizeof(int16_t));

      _pcm_head = static_cast<uint16_t>((_pcm_head + count) % 640u);
      _pcm_count = static_cast<uint16_t>(_pcm_count + count);
    }
    portEXIT_CRITICAL(&_state_mux);
    return available;
  }

  void SynthGenerator::clearPcm8k()
  {
    portENTER_CRITICAL(&_state_mux);
    _pcm_head = _pcm_tail = _pcm_count = 0u;
    portEXIT_CRITICAL(&_state_mux);
  }

  uint16_t SynthGenerator::pcm8kQueued() const
  {
    portENTER_CRITICAL(&_state_mux);
    const uint16_t count = _pcm_count;
    portEXIT_CRITICAL(&_state_mux);
    return count;
  }

  bool SynthGenerator::queuePcm32k(const int16_t* samples, uint16_t count)
  {
    if (!samples)
      return count == 0u;

    portENTER_CRITICAL(&_state_mux);
    const bool available = _is_inited && _sample_rate == 32000u && count <= 1024u - _pcm32_count;
    if (available && count > 0u)
    {
      const uint16_t first = (1024u - _pcm32_head < count) ? static_cast<uint16_t>(1024u - _pcm32_head) : count;
      memcpy(_pcm_32k + _pcm32_head * 2u, samples, first * 2u * sizeof(int16_t));
      if (count > first)
        memcpy(_pcm_32k, samples + first * 2u, (count - first) * 2u * sizeof(int16_t));

      _pcm32_head = static_cast<uint16_t>((_pcm32_head + count) & 1023u);
      _pcm32_count = static_cast<uint16_t>(_pcm32_count + count);
    }
    portEXIT_CRITICAL(&_state_mux);
    return available;
  }

  void SynthGenerator::clearPcm32k()
  {
    portENTER_CRITICAL(&_state_mux);
    _pcm32_head = _pcm32_tail = _pcm32_count = 0u;
    portEXIT_CRITICAL(&_state_mux);
  }

  uint16_t SynthGenerator::pcm32kQueued() const
  {
    portENTER_CRITICAL(&_state_mux);
    const uint16_t count = _pcm32_count;
    portEXIT_CRITICAL(&_state_mux);
    return count;
  }

  void SynthGenerator::setSynthLevel(float level)
  {
    if (!std::isfinite(level))
      return;

    portENTER_CRITICAL(&_state_mux);
    _synth_level = synthClampFloat(level, 0.0f, 1.0f);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setPcmLevel(float level, bool stereo)
  {
    if (!std::isfinite(level))
      return;

    portENTER_CRITICAL(&_state_mux);
    (stereo ? _pcm32_level : _pcm8_level) = synthClampFloat(level, 0.0f, 1.0f);
    portEXIT_CRITICAL(&_state_mux);
  }

  uint8_t SynthGenerator::getActiveVoiceCount() const
  {
    portENTER_CRITICAL(&_state_mux);
    const uint8_t count = (_is_inited && _dsp) ? _dsp->snap_active_voices : 0u;
    portEXIT_CRITICAL(&_state_mux);
    return count;
  }

  float SynthGenerator::getOutputPeakLevel() const
  {
    portENTER_CRITICAL(&_state_mux);
    const float peak = (_is_inited && _dsp) ? _dsp->snap_peak_level : 0.0f;
    portEXIT_CRITICAL(&_state_mux);
    return peak;
  }

  void SynthGenerator::__stopSound()
  {
    DspState& dsp = *_dsp;
    __clearHeldNotes();

    for (uint32_t v{0u}; v < SYNTH_MAX_VOICES; ++v)
    {
      dsp.voices[v].stage = SYNTH_ENV_IDLE;
      dsp.voices[v].env = 0.0f;
      dsp.voices[v].gate = false;
      dsp.voices[v].auto_off_samples = 0u;
      dsp.voices[v].svf_ic1eq = 0.0f;
      dsp.voices[v].svf_ic2eq = 0.0f;
      dsp.voices[v].prev_sample = 0.0f;
      dsp.voices[v].steal_fade = 0.0f;
    }

    for (uint32_t d{0u}; d < SYNTH_DRUM_COUNT; ++d)
    {
      dsp.drums[d].active = false;
      dsp.drums[d].env = 0.0f;
      dsp.drums[d].clap_bursts = 0u;
    }

    dsp.bc_phase = 0.0f;
    dsp.bc_hold_l = 0.0f;
    dsp.bc_hold_r = 0.0f;
    dsp.chorus_write_idx = 0u;
    dsp.chorus_active = false;
    memset(dsp.chorus_buf, 0, SYNTH_CHORUS_BUF_LEN * sizeof(float));

    dsp.delay_lp_l = 0.0f;
    dsp.delay_lp_r = 0.0f;
    dsp.delay_write_idx = 0u;
    dsp.delay_active = false;
    memset(dsp.delay_buf_l, 0, dsp.delay_buf_len * sizeof(float));
    memset(dsp.delay_buf_r, 0, dsp.delay_buf_len * sizeof(float));

    __clearReverb();

    dsp.dc_prev_in_l = 0.0f;
    dsp.dc_prev_out_l = 0.0f;
    dsp.dc_prev_in_r = 0.0f;
    dsp.dc_prev_out_r = 0.0f;
    dsp.lim_env = 0.0f;
  }

  void SynthGenerator::__smoothParameters()
  {
    DspState& dsp = *_dsp;
    const SynthTargetParams& tgt = dsp.block_tgt;

    dsp.smooth_sustain += (tgt.sustain - dsp.smooth_sustain) * BLOCK_SMOOTH_COEFF;
    dsp.smooth_cutoff += (tgt.cutoff - dsp.smooth_cutoff) * BLOCK_SMOOTH_COEFF;
    dsp.smooth_resonance += (tgt.resonance - dsp.smooth_resonance) * BLOCK_SMOOTH_COEFF;
    dsp.smooth_filter_env += (tgt.filter_env - dsp.smooth_filter_env) * BLOCK_SMOOTH_COEFF;
    dsp.smooth_lfo_rate += (tgt.lfo_rate - dsp.smooth_lfo_rate) * BLOCK_SMOOTH_COEFF;
    dsp.smooth_lfo_depth += (tgt.lfo_depth - dsp.smooth_lfo_depth) * BLOCK_SMOOTH_COEFF;
    dsp.smooth_drive += (tgt.drive - dsp.smooth_drive) * BLOCK_SMOOTH_COEFF;
    dsp.smooth_bitcrush += (tgt.bitcrush - dsp.smooth_bitcrush) * BLOCK_SMOOTH_COEFF;
    dsp.smooth_chorus_mix += (tgt.chorus_mix - dsp.smooth_chorus_mix) * BLOCK_SMOOTH_COEFF;
    dsp.smooth_delay_time += (tgt.delay_time - dsp.smooth_delay_time) * BLOCK_SMOOTH_COEFF;
    dsp.smooth_delay_fb += (tgt.delay_feedback - dsp.smooth_delay_fb) * BLOCK_SMOOTH_COEFF;
    dsp.smooth_delay_mix += (tgt.delay_mix - dsp.smooth_delay_mix) * BLOCK_SMOOTH_COEFF;
    dsp.smooth_reverb_room += (tgt.reverb_room - dsp.smooth_reverb_room) * BLOCK_SMOOTH_COEFF;
    dsp.smooth_reverb_damp += (tgt.reverb_damp - dsp.smooth_reverb_damp) * BLOCK_SMOOTH_COEFF;
    dsp.smooth_reverb_mix += (tgt.reverb_mix - dsp.smooth_reverb_mix) * BLOCK_SMOOTH_COEFF;
    dsp.smooth_master_vol += (tgt.master_vol - dsp.smooth_master_vol) * BLOCK_SMOOTH_COEFF;
    dsp.smooth_drum_vol += (tgt.drum_vol - dsp.smooth_drum_vol) * BLOCK_SMOOTH_COEFF;
    dsp.smooth_loop_vol += (tgt.loop_vol - dsp.smooth_loop_vol) * BLOCK_SMOOTH_COEFF;
    dsp.smooth_loop_speed += (tgt.loop_speed - dsp.smooth_loop_speed) * BLOCK_SMOOTH_COEFF;
    dsp.smooth_pulse_width += (tgt.pulse_width - dsp.smooth_pulse_width) * BLOCK_SMOOTH_COEFF;
    dsp.smooth_sub_level += (tgt.sub_osc_level - dsp.smooth_sub_level) * BLOCK_SMOOTH_COEFF;
    dsp.smooth_noise_level += (tgt.noise_level - dsp.smooth_noise_level) * BLOCK_SMOOTH_COEFF;
    dsp.smooth_stereo_spread += (tgt.stereo_spread - dsp.smooth_stereo_spread) * BLOCK_SMOOTH_COEFF;
    dsp.smooth_detune += (tgt.detune - dsp.smooth_detune) * BLOCK_SMOOTH_COEFF;
    dsp.smooth_glide += (tgt.glide - dsp.smooth_glide) * BLOCK_SMOOTH_COEFF;

    if (tgt.chorus_mix == 0.0f && dsp.smooth_chorus_mix < SYNTH_EFFECT_OFF_THRESHOLD)
      dsp.smooth_chorus_mix = 0.0f;
    if (tgt.delay_mix == 0.0f && dsp.smooth_delay_mix < SYNTH_EFFECT_OFF_THRESHOLD)
      dsp.smooth_delay_mix = 0.0f;
    if (tgt.reverb_mix == 0.0f && dsp.smooth_reverb_mix < SYNTH_EFFECT_OFF_THRESHOLD)
      dsp.smooth_reverb_mix = 0.0f;
  }

  void SynthGenerator::__audioTask(void* arg)
  {
    SynthGenerator* self = static_cast<SynthGenerator*>(arg);

    while (true)
    {
      portENTER_CRITICAL(&self->_state_mux);
      const bool should_stop = self->_stop_requested;
      portEXIT_CRITICAL(&self->_state_mux);

      if (should_stop)
        break;

      self->__renderAndWriteBlock();
    }

    SemaphoreHandle_t stop_sem = self->_stop_sem;
    if (stop_sem)
      xSemaphoreGive(stop_sem);

    vTaskDelete(nullptr);
  }

  void SynthGenerator::__renderAndWriteBlock()
  {
    DspState& dsp = *_dsp;

    portENTER_CRITICAL(&_state_mux);
    dsp.block_tgt = dsp.target;
    portEXIT_CRITICAL(&_state_mux);

    __processCommands();

    int32_t metro_trigger_offset{-1};
    bool metro_trigger_accent{false};
    int32_t loop_trigger_offset{-1};
    __advanceClock(metro_trigger_offset, metro_trigger_accent, loop_trigger_offset);

    __smoothParameters();

    const uint8_t active_voices = __renderVoices();
    __processEffects();
    __processLooper(loop_trigger_offset);
    __processMasterOut(metro_trigger_offset, metro_trigger_accent, active_voices);

    if (_i2s_out.write(dsp.i2s_buf, SYNTH_BLOCK_FRAMES * 2u, false) == 0u)
      delay(1u);
  }

  void SynthGenerator::__freeResources()
  {
    DspState* dsp = _dsp;
    _dsp = nullptr;
    __freeResources(dsp);
  }

  void SynthGenerator::__freeResources(DspState* dsp)
  {
    if (_io_mutex)
    {
      vSemaphoreDelete(_io_mutex);
      _io_mutex = nullptr;
    }

    if (_loop_mutex)
    {
      vSemaphoreDelete(_loop_mutex);
      _loop_mutex = nullptr;
    }

    if (_stop_sem)
    {
      vSemaphoreDelete(_stop_sem);
      _stop_sem = nullptr;
    }

    if (dsp)
    {
      free(dsp->loop_buf);
      free(dsp->reverb_mem);
      free(dsp->delay_buf_r);
      free(dsp->delay_buf_l);
      free(dsp->chorus_buf);
      free(dsp);
    }
  }

  bool SynthGenerator::__pushCmd(uint8_t type, uint8_t id, uint8_t param, float value)
  {
    bool pushed{false};

    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
    {
      const uint8_t next_head = static_cast<uint8_t>((_dsp->cmd_head + 1u) & SYNTH_CMD_QUEUE_MASK);
      if (next_head != _dsp->cmd_tail)
      {
        SynthAudioCmd& cmd = _dsp->cmd_queue[_dsp->cmd_head];
        cmd.value = value;
        cmd.type = type;
        cmd.id = id;
        cmd.param = param;
        _dsp->cmd_head = next_head;
        pushed = true;
      }
    }
    portEXIT_CRITICAL(&_state_mux);

    return pushed;
  }
}  // namespace pixeler
