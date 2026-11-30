#include "SynthGenerator.h"

#if defined(CONFIG_IDF_TARGET_ESP32S3) || defined(CONFIG_IDF_TARGET_ESP32P4)

#include <cmath>
#include <cstring>

#include "bus/I2S_Out_Bus.h"
#include "manager/FileManager.h"

static constexpr uint32_t MIN_SAMPLE_RATE{8000u};
static constexpr uint32_t MAX_SAMPLE_RATE{48000u};
static constexpr uint32_t MAX_WAV_SAMPLE_RATE{192000u};
static constexpr uint32_t MAX_LOOP_SECONDS{120u};
static constexpr uint32_t BLOCK_FRAMES{128u};
static constexpr uint32_t IO_CHUNK_FRAMES{512u};
static constexpr uint32_t SINE_LUT_SIZE{256u};
static constexpr uint32_t MAX_VOICES{6u};
static constexpr uint32_t MAX_HELD_KEYS{8u};
static constexpr uint32_t MAX_SEQ_STEPS{32u};
static constexpr uint32_t MAX_SEQ_STEP_NOTES{4u};
static constexpr uint32_t CMD_QUEUE_SIZE{32u};
static constexpr uint32_t CMD_QUEUE_MASK{CMD_QUEUE_SIZE - 1u};
static constexpr uint32_t CHORUS_BUF_LEN{2048u};
static constexpr uint32_t CHORUS_BUF_MASK{CHORUS_BUF_LEN - 1u};
static constexpr uint32_t REVERB_NUM_COMBS{4u};
static constexpr uint32_t REVERB_NUM_ALLPASS{2u};
static constexpr uint32_t MIN_LOOP_FRAMES{256u};
static constexpr uint32_t LOOP_FADE_FRAMES{64u};

static constexpr uint32_t AUDIO_TASK_STACK_BYTES{6144u};
static constexpr float SUSTAIN_SMOOTH_COEFF{0.01f};
static constexpr UBaseType_t AUDIO_TASK_PRIORITY{10u};
static constexpr BaseType_t AUDIO_TASK_CORE{0};
static constexpr uint32_t STOP_TIMEOUT_MS{2000u};
static constexpr uint32_t MAX_SEEK_POS{0x7FFFFFFFu};

static constexpr uint16_t WAV_FMT_PCM{1u};
static constexpr uint16_t WAV_FMT_IEEE_FLOAT{3u};
static constexpr uint16_t WAV_FMT_EXTENSIBLE{0xFFFEu};

static constexpr float PI_F{3.14159265f};
static constexpr float TWO_PI_F{6.28318530f};
static constexpr float SINE_LUT_SIZE_F{256.0f};
static constexpr float INV_INT32_MAX_F{4.65661287e-10f};
static constexpr float MIN_FREQ_HZ{20.0f};
static constexpr float MAX_FREQ_RATIO{0.45f};
static constexpr float DEFAULT_BASE_FREQ_HZ{261.62558f};
static constexpr float VOICE_GAIN{0.42f};
static constexpr float BLOCK_SMOOTH_COEFF{0.18f};
static constexpr float PARAM_DEADBAND{0.002f};
static constexpr float ADC_EDGE_DEADZONE{0.01f};
static constexpr float DENORMAL_THRESHOLD{1.0e-18f};
static constexpr float EFFECT_OFF_THRESHOLD{0.0005f};

static constexpr float MIN_BPM{40.0f};
static constexpr float MAX_BPM{240.0f};
static constexpr float DEFAULT_BPM{120.0f};
static constexpr float MAX_SWING_AMOUNT{0.36f};
static constexpr float QUANTIZE_GRACE_SEC{0.012f};
static constexpr float QUANTIZE_TAP_HOLD_SEC{0.055f};
static constexpr float METRO_ACCENT_HZ{1200.0f};
static constexpr float METRO_BEAT_HZ{800.0f};
static constexpr float METRO_DECAY_SEC{0.022f};
static constexpr float METRO_GAIN{0.55f};
static constexpr float SEQ_ACCENT_VEL{1.25f};

static constexpr float MIN_ATTACK_SEC{0.002f};
static constexpr float MAX_ATTACK_SEC{2.0f};
static constexpr float MIN_DECAY_SEC{0.005f};
static constexpr float MAX_DECAY_SEC{3.0f};
static constexpr float MIN_RELEASE_SEC{0.005f};
static constexpr float MAX_RELEASE_SEC{4.0f};
static constexpr float MAX_GLIDE_SEC{0.35f};

static constexpr float MIN_CUTOFF_HZ{30.0f};
static constexpr float CUTOFF_RATIO_MAX{533.3333f};
static constexpr float MAX_RESONANCE_FACTOR{1.92f};
static constexpr float FILTER_ENV_SPAN{1.4f};

static constexpr float MIN_LFO_HZ{0.1f};
static constexpr float MAX_LFO_HZ{18.0f};
static constexpr float LFO_MAX_PITCH_SEMITONES{2.0f};
static constexpr float LFO_MAX_CUTOFF_MOD{0.45f};
static constexpr float LFO_MAX_PW_MOD{0.40f};

static constexpr float CHORUS_RATE_HZ{0.65f};
static constexpr float CHORUS_BASE_SEC{0.011f};
static constexpr float CHORUS_DEPTH_SEC{0.005f};
static constexpr float MAX_CHORUS_MIX{0.75f};

static constexpr float MIN_DELAY_SEC{0.02f};
static constexpr float MAX_DELAY_SEC{0.95f};
static constexpr float MAX_DELAY_FEEDBACK{0.85f};
static constexpr float MAX_DELAY_MIX{0.85f};
static constexpr float DELAY_LP_COEFF{0.35f};

static constexpr float REVERB_REF_SR{44100.0f};
static constexpr float REVERB_INPUT_GAIN{0.18f};
static constexpr float REVERB_MIN_FEEDBACK{0.62f};
static constexpr float REVERB_FEEDBACK_SPAN{0.31f};
static constexpr float REVERB_MIN_DAMP{0.08f};
static constexpr float REVERB_DAMP_SPAN{0.65f};
static constexpr float ALLPASS_FEEDBACK{0.5f};

static constexpr float LOOP_HEADROOM_SCALE{16383.0f};
static constexpr float INV_LOOP_HEADROOM_SCALE{1.0f / 16383.0f};
static constexpr float PCM16_MAX_F{32767.0f};
static constexpr float WAV_LIMIT_KNEE{0.85f};
static constexpr float WAV_LIMIT_HEAD{0.15f};
static constexpr float INV_WAV_LIMIT_HEAD{1.0f / 0.15f};
static constexpr float MAX_WAV_LOAD_GAIN{2.0f};

static constexpr uint32_t COMB_TUNING_L[REVERB_NUM_COMBS]{1116u, 1188u, 1277u, 1356u};
static constexpr uint32_t ALLPASS_TUNING_L[REVERB_NUM_ALLPASS]{556u, 441u};
static constexpr uint32_t REVERB_STEREO_SPREAD{23u};
static constexpr uint16_t SCALE_MASKS[6]{0x0FFFu, 0x0AB5u, 0x05ADu, 0x04A9u, 0x0295u, 0x06ADu};

static constexpr uint32_t NOISE_INIT_SEED{0x12345678u};
static constexpr uint8_t MIDI_NOTE_NONE{0xFFu};

static constexpr uint8_t VOICE_SRC_MANUAL{0u};
static constexpr uint8_t VOICE_SRC_SEQ{1u};
static constexpr uint8_t VOICE_SRC_ARP{2u};

static constexpr uint8_t CMD_NOTE_ON{1u};
static constexpr uint8_t CMD_NOTE_ON_BASE{2u};
static constexpr uint8_t CMD_NOTE_OFF{3u};
static constexpr uint8_t CMD_ALL_NOTES_OFF{4u};
static constexpr uint8_t CMD_STOP_ALL_SOUND{5u};
static constexpr uint8_t CMD_LOOP_REC_START{6u};
static constexpr uint8_t CMD_LOOP_REC_STOP{7u};
static constexpr uint8_t CMD_LOOP_OVERDUB_START{8u};
static constexpr uint8_t CMD_LOOP_OVERDUB_STOP{9u};
static constexpr uint8_t CMD_LOOP_PLAY{10u};
static constexpr uint8_t CMD_LOOP_STOP{11u};
static constexpr uint8_t CMD_LOOP_CLEAR{12u};

static constexpr uint8_t ENV_IDLE{0u};
static constexpr uint8_t ENV_ATTACK{1u};
static constexpr uint8_t ENV_DECAY{2u};
static constexpr uint8_t ENV_SUSTAIN{3u};
static constexpr uint8_t ENV_RELEASE{4u};

namespace
{
#pragma pack(push, 1)
  struct WavRiffHeader
  {
    char riff_id[4];
    uint32_t riff_size;
    char wave_id[4];
  };

  struct WavChunkHeader
  {
    char id[4];
    uint32_t size;
  };

  struct WavFmtBody
  {
    uint16_t audio_format;
    uint16_t num_channels;
    uint32_t sample_rate;
    uint32_t byte_rate;
    uint16_t block_align;
    uint16_t bits_per_sample;
  };

  struct WavFileHeader
  {
    char riff_id[4];
    uint32_t riff_size;
    char wave_id[4];
    char fmt_id[4];
    uint32_t fmt_size;
    uint16_t audio_format;
    uint16_t num_channels;
    uint32_t sample_rate;
    uint32_t byte_rate;
    uint16_t block_align;
    uint16_t bits_per_sample;
    char data_id[4];
    uint32_t data_size;
  };
#pragma pack(pop)

  inline float clampFloat(float val, float min_val, float max_val)
  {
    if (val < min_val)
      return min_val;
    if (val > max_val)
      return max_val;

    return val;
  }

  inline float fastTanh(float x)
  {
    if (x < -3.0f)
      return -1.0f;
    if (x > 3.0f)
      return 1.0f;

    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
  }

  inline float softClipHeadroom(float x)
  {
    return fastTanh(x * 0.5f) * 2.0f;
  }

  inline float softLimitUnit(float x)
  {
    const float ax = fabsf(x);
    if (ax <= WAV_LIMIT_KNEE)
      return x;

    const float excess = (ax - WAV_LIMIT_KNEE) * INV_WAV_LIMIT_HEAD;
    const float limited = WAV_LIMIT_KNEE + WAV_LIMIT_HEAD * fastTanh(excess);
    return (x < 0.0f) ? -limited : limited;
  }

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

  inline float flushDenormal(float x)
  {
    return (fabsf(x) < DENORMAL_THRESHOLD) ? 0.0f : x;
  }

  inline bool updateNormParam(float& target, float value)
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

    if (fabsf(value - target) < PARAM_DEADBAND)
      return false;

    target = value;
    return true;
  }

  inline float mapQuadratic(float norm, float min_val, float max_val)
  {
    return min_val + (max_val - min_val) * (norm * norm);
  }

  inline float midiToFreq(uint8_t midi_note)
  {
    return 440.0f * powf(2.0f, (static_cast<float>(midi_note) - 69.0f) / 12.0f);
  }

  inline uint8_t freqToMidi(float freq_hz)
  {
    const float raw = 69.0f + 12.0f * log2f(clampFloat(freq_hz, MIN_FREQ_HZ, 12543.85f) / 440.0f);
    const int32_t rounded = static_cast<int32_t>(roundf(raw));
    if (rounded < 0)
      return 0u;
    if (rounded > 127)
      return 127u;

    return static_cast<uint8_t>(rounded);
  }

  inline uint8_t snapMidiToScale(uint8_t midi_note, pixeler::ScaleType scale, uint8_t root_note)
  {
    if (scale == pixeler::ScaleType::CHROMATIC)
      return midi_note;

    const uint8_t idx = static_cast<uint8_t>(scale);
    const uint16_t mask = (idx < 6u) ? SCALE_MASKS[idx] : 0x0FFFu;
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

  inline bool matchesGrid(uint8_t step_in_bar, pixeler::QuantizeGrid grid)
  {
    if (grid == pixeler::QuantizeGrid::STEP_16TH)
      return true;
    else if (grid == pixeler::QuantizeGrid::STEP_8TH)
      return (step_in_bar & 1u) == 0u;
    else if (grid == pixeler::QuantizeGrid::BEAT)
      return (step_in_bar & 3u) == 0u;
    else if (grid == pixeler::QuantizeGrid::BAR)
      return step_in_bar == 0u;
    else
      return false;
  }

  inline float calcStepSamples(uint32_t sample_rate, float bpm, float swing_norm, uint8_t step_in_bar)
  {
    const float base_16th = (static_cast<float>(sample_rate) * 15.0f) / bpm;
    const float swing_amt = swing_norm * MAX_SWING_AMOUNT;
    return ((step_in_bar & 1u) == 0u) ? (base_16th * (1.0f + swing_amt)) : (base_16th * (1.0f - swing_amt));
  }

  inline uint32_t nextXorshift(uint32_t& state)
  {
    uint32_t x = state;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    state = x;
    return x;
  }

  inline void* allocTempBuffer(size_t bytes)
  {
    void* ptr = ps_malloc(bytes);
    if (!ptr)
      ptr = malloc(bytes);

    return ptr;
  }

  inline float decodeWavSample(const uint8_t* ptr, uint16_t audio_format, uint16_t bits_per_sample)
  {
    if (audio_format == WAV_FMT_IEEE_FLOAT)
    {
      float val{0.0f};
      memcpy(&val, ptr, sizeof(float));
      if (std::isnan(val) || std::isinf(val))
        return 0.0f;

      return clampFloat(val, -1.0f, 1.0f);
    }

    if (bits_per_sample == 16u)
    {
      int16_t s{0};
      memcpy(&s, ptr, sizeof(int16_t));
      return static_cast<float>(s) * (1.0f / 32768.0f);
    }
    else if (bits_per_sample == 8u)
    {
      return (static_cast<float>(ptr[0]) - 128.0f) * (1.0f / 128.0f);
    }
    else if (bits_per_sample == 24u)
    {
      const uint32_t u = static_cast<uint32_t>(ptr[0]) |
          (static_cast<uint32_t>(ptr[1]) << 8u) |
          (static_cast<uint32_t>(ptr[2]) << 16u);
      const int32_t s = (u & 0x800000u) ? (static_cast<int32_t>(u) - 0x1000000) : static_cast<int32_t>(u);
      return static_cast<float>(s) * (1.0f / 8388608.0f);
    }
    else
    {
      int32_t s{0};
      memcpy(&s, ptr, sizeof(int32_t));
      return static_cast<float>(s) * (1.0f / 2147483648.0f);
    }
  }

  inline void decodeWavFrame(const uint8_t* ptr, const WavFmtBody& fmt, float& out_l, float& out_r)
  {
    out_l = decodeWavSample(ptr, fmt.audio_format, fmt.bits_per_sample);
    if (fmt.num_channels == 1u)
      out_r = out_l;
    else
      out_r = decodeWavSample(ptr + (fmt.bits_per_sample / 8u), fmt.audio_format, fmt.bits_per_sample);
  }
}  // namespace

namespace pixeler
{
  struct Voice
  {
    float phase;
    float freq_hz;
    float target_freq_hz;
    float env;
    float vel;
    float release_rate;
    uint32_t age;
    uint32_t auto_off_samples;
    uint8_t id;
    uint8_t src;
    uint8_t stage;
    bool gate;
    bool use_base_freq;
  };

  struct PendingNote
  {
    float freq_hz;
    uint8_t id;
    bool active;
    bool released_early;
    bool use_base_freq;
  };

  struct HeldKey
  {
    float freq_hz;
    uint8_t id;
  };

  struct SeqStep
  {
    uint8_t notes[MAX_SEQ_STEP_NOTES];
    uint8_t count;
    bool accent;
  };

  struct CombFilter
  {
    float* buf;
    float filter_store;
    uint32_t len;
    uint32_t idx;
  };

  struct AllpassFilter
  {
    float* buf;
    uint32_t len;
    uint32_t idx;
  };

  struct AudioCmd
  {
    float freq_hz;
    uint8_t type;
    uint8_t id;
    uint8_t midi_note;
  };

  struct TargetParams
  {
    float base_freq_hz;
    float bpm;
    float swing;
    float metro_vol;
    float seq_gate;
    float detune;
    float pulse_width;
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
    float loop_vol;
    float overdub_fb;
    int8_t octave_shift;
    uint8_t scale_root;
    uint8_t seq_len;
    uint8_t arp_octaves;
    WaveType wave_type;
    FilterType filter_type;
    ScaleType scale_type;
    LfoTarget lfo_target;
    LfoWave lfo_wave;
    QuantizeGrid note_quantize;
    QuantizeGrid loop_quantize;
    QuantizeGrid arp_rate;
    ArpMode arp_mode;
    bool mono_mode;
    bool metro_enabled;
    bool seq_enabled;
    bool seq_record;
  };

  struct SynthGenerator::DspState
  {
    float sine_lut[SINE_LUT_SIZE + 1u];
    float dry_mono[BLOCK_FRAMES];
    float live_l[BLOCK_FRAMES];
    float live_r[BLOCK_FRAMES];
    float rev_l[BLOCK_FRAMES];
    float rev_r[BLOCK_FRAMES];
    int16_t i2s_buf[BLOCK_FRAMES * 2u];

    Voice voices[MAX_VOICES];
    PendingNote pending_notes[MAX_VOICES];
    HeldKey held_keys[MAX_HELD_KEYS];
    SeqStep seq_steps[MAX_SEQ_STEPS];
    AudioCmd cmd_queue[CMD_QUEUE_SIZE];
    AudioCmd local_cmds[CMD_QUEUE_SIZE];
    CombFilter comb_l[REVERB_NUM_COMBS];
    CombFilter comb_r[REVERB_NUM_COMBS];
    AllpassFilter ap_l[REVERB_NUM_ALLPASS];
    AllpassFilter ap_r[REVERB_NUM_ALLPASS];
    TargetParams target;
    TargetParams block_tgt;

    float* chorus_buf;
    float* delay_buf;
    float* reverb_mem;
    int16_t* loop_buf;

    float inv_sample_rate;
    float max_freq_hz;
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
    float smooth_loop_vol;
    float smooth_pulse_width;
    float smooth_detune;
    float smooth_glide;
    float smooth_sustain;

    float svf_a1;
    float svf_a2;
    float svf_a3;
    float svf_k;
    float svf_ic1eq;
    float svf_ic2eq;
    float last_eff_cutoff;
    float last_svf_res;
    float last_max_env;

    float lfo_phase;
    float lfo_sh_val;
    float prev_lfo_amp_gain;

    float bc_phase;
    float bc_hold;
    float chorus_lfo_phase;
    float delay_lp_state;

    float step_sample_pos;
    float cur_step_len;
    float metro_phase;
    float metro_freq;
    float metro_env;
    float metro_decay_mult;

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
    uint8_t clock_step_16th;
    uint8_t seq_step;
    uint8_t pending_loop_cmd;
    uint8_t cmd_head;
    uint8_t cmd_tail;
    uint8_t snap_active_voices;
    uint8_t snap_beat;
    uint8_t snap_seq_step;

    LooperState looper_state;
    LooperState snap_looper_state;
    FilterType prev_filter_type;
    ArpMode prev_arp_mode;
    bool prev_seq_enabled;
    bool chorus_active;
    bool delay_active;
    bool reverb_active;
    bool loop_write_locked;
    bool loop_read_locked;
    bool snap_loop_io_busy;
    bool snap_loop_pending;
  };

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

    if (!psramInit())
    {
      log_e("SynthGenerator: PSRAM недоступна або не ініціалізована");
      return false;
    }

    _dsp = new DspState{};
    _dsp->inv_sample_rate = 1.0f / static_cast<float>(sample_rate);
    _dsp->max_freq_hz = static_cast<float>(sample_rate) * MAX_FREQ_RATIO;
    _dsp->noise_state = NOISE_INIT_SEED;
    _dsp->prev_lfo_amp_gain = 1.0f;
    _dsp->arp_dir = 1;
    _dsp->metro_decay_mult = expf(-1.0f / (METRO_DECAY_SEC * static_cast<float>(sample_rate)));

    for (uint32_t i{0u}; i < SINE_LUT_SIZE; ++i)
      _dsp->sine_lut[i] = sinf(TWO_PI_F * static_cast<float>(i) / SINE_LUT_SIZE_F);

    _dsp->sine_lut[SINE_LUT_SIZE] = 0.0f;

    for (uint32_t s{0u}; s < MAX_SEQ_STEPS; ++s)
      memset(_dsp->seq_steps[s].notes, MIDI_NOTE_NONE, sizeof(_dsp->seq_steps[s].notes));

    TargetParams& t = _dsp->target;
    t.base_freq_hz = DEFAULT_BASE_FREQ_HZ;
    t.bpm = DEFAULT_BPM;
    t.swing = 0.0f;
    t.metro_vol = 0.6f;
    t.seq_gate = 0.55f;
    t.detune = 0.5f;
    t.pulse_width = 0.5f;
    t.glide = 0.0f;
    t.attack = 0.05f;
    t.decay = 0.25f;
    t.sustain = 0.7f;
    t.release = 0.2f;
    t.cutoff = 0.75f;
    t.resonance = 0.15f;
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
    t.loop_vol = 0.85f;
    t.overdub_fb = 1.0f;
    t.octave_shift = 0;
    t.scale_root = 0u;
    t.seq_len = 16u;
    t.arp_octaves = 1u;
    t.wave_type = WaveType::SAW;
    t.filter_type = FilterType::LOW_PASS;
    t.scale_type = ScaleType::CHROMATIC;
    t.lfo_target = LfoTarget::OFF;
    t.lfo_wave = LfoWave::SINE;
    t.note_quantize = QuantizeGrid::OFF;
    t.loop_quantize = QuantizeGrid::OFF;
    t.arp_rate = QuantizeGrid::STEP_16TH;
    t.arp_mode = ArpMode::OFF;
    t.mono_mode = false;
    t.metro_enabled = false;
    t.seq_enabled = false;
    t.seq_record = false;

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
    _dsp->smooth_loop_vol = t.loop_vol;
    _dsp->smooth_pulse_width = t.pulse_width;
    _dsp->smooth_detune = t.detune;
    _dsp->smooth_glide = t.glide;
    _dsp->prev_filter_type = t.filter_type;
    _dsp->prev_arp_mode = t.arp_mode;
    _dsp->cur_step_len = calcStepSamples(sample_rate, t.bpm, t.swing, 0u);

    _dsp->chorus_buf = static_cast<float*>(ps_malloc(CHORUS_BUF_LEN * sizeof(float)));
    if (!_dsp->chorus_buf)
    {
      log_e("SynthGenerator: не вдалося виділити буфер хорусу у PSRAM");
      __freeResources();
      return false;
    }
    memset(_dsp->chorus_buf, 0, CHORUS_BUF_LEN * sizeof(float));

    _dsp->delay_buf_len = sample_rate;
    _dsp->delay_buf = static_cast<float*>(ps_malloc(_dsp->delay_buf_len * sizeof(float)));
    if (!_dsp->delay_buf)
    {
      log_e("SynthGenerator: не вдалося виділити буфер ділею у PSRAM");
      __freeResources();
      return false;
    }
    memset(_dsp->delay_buf, 0, _dsp->delay_buf_len * sizeof(float));

    const float sr_scale = static_cast<float>(sample_rate) / REVERB_REF_SR;
    uint32_t total_rev{0u};

    for (uint32_t i{0u}; i < REVERB_NUM_COMBS; ++i)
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

    for (uint32_t i{0u}; i < REVERB_NUM_ALLPASS; ++i)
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
    _dsp->reverb_mem = static_cast<float*>(ps_malloc(total_rev * sizeof(float)));
    if (!_dsp->reverb_mem)
    {
      log_e("SynthGenerator: не вдалося виділити буфер реверберації у PSRAM");
      __freeResources();
      return false;
    }
    memset(_dsp->reverb_mem, 0, total_rev * sizeof(float));

    float* rev_cursor = _dsp->reverb_mem;
    for (uint32_t i{0u}; i < REVERB_NUM_COMBS; ++i)
    {
      _dsp->comb_l[i].buf = rev_cursor;
      rev_cursor += _dsp->comb_l[i].len;
      _dsp->comb_r[i].buf = rev_cursor;
      rev_cursor += _dsp->comb_r[i].len;
    }

    for (uint32_t i{0u}; i < REVERB_NUM_ALLPASS; ++i)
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
      _dsp->loop_buf = static_cast<int16_t*>(ps_malloc(loop_bytes));
      if (!_dsp->loop_buf)
      {
        log_e("SynthGenerator: не вдалося виділити буфер лупера (%lu байт) у PSRAM", static_cast<unsigned long>(loop_bytes));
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
      __freeResources();
      return false;
    }

    _sample_rate = sample_rate;
    _active_io_count = 0u;
    _stop_requested = false;
    __updateFilterCoeffs(_dsp->smooth_cutoff);

    const BaseType_t created = xTaskCreatePinnedToCore(
        __audioTask,
        "synth_dsp",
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
      log_e("SynthGenerator: таймаут зупинки аудіо-задачі, звільнення ресурсів скасовано");
      return;
    }

    // Даємо задачі на іншому ядрі завершити вихід із xSemaphoreGive() та vTaskDelete()
    delay(2u);

    _audio_task = nullptr;
    _i2s_out.clearBuffer();
    _i2s_out.disable();

    portENTER_CRITICAL(&_state_mux);
    DspState* old_dsp = _dsp;
    _dsp = nullptr;
    _sample_rate = 0u;
    portEXIT_CRITICAL(&_state_mux);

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

    if (old_dsp)
    {
      free(old_dsp->loop_buf);
      free(old_dsp->reverb_mem);
      free(old_dsp->delay_buf);
      free(old_dsp->chorus_buf);
      delete old_dsp;
    }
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

    const float norm = clampFloat(static_cast<float>(raw_val) / static_cast<float>(max_val), 0.0f, 1.0f);
    if (norm <= ADC_EDGE_DEADZONE)
      return 0.0f;
    if (norm >= 1.0f - ADC_EDGE_DEADZONE)
      return 1.0f;

    return (norm - ADC_EDGE_DEADZONE) / (1.0f - 2.0f * ADC_EDGE_DEADZONE);
  }

  void SynthGenerator::noteOn()
  {
    __pushCmd(CMD_NOTE_ON_BASE, 0u, MIDI_NOTE_NONE, 0.0f);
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

    const float clamped = clampFloat(freq_hz, MIN_FREQ_HZ, max_freq);
    __pushCmd(CMD_NOTE_ON, note_id, freqToMidi(clamped), clamped);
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

    const uint8_t snapped = snapMidiToScale(clamped, scale, root);
    const float freq_hz = clampFloat(midiToFreq(snapped), MIN_FREQ_HZ, max_freq);
    __pushCmd(CMD_NOTE_ON, clamped, snapped, freq_hz);
  }

  void SynthGenerator::noteOff()
  {
    __pushCmd(CMD_NOTE_OFF, 0u, MIDI_NOTE_NONE, 0.0f);
  }

  void SynthGenerator::noteOff(uint8_t note_id)
  {
    __pushCmd(CMD_NOTE_OFF, note_id, MIDI_NOTE_NONE, 0.0f);
  }

  void SynthGenerator::noteOffMidi(uint8_t midi_note)
  {
    const uint8_t clamped = (midi_note > 127u) ? 127u : midi_note;
    __pushCmd(CMD_NOTE_OFF, clamped, MIDI_NOTE_NONE, 0.0f);
  }

  void SynthGenerator::allNotesOff()
  {
    __pushCmd(CMD_ALL_NOTES_OFF, 0u, MIDI_NOTE_NONE, 0.0f);
  }

  void SynthGenerator::stopAllSound()
  {
    __pushCmd(CMD_STOP_ALL_SOUND, 0u, MIDI_NOTE_NONE, 0.0f);
  }

  void SynthGenerator::setFrequency(float freq_hz)
  {
    if (std::isnan(freq_hz) || std::isinf(freq_hz))
      return;

    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
    {
      const float clamped = clampFloat(freq_hz, MIN_FREQ_HZ, _dsp->max_freq_hz);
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
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.detune, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setPulseWidth(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.pulse_width, norm);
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
      updateNormParam(_dsp->target.glide, norm);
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

  void SynthGenerator::setAttack(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.attack, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setDecay(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.decay, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setSustain(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.sustain, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setRelease(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.release, norm);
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
      updateNormParam(_dsp->target.cutoff, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setFilterResonance(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.resonance, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setFilterEnvAmount(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.filter_env, norm);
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
      updateNormParam(_dsp->target.lfo_rate, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setLfoDepth(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.lfo_depth, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setDrive(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.drive, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setBitcrush(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.bitcrush, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setChorusMix(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.chorus_mix, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setDelayTime(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.delay_time, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setDelayFeedback(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.delay_feedback, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setDelayMix(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.delay_mix, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setReverbRoomSize(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.reverb_room, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setReverbDamping(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.reverb_damp, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setReverbMix(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.reverb_mix, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setMasterVolume(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.master_vol, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setBpm(float bpm)
  {
    if (std::isnan(bpm) || std::isinf(bpm))
      return;

    const float clamped = clampFloat(bpm, MIN_BPM, MAX_BPM);
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp && fabsf(clamped - _dsp->target.bpm) >= 0.05f)
      _dsp->target.bpm = clamped;
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setSwing(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.swing, norm);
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
      updateNormParam(_dsp->target.metro_vol, norm);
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
    else if (clamped > MAX_SEQ_STEPS)
      clamped = MAX_SEQ_STEPS;

    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.seq_len = clamped;
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setSeqGate(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.seq_gate, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  bool SynthGenerator::setSeqStep(uint8_t step, uint8_t midi_note, bool accent)
  {
    if (step >= MAX_SEQ_STEPS)
      return false;

    const uint8_t clamped = (midi_note > 127u) ? 127u : midi_note;
    bool ok{false};

    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
    {
      SeqStep& st = _dsp->seq_steps[step];
      memset(st.notes, MIDI_NOTE_NONE, sizeof(st.notes));
      st.notes[0] = clamped;
      st.count = 1u;
      st.accent = accent;
      ok = true;
    }
    portEXIT_CRITICAL(&_state_mux);

    return ok;
  }

  bool SynthGenerator::toggleSeqStepNote(uint8_t step, uint8_t midi_note)
  {
    if (step >= MAX_SEQ_STEPS)
      return false;

    const uint8_t clamped = (midi_note > 127u) ? 127u : midi_note;
    bool ok{false};

    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
    {
      SeqStep& st = _dsp->seq_steps[step];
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
        st.notes[st.count] = MIDI_NOTE_NONE;
        ok = true;
      }
      else if (st.count < MAX_SEQ_STEP_NOTES)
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
    if (step >= MAX_SEQ_STEPS)
      return;

    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
    {
      SeqStep& st = _dsp->seq_steps[step];
      memset(st.notes, MIDI_NOTE_NONE, sizeof(st.notes));
      st.count = 0u;
      st.accent = false;
    }
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::clearSeq()
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
    {
      for (uint32_t s{0u}; s < MAX_SEQ_STEPS; ++s)
      {
        memset(_dsp->seq_steps[s].notes, MIDI_NOTE_NONE, sizeof(_dsp->seq_steps[s].notes));
        _dsp->seq_steps[s].count = 0u;
        _dsp->seq_steps[s].accent = false;
      }
    }
    portEXIT_CRITICAL(&_state_mux);
  }

  uint8_t SynthGenerator::getSeqStepNoteCount(uint8_t step) const
  {
    if (step >= MAX_SEQ_STEPS)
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

  bool SynthGenerator::startLoopRecord()
  {
    portENTER_CRITICAL(&_state_mux);
    const bool has_loop = _is_inited && _dsp && (_dsp->loop_buf != nullptr);
    portEXIT_CRITICAL(&_state_mux);
    if (!has_loop)
      return false;

    return __pushCmd(CMD_LOOP_REC_START, 0u, MIDI_NOTE_NONE, 0.0f);
  }

  void SynthGenerator::stopLoopRecord()
  {
    __pushCmd(CMD_LOOP_REC_STOP, 0u, MIDI_NOTE_NONE, 0.0f);
  }

  bool SynthGenerator::startOverdub()
  {
    portENTER_CRITICAL(&_state_mux);
    const bool can_overdub = _is_inited && _dsp && (_dsp->loop_buf != nullptr) &&
        (_dsp->snap_looper_state != LooperState::EMPTY);
    portEXIT_CRITICAL(&_state_mux);
    if (!can_overdub)
      return false;

    return __pushCmd(CMD_LOOP_OVERDUB_START, 0u, MIDI_NOTE_NONE, 0.0f);
  }

  void SynthGenerator::stopOverdub()
  {
    __pushCmd(CMD_LOOP_OVERDUB_STOP, 0u, MIDI_NOTE_NONE, 0.0f);
  }

  void SynthGenerator::playLoop()
  {
    __pushCmd(CMD_LOOP_PLAY, 0u, MIDI_NOTE_NONE, 0.0f);
  }

  void SynthGenerator::stopLoop()
  {
    __pushCmd(CMD_LOOP_STOP, 0u, MIDI_NOTE_NONE, 0.0f);
  }

  void SynthGenerator::clearLoop()
  {
    __pushCmd(CMD_LOOP_CLEAR, 0u, MIDI_NOTE_NONE, 0.0f);
  }

  void SynthGenerator::setLoopVolume(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.loop_vol, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setOverdubFeedback(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.overdub_fb, norm);
    portEXIT_CRITICAL(&_state_mux);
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
      return clampFloat(static_cast<float>(len_frames) / static_cast<float>(max_frames), 0.0f, 1.0f);

    if (len_frames == 0u)
      return 0.0f;

    return clampFloat(static_cast<float>(pos_frame) / static_cast<float>(len_frames), 0.0f, 1.0f);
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

  uint8_t SynthGenerator::getActiveVoiceCount() const
  {
    portENTER_CRITICAL(&_state_mux);
    const uint8_t count = (_is_inited && _dsp) ? _dsp->snap_active_voices : 0u;
    portEXIT_CRITICAL(&_state_mux);
    return count;
  }

  bool SynthGenerator::loadLoopFromWav(const char* path, bool overlay, float gain, bool auto_play)
  {
    if (!path || path[0] == '\0' || std::isnan(gain) || std::isinf(gain))
      return false;

    if (!_fs.isMounted())
    {
      log_e("SynthGenerator: карта пам'яті не примонтована");
      return false;
    }

    portENTER_CRITICAL(&_state_mux);
    if (!_is_inited || _stop_requested || !_dsp || !_dsp->loop_buf)
    {
      portEXIT_CRITICAL(&_state_mux);
      return false;
    }
    ++_active_io_count;
    SemaphoreHandle_t io_mux = _io_mutex;
    portEXIT_CRITICAL(&_state_mux);

    const float clamped_gain = clampFloat(gain, 0.0f, MAX_WAV_LOAD_GAIN);
    xSemaphoreTake(io_mux, portMAX_DELAY);

    portENTER_CRITICAL(&_state_mux);
    const bool aborted_early = _stop_requested || !_dsp || !_dsp->loop_buf;
    portEXIT_CRITICAL(&_state_mux);

    if (aborted_early)
    {
      xSemaphoreGive(io_mux);
      portENTER_CRITICAL(&_state_mux);
      --_active_io_count;
      portEXIT_CRITICAL(&_state_mux);
      return false;
    }

    DspState& dsp = *_dsp;
    const size_t file_size = _fs.getFileSize(path);
    FILE* file = (file_size >= sizeof(WavFileHeader)) ? _fs.openFile(path, "rb") : nullptr;
    if (!file)
    {
      log_e("SynthGenerator: WAV-файл відсутній або не відкривається (%s)", path);
      xSemaphoreGive(io_mux);
      portENTER_CRITICAL(&_state_mux);
      --_active_io_count;
      portEXIT_CRITICAL(&_state_mux);
      return false;
    }

    WavRiffHeader riff{};
    bool header_ok = _fs.readFromFileExact(file, &riff, sizeof(riff), 0u) &&
        (memcmp(riff.riff_id, "RIFF", 4u) == 0) &&
        (memcmp(riff.wave_id, "WAVE", 4u) == 0);

    WavFmtBody fmt{};
    bool has_fmt{false};
    bool has_data{false};
    size_t data_offset{0u};
    size_t data_size{0u};
    size_t pos{sizeof(WavRiffHeader)};

    while (header_ok && pos + sizeof(WavChunkHeader) <= file_size)
    {
      WavChunkHeader chunk{};
      if (!_fs.readFromFileExact(file, &chunk, sizeof(chunk), 0u))
        break;

      pos += sizeof(WavChunkHeader);

      if (memcmp(chunk.id, "fmt ", 4u) == 0)
      {
        if (chunk.size < sizeof(WavFmtBody) || chunk.size > file_size - pos)
          break;

        if (!_fs.readFromFileExact(file, &fmt, sizeof(fmt), 0u))
          break;

        uint32_t fmt_read = static_cast<uint32_t>(sizeof(fmt));
        if (fmt.audio_format == WAV_FMT_EXTENSIBLE)
        {
          if (chunk.size < 40u)
            break;

          uint8_t ext_buf[24];
          if (!_fs.readFromFileExact(file, ext_buf, sizeof(ext_buf), 0u))
            break;

          fmt_read = 40u;
          uint16_t sub_fmt{0u};
          memcpy(&sub_fmt, ext_buf + 8u, sizeof(uint16_t));
          fmt.audio_format = sub_fmt;
        }

        uint32_t skip = chunk.size - fmt_read;
        if ((chunk.size & 1u) != 0u && pos + chunk.size < file_size)
          ++skip;

        if (skip > MAX_SEEK_POS)
          break;

        if (skip > 0u && !_fs.seekPos(file, static_cast<int32_t>(skip), SEEK_CUR))
          break;

        pos += fmt_read + skip;
        has_fmt = true;
        if (has_data)
          break;
      }
      else if (memcmp(chunk.id, "data", 4u) == 0)
      {
        data_offset = pos;
        const size_t avail = file_size - pos;
        data_size = (chunk.size > avail) ? avail : chunk.size;
        has_data = true;
        if (has_fmt)
          break;

        uint32_t skip = static_cast<uint32_t>(data_size);
        if ((chunk.size & 1u) != 0u && pos + data_size < file_size)
          ++skip;

        if (skip > MAX_SEEK_POS)
          break;

        if (skip > 0u && !_fs.seekPos(file, static_cast<int32_t>(skip), SEEK_CUR))
          break;

        pos += skip;
      }
      else
      {
        if (chunk.size > file_size - pos)
          break;

        uint32_t skip = chunk.size;
        if ((chunk.size & 1u) != 0u && pos + chunk.size < file_size)
          ++skip;

        if (skip > MAX_SEEK_POS)
          break;

        if (skip > 0u && !_fs.seekPos(file, static_cast<int32_t>(skip), SEEK_CUR))
          break;

        pos += skip;
      }
    }

    const bool fmt_supported = header_ok && has_fmt && has_data &&
        (fmt.num_channels == 1u || fmt.num_channels == 2u) &&
        (fmt.sample_rate >= MIN_SAMPLE_RATE && fmt.sample_rate <= MAX_WAV_SAMPLE_RATE) &&
        ((fmt.audio_format == WAV_FMT_PCM &&
          (fmt.bits_per_sample == 8u || fmt.bits_per_sample == 16u || fmt.bits_per_sample == 24u || fmt.bits_per_sample == 32u)) ||
         (fmt.audio_format == WAV_FMT_IEEE_FLOAT && fmt.bits_per_sample == 32u));

    const uint16_t expected_align = static_cast<uint16_t>(fmt.num_channels * (fmt.bits_per_sample / 8u));
    const uint32_t total_src_frames = (fmt_supported && expected_align > 0u && fmt.block_align == expected_align) ? static_cast<uint32_t>(data_size / fmt.block_align) : 0u;

    if (!fmt_supported || total_src_frames == 0u || data_offset > MAX_SEEK_POS ||
        (_fs.getPos(file) != data_offset && !_fs.seekPos(file, static_cast<int32_t>(data_offset), SEEK_SET)))
    {
      log_e("SynthGenerator: непідтримуваний або порожній WAV (%s)", path);
      _fs.closeFile(file);
      xSemaphoreGive(io_mux);
      portENTER_CRITICAL(&_state_mux);
      --_active_io_count;
      portEXIT_CRITICAL(&_state_mux);
      return false;
    }

    uint8_t* raw_buf = static_cast<uint8_t*>(allocTempBuffer(IO_CHUNK_FRAMES * fmt.block_align));
    float* mix_buf = static_cast<float*>(allocTempBuffer(IO_CHUNK_FRAMES * 2u * sizeof(float)));
    if (!raw_buf || !mix_buf)
    {
      log_e("SynthGenerator: не вдалося виділити тимчасові буфери читання WAV");
      free(raw_buf);
      free(mix_buf);
      _fs.closeFile(file);
      xSemaphoreGive(io_mux);
      portENTER_CRITICAL(&_state_mux);
      --_active_io_count;
      portEXIT_CRITICAL(&_state_mux);
      return false;
    }

    xSemaphoreTake(_loop_mutex, portMAX_DELAY);
    dsp.pending_loop_cmd = 0u;
    if (dsp.looper_state == LooperState::RECORDING)
    {
      if (dsp.loop_len_frames >= MIN_LOOP_FRAMES)
      {
        __applyLoopSeamFade();
        dsp.loop_pos_frame = 0u;
        dsp.looper_state = LooperState::PLAYING;
      }
      else
      {
        dsp.loop_len_frames = 0u;
        dsp.loop_pos_frame = 0u;
        dsp.looper_state = LooperState::EMPTY;
      }
    }

    const bool do_overlay = overlay && (dsp.loop_len_frames >= MIN_LOOP_FRAMES);
    const uint32_t existing_len = do_overlay ? dsp.loop_len_frames : 0u;
    if (!do_overlay)
    {
      dsp.looper_state = LooperState::STOPPED;
      dsp.loop_len_frames = 0u;
      dsp.loop_pos_frame = 0u;
    }

    dsp.loop_write_locked = true;
    portENTER_CRITICAL(&_state_mux);
    dsp.snap_loop_io_busy = true;
    dsp.snap_loop_pending = false;
    portEXIT_CRITICAL(&_state_mux);
    xSemaphoreGive(_loop_mutex);

    bool io_error{false};
    uint32_t dst_frame{0u};
    const uint32_t max_frames = dsp.max_loop_frames;

    if (fmt.sample_rate == _sample_rate)
    {
      uint32_t src_left = total_src_frames;
      while (src_left > 0u && dst_frame < max_frames)
      {
        portENTER_CRITICAL(&_state_mux);
        const bool stopping = _stop_requested;
        portEXIT_CRITICAL(&_state_mux);
        if (stopping)
        {
          io_error = true;
          break;
        }

        uint32_t batch = (src_left < IO_CHUNK_FRAMES) ? src_left : IO_CHUNK_FRAMES;
        if (batch > max_frames - dst_frame)
          batch = max_frames - dst_frame;

        const size_t bytes_to_read = static_cast<size_t>(batch) * fmt.block_align;
        if (!_fs.readFromFileExact(file, raw_buf, bytes_to_read, 0u))
        {
          io_error = true;
          break;
        }

        const uint8_t* ptr = raw_buf;
        for (uint32_t i{0u}; i < batch; ++i)
        {
          float l{0.0f};
          float r{0.0f};
          decodeWavFrame(ptr, fmt, l, r);
          mix_buf[i * 2u] = l * clamped_gain;
          mix_buf[i * 2u + 1u] = r * clamped_gain;
          ptr += fmt.block_align;
        }

        __commitWavChunk(mix_buf, dst_frame, batch, do_overlay, existing_len);
        dst_frame += batch;
        src_left -= batch;
      }
    }
    else
    {
      // Однополюсний антиаліасинговий LPF перед децимацією при даунсемплінгу
      const bool use_aa_lpf = (fmt.sample_rate > _sample_rate);
      const float aa_alpha = use_aa_lpf ? clampFloat(1.0f - expf(-TWO_PI_F * (0.42f * static_cast<float>(_sample_rate)) / static_cast<float>(fmt.sample_rate)), 0.05f, 1.0f) : 1.0f;
      float aa_l{0.0f};
      float aa_r{0.0f};
      uint32_t raw_pos{0u};
      uint32_t raw_count{0u};
      uint32_t file_frames_left{total_src_frames};

      auto readNextFrame = [&](float& out_l, float& out_r) -> bool
      {
        if (raw_pos >= raw_count)
        {
          portENTER_CRITICAL(&_state_mux);
          const bool stopping = _stop_requested;
          portEXIT_CRITICAL(&_state_mux);
          if (stopping)
          {
            io_error = true;
            return false;
          }

          if (file_frames_left == 0u)
            return false;

          const uint32_t to_read = (file_frames_left < IO_CHUNK_FRAMES) ? file_frames_left : IO_CHUNK_FRAMES;
          if (!_fs.readFromFileExact(file, raw_buf, static_cast<size_t>(to_read) * fmt.block_align, 0u))
          {
            io_error = true;
            return false;
          }

          file_frames_left -= to_read;
          raw_count = to_read;
          raw_pos = 0u;
        }

        decodeWavFrame(raw_buf + raw_pos * fmt.block_align, fmt, out_l, out_r);
        if (use_aa_lpf)
        {
          aa_l += (out_l - aa_l) * aa_alpha;
          aa_r += (out_r - aa_r) * aa_alpha;
          out_l = aa_l;
          out_r = aa_r;
        }
        ++raw_pos;
        return true;
      };

      float s0_l{0.0f};
      float s0_r{0.0f};
      float s1_l{0.0f};
      float s1_r{0.0f};
      bool has_next{false};

      if (readNextFrame(s0_l, s0_r))
      {
        has_next = readNextFrame(s1_l, s1_r);
        if (!has_next)
        {
          s1_l = s0_l;
          s1_r = s0_r;
        }

        const uint32_t step_int = fmt.sample_rate / _sample_rate;
        const uint32_t step_rem = fmt.sample_rate % _sample_rate;
        uint32_t rem_acc{0u};
        uint32_t cur_idx{0u};
        uint32_t target_idx{0u};
        uint32_t mix_count{0u};

        while (dst_frame + mix_count < max_frames && !io_error)
        {
          bool exhausted{false};
          while (cur_idx < target_idx)
          {
            if (!has_next)
            {
              exhausted = true;
              break;
            }

            s0_l = s1_l;
            s0_r = s1_r;
            ++cur_idx;
            if (!readNextFrame(s1_l, s1_r))
            {
              s1_l = s0_l;
              s1_r = s0_r;
              has_next = false;
            }
          }

          if (exhausted || io_error)
            break;

          const float frac = static_cast<float>(rem_acc) * dsp.inv_sample_rate;
          mix_buf[mix_count * 2u] = (s0_l + (s1_l - s0_l) * frac) * clamped_gain;
          mix_buf[mix_count * 2u + 1u] = (s0_r + (s1_r - s0_r) * frac) * clamped_gain;
          ++mix_count;

          if (mix_count >= IO_CHUNK_FRAMES)
          {
            __commitWavChunk(mix_buf, dst_frame, mix_count, do_overlay, existing_len);
            dst_frame += mix_count;
            mix_count = 0u;
          }

          target_idx += step_int;
          rem_acc += step_rem;
          if (rem_acc >= _sample_rate)
          {
            rem_acc -= _sample_rate;
            ++target_idx;
          }
        }

        if (!io_error && mix_count > 0u)
        {
          __commitWavChunk(mix_buf, dst_frame, mix_count, do_overlay, existing_len);
          dst_frame += mix_count;
        }
      }
      else
      {
        io_error = true;
      }
    }

    free(raw_buf);
    free(mix_buf);
    _fs.closeFile(file);

    bool result{false};
    xSemaphoreTake(_loop_mutex, portMAX_DELAY);
    if (!io_error)
    {
      if (do_overlay)
      {
        if (dst_frame > existing_len)
          dsp.loop_len_frames = dst_frame;

        if (dst_frame > 0u)
          __applyLoopSeamFade();

        if (auto_play && dsp.looper_state == LooperState::STOPPED)
          dsp.looper_state = LooperState::PLAYING;

        result = (dst_frame > 0u);
      }
      else if (dst_frame >= MIN_LOOP_FRAMES)
      {
        dsp.loop_len_frames = dst_frame;
        dsp.loop_pos_frame = 0u;
        __applyLoopSeamFade();
        dsp.looper_state = auto_play ? LooperState::PLAYING : LooperState::STOPPED;
        result = true;
      }
      else
      {
        dsp.loop_len_frames = 0u;
        dsp.loop_pos_frame = 0u;
        dsp.looper_state = LooperState::EMPTY;
      }
    }
    else if (!do_overlay)
    {
      dsp.loop_len_frames = 0u;
      dsp.loop_pos_frame = 0u;
      dsp.looper_state = LooperState::EMPTY;
    }

    dsp.loop_write_locked = false;
    portENTER_CRITICAL(&_state_mux);
    dsp.snap_looper_state = dsp.looper_state;
    dsp.snap_loop_len_frames = dsp.loop_len_frames;
    dsp.snap_loop_pos_frame = dsp.loop_pos_frame;
    dsp.snap_loop_io_busy = false;
    portEXIT_CRITICAL(&_state_mux);
    xSemaphoreGive(_loop_mutex);

    xSemaphoreGive(io_mux);
    portENTER_CRITICAL(&_state_mux);
    --_active_io_count;
    portEXIT_CRITICAL(&_state_mux);

    if (!result)
      log_e("SynthGenerator: помилка завантаження WAV-доріжки (%s)", path);

    return result;
  }

  bool SynthGenerator::saveLoopToWav(const char* path)
  {
    if (!path || path[0] == '\0')
      return false;

    if (!_fs.isMounted())
    {
      log_e("SynthGenerator: карта пам'яті не примонтована");
      return false;
    }

    portENTER_CRITICAL(&_state_mux);
    if (!_is_inited || _stop_requested || !_dsp || !_dsp->loop_buf)
    {
      portEXIT_CRITICAL(&_state_mux);
      return false;
    }
    ++_active_io_count;
    SemaphoreHandle_t io_mux = _io_mutex;
    portEXIT_CRITICAL(&_state_mux);

    xSemaphoreTake(io_mux, portMAX_DELAY);

    portENTER_CRITICAL(&_state_mux);
    const bool aborted_early = _stop_requested || !_dsp || !_dsp->loop_buf;
    portEXIT_CRITICAL(&_state_mux);

    if (aborted_early)
    {
      xSemaphoreGive(io_mux);
      portENTER_CRITICAL(&_state_mux);
      --_active_io_count;
      portEXIT_CRITICAL(&_state_mux);
      return false;
    }

    DspState& dsp = *_dsp;
    xSemaphoreTake(_loop_mutex, portMAX_DELAY);
    if (dsp.looper_state == LooperState::RECORDING || dsp.loop_len_frames < MIN_LOOP_FRAMES)
    {
      const bool is_rec = (dsp.looper_state == LooperState::RECORDING);
      xSemaphoreGive(_loop_mutex);
      xSemaphoreGive(io_mux);
      portENTER_CRITICAL(&_state_mux);
      --_active_io_count;
      portEXIT_CRITICAL(&_state_mux);
      log_e("SynthGenerator: %s", is_rec ? "зупиніть запис перед збереженням WAV" : "немає записаної доріжки для збереження");
      return false;
    }

    const uint32_t save_frames = dsp.loop_len_frames;
    dsp.loop_read_locked = true;
    portENTER_CRITICAL(&_state_mux);
    dsp.snap_loop_io_busy = true;
    portEXIT_CRITICAL(&_state_mux);
    xSemaphoreGive(_loop_mutex);

    int16_t* io_buf = static_cast<int16_t*>(allocTempBuffer(IO_CHUNK_FRAMES * 2u * sizeof(int16_t)));
    bool ok{false};

    if (io_buf)
    {
      FILE* file = _fs.openFile(path, "wb");
      if (file)
      {
        const uint32_t data_bytes = save_frames * 2u * sizeof(int16_t);
        WavFileHeader hdr{};
        memcpy(hdr.riff_id, "RIFF", 4u);
        hdr.riff_size = 36u + data_bytes;
        memcpy(hdr.wave_id, "WAVE", 4u);
        memcpy(hdr.fmt_id, "fmt ", 4u);
        hdr.fmt_size = 16u;
        hdr.audio_format = WAV_FMT_PCM;
        hdr.num_channels = 2u;
        hdr.sample_rate = _sample_rate;
        hdr.block_align = 4u;
        hdr.byte_rate = _sample_rate * hdr.block_align;
        hdr.bits_per_sample = 16u;
        memcpy(hdr.data_id, "data", 4u);
        hdr.data_size = data_bytes;

        ok = (_fs.writeToFile(file, &hdr, sizeof(hdr)) == sizeof(hdr));

        uint32_t frame_pos{0u};
        while (ok && frame_pos < save_frames)
        {
          portENTER_CRITICAL(&_state_mux);
          const bool stopping = _stop_requested;
          portEXIT_CRITICAL(&_state_mux);
          if (stopping)
          {
            ok = false;
            break;
          }

          const uint32_t remaining = save_frames - frame_pos;
          const uint32_t batch = (remaining < IO_CHUNK_FRAMES) ? remaining : IO_CHUNK_FRAMES;
          const uint32_t total_samples = batch * 2u;
          const size_t batch_bytes = static_cast<size_t>(total_samples) * sizeof(int16_t);

          xSemaphoreTake(_loop_mutex, portMAX_DELAY);
          memcpy(io_buf, dsp.loop_buf + frame_pos * 2u, batch_bytes);
          xSemaphoreGive(_loop_mutex);

          for (uint32_t i{0u}; i < total_samples; ++i)
          {
            const float s = static_cast<float>(io_buf[i]) * INV_LOOP_HEADROOM_SCALE;
            io_buf[i] = static_cast<int16_t>(softLimitUnit(s) * PCM16_MAX_F);
          }

          if (_fs.writeToFile(file, io_buf, batch_bytes) != batch_bytes)
            ok = false;

          frame_pos += batch;
        }

        _fs.closeFile(file);
        if (!ok)
          _fs.rmFile(path);
      }
      free(io_buf);
    }
    else
    {
      log_e("SynthGenerator: не вдалося виділити тимчасовий буфер запису WAV");
    }

    xSemaphoreTake(_loop_mutex, portMAX_DELAY);
    dsp.loop_read_locked = false;
    portENTER_CRITICAL(&_state_mux);
    dsp.snap_loop_io_busy = false;
    portEXIT_CRITICAL(&_state_mux);
    xSemaphoreGive(_loop_mutex);

    xSemaphoreGive(io_mux);
    portENTER_CRITICAL(&_state_mux);
    --_active_io_count;
    portEXIT_CRITICAL(&_state_mux);

    if (!ok)
      log_e("SynthGenerator: не вдалося зберегти WAV-файл (%s)", path);

    return ok;
  }

  void SynthGenerator::__triggerVoice(uint8_t src, uint8_t id, float freq_hz, float vel, uint32_t auto_off_samples, bool use_base_freq)
  {
    DspState& dsp = *_dsp;

    if (src == VOICE_SRC_MANUAL && dsp.block_tgt.mono_mode)
    {
      int32_t held_manual_idx{-1};
      int32_t rel_manual_idx{-1};
      int32_t idle_idx{-1};
      int32_t steal_rel_idx{-1};
      float steal_rel_env{2.0f};
      int32_t oldest_idx{0};
      uint32_t oldest_age{0xFFFFFFFFu};

      for (uint32_t v{0u}; v < MAX_VOICES; ++v)
      {
        const Voice& voice = dsp.voices[v];
        if (voice.src == VOICE_SRC_MANUAL && voice.gate && voice.id == id)
          return;

        if (voice.src == VOICE_SRC_MANUAL && voice.stage != ENV_IDLE)
        {
          if (voice.gate && held_manual_idx < 0)
            held_manual_idx = static_cast<int32_t>(v);
          else if (!voice.gate && rel_manual_idx < 0)
            rel_manual_idx = static_cast<int32_t>(v);
        }

        if (voice.stage == ENV_IDLE && idle_idx < 0)
          idle_idx = static_cast<int32_t>(v);

        if (voice.stage == ENV_RELEASE && voice.env < steal_rel_env)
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
        Voice& v = dsp.voices[manual_idx];
        const bool legato = v.gate;
        v.id = id;
        v.target_freq_hz = freq_hz;
        v.vel = vel;
        v.release_rate = 0.0f;
        v.auto_off_samples = auto_off_samples;
        if (!legato)
          v.stage = ENV_ATTACK;

        v.gate = true;
        v.use_base_freq = use_base_freq;
        v.age = ++dsp.voice_age_counter;
        return;
      }

      int32_t target_idx = idle_idx;
      if (target_idx < 0)
        target_idx = steal_rel_idx;
      if (target_idx < 0)
        target_idx = oldest_idx;

      Voice& v = dsp.voices[target_idx];
      const bool is_idle = (v.stage == ENV_IDLE);
      v.id = id;
      v.src = VOICE_SRC_MANUAL;
      v.freq_hz = freq_hz;
      v.target_freq_hz = freq_hz;
      if (is_idle)
      {
        v.phase = 0.0f;
        v.env = 0.0f;
      }
      v.vel = vel;
      v.release_rate = 0.0f;
      v.auto_off_samples = auto_off_samples;
      v.stage = ENV_ATTACK;
      v.gate = true;
      v.use_base_freq = use_base_freq;
      v.age = ++dsp.voice_age_counter;
      return;
    }

    int32_t reuse_idx{-1};
    int32_t idle_idx{-1};
    int32_t steal_rel_idx{-1};
    float steal_rel_env{2.0f};
    int32_t oldest_idx{0};
    uint32_t oldest_age{0xFFFFFFFFu};

    for (uint32_t v{0u}; v < MAX_VOICES; ++v)
    {
      const Voice& voice = dsp.voices[v];
      if (voice.gate && voice.src == src && voice.id == id)
        return;

      if (voice.stage == ENV_IDLE && idle_idx < 0)
        idle_idx = static_cast<int32_t>(v);
      else if (voice.src == src && voice.id == id && voice.stage == ENV_RELEASE)
        reuse_idx = static_cast<int32_t>(v);

      if (voice.stage == ENV_RELEASE && voice.env < steal_rel_env)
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

    int32_t target_idx = reuse_idx;
    if (target_idx < 0)
      target_idx = idle_idx;
    if (target_idx < 0)
      target_idx = steal_rel_idx;
    if (target_idx < 0)
      target_idx = oldest_idx;

    Voice& v = dsp.voices[target_idx];
    const bool is_retrigger = (v.stage != ENV_IDLE);
    v.id = id;
    v.src = src;
    v.target_freq_hz = freq_hz;
    if (!is_retrigger || !use_base_freq)
      v.freq_hz = freq_hz;

    if (!is_retrigger)
    {
      v.phase = 0.0f;
      v.env = 0.0f;
    }
    v.vel = vel;
    v.release_rate = 0.0f;
    v.auto_off_samples = auto_off_samples;
    v.stage = ENV_ATTACK;
    v.gate = true;
    v.use_base_freq = use_base_freq;
    v.age = ++dsp.voice_age_counter;
  }

  void SynthGenerator::__releaseVoice(uint8_t src, uint8_t id, float release_samples)
  {
    DspState& dsp = *_dsp;
    for (uint32_t v{0u}; v < MAX_VOICES; ++v)
    {
      Voice& voice = dsp.voices[v];
      if (!voice.gate || voice.src != src)
        continue;

      if (id != MIDI_NOTE_NONE && voice.id != id)
        continue;

      voice.gate = false;
      voice.auto_off_samples = 0u;
      if (voice.env <= 0.0f)
      {
        voice.env = 0.0f;
        voice.stage = ENV_IDLE;
      }
      else
      {
        voice.stage = ENV_RELEASE;
        voice.release_rate = (release_samples > 1.0f) ? (voice.env / release_samples) : 1.0f;
      }
    }
  }

  void SynthGenerator::__executeLoopTransition(uint8_t cmd_type)
  {
    DspState& dsp = *_dsp;
    if (!dsp.loop_buf || dsp.loop_write_locked)
      return;

    const bool mutating = (cmd_type == CMD_LOOP_REC_START) ||
        (cmd_type == CMD_LOOP_REC_STOP) || (cmd_type == CMD_LOOP_CLEAR);
    if (dsp.loop_read_locked && mutating)
      return;

    if (cmd_type == CMD_LOOP_REC_START)
    {
      dsp.loop_len_frames = 0u;
      dsp.loop_pos_frame = 0u;
      dsp.looper_state = LooperState::RECORDING;
    }
    else if (cmd_type == CMD_LOOP_REC_STOP)
    {
      if (dsp.looper_state == LooperState::RECORDING)
      {
        if (dsp.loop_len_frames >= MIN_LOOP_FRAMES)
        {
          __applyLoopSeamFade();
          dsp.loop_pos_frame = 0u;
          dsp.looper_state = LooperState::PLAYING;
        }
        else
        {
          dsp.loop_len_frames = 0u;
          dsp.loop_pos_frame = 0u;
          dsp.looper_state = LooperState::EMPTY;
        }
      }
    }
    else if (cmd_type == CMD_LOOP_OVERDUB_START)
    {
      if (dsp.looper_state == LooperState::RECORDING)
      {
        if (dsp.loop_len_frames >= MIN_LOOP_FRAMES)
        {
          __applyLoopSeamFade();
          dsp.loop_pos_frame = 0u;
          dsp.looper_state = LooperState::OVERDUBBING;
        }
        else
        {
          dsp.loop_len_frames = 0u;
          dsp.loop_pos_frame = 0u;
          dsp.looper_state = LooperState::EMPTY;
        }
      }
      else if (dsp.loop_len_frames >= MIN_LOOP_FRAMES)
      {
        dsp.looper_state = LooperState::OVERDUBBING;
      }
    }
    else if (cmd_type == CMD_LOOP_OVERDUB_STOP)
    {
      if (dsp.looper_state == LooperState::OVERDUBBING)
        dsp.looper_state = LooperState::PLAYING;
    }
    else if (cmd_type == CMD_LOOP_PLAY)
    {
      if (dsp.looper_state == LooperState::RECORDING)
      {
        if (dsp.loop_len_frames >= MIN_LOOP_FRAMES)
        {
          __applyLoopSeamFade();
          dsp.loop_pos_frame = 0u;
          dsp.looper_state = LooperState::PLAYING;
        }
        else
        {
          dsp.loop_len_frames = 0u;
          dsp.loop_pos_frame = 0u;
          dsp.looper_state = LooperState::EMPTY;
        }
      }
      else if (dsp.loop_len_frames >= MIN_LOOP_FRAMES)
      {
        dsp.looper_state = LooperState::PLAYING;
      }
    }
    else if (cmd_type == CMD_LOOP_STOP)
    {
      if (dsp.looper_state == LooperState::RECORDING)
      {
        if (dsp.loop_len_frames >= MIN_LOOP_FRAMES)
        {
          __applyLoopSeamFade();
          dsp.loop_pos_frame = 0u;
          dsp.looper_state = LooperState::STOPPED;
        }
        else
        {
          dsp.loop_len_frames = 0u;
          dsp.loop_pos_frame = 0u;
          dsp.looper_state = LooperState::EMPTY;
        }
      }
      else if (dsp.loop_len_frames >= MIN_LOOP_FRAMES)
      {
        dsp.loop_pos_frame = 0u;
        dsp.looper_state = LooperState::STOPPED;
      }
    }
    else if (cmd_type == CMD_LOOP_CLEAR)
    {
      dsp.loop_len_frames = 0u;
      dsp.loop_pos_frame = 0u;
      dsp.looper_state = LooperState::EMPTY;
    }
  }

  void SynthGenerator::__updateFilterCoeffs(float cutoff_norm)
  {
    DspState& dsp = *_dsp;
    const float clamped_cut = clampFloat(cutoff_norm, 0.0f, 1.0f);
    const float cutoff_hz = clampFloat(MIN_CUTOFF_HZ * powf(CUTOFF_RATIO_MAX, clamped_cut), MIN_FREQ_HZ, dsp.max_freq_hz);
    const float g = tanf(PI_F * cutoff_hz * dsp.inv_sample_rate);
    const float k = 2.0f - MAX_RESONANCE_FACTOR * dsp.smooth_resonance;
    const float a1 = 1.0f / (1.0f + g * (g + k));
    const float a2 = g * a1;
    const float a3 = g * a2;

    dsp.svf_k = k;
    dsp.svf_a1 = a1;
    dsp.svf_a2 = a2;
    dsp.svf_a3 = a3;
    dsp.last_eff_cutoff = clamped_cut;
    dsp.last_svf_res = dsp.smooth_resonance;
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

  void SynthGenerator::__commitWavChunk(const float* stereo_chunk, uint32_t dst_frame, uint32_t count, bool overlay, uint32_t existing_len)
  {
    DspState& dsp = *_dsp;
    xSemaphoreTake(_loop_mutex, portMAX_DELAY);

    for (uint32_t i{0u}; i < count; ++i)
    {
      const uint32_t frame_idx = dst_frame + i;
      const uint32_t off = frame_idx * 2u;
      const float in_l = stereo_chunk[i * 2u];
      const float in_r = stereo_chunk[i * 2u + 1u];

      if (overlay && frame_idx < existing_len)
      {
        const float old_l = static_cast<float>(dsp.loop_buf[off]) * INV_LOOP_HEADROOM_SCALE;
        const float old_r = static_cast<float>(dsp.loop_buf[off + 1u]) * INV_LOOP_HEADROOM_SCALE;
        dsp.loop_buf[off] = static_cast<int16_t>(softClipHeadroom(old_l + in_l) * LOOP_HEADROOM_SCALE);
        dsp.loop_buf[off + 1u] = static_cast<int16_t>(softClipHeadroom(old_r + in_r) * LOOP_HEADROOM_SCALE);
      }
      else
      {
        dsp.loop_buf[off] = static_cast<int16_t>(softClipHeadroom(in_l) * LOOP_HEADROOM_SCALE);
        dsp.loop_buf[off + 1u] = static_cast<int16_t>(softClipHeadroom(in_r) * LOOP_HEADROOM_SCALE);
      }
    }

    xSemaphoreGive(_loop_mutex);
  }

  void SynthGenerator::__processCommands()
  {
    DspState& dsp = *_dsp;
    uint8_t cmd_count{0u};

    portENTER_CRITICAL(&_state_mux);
    while (dsp.cmd_tail != dsp.cmd_head && cmd_count < CMD_QUEUE_SIZE)
    {
      dsp.local_cmds[cmd_count++] = dsp.cmd_queue[dsp.cmd_tail];
      dsp.cmd_tail = static_cast<uint8_t>((dsp.cmd_tail + 1u) & CMD_QUEUE_MASK);
    }
    portEXIT_CRITICAL(&_state_mux);

    const TargetParams& tgt = dsp.block_tgt;
    const float sr_f = static_cast<float>(_sample_rate);
    const float release_samples = mapQuadratic(tgt.release, MIN_RELEASE_SEC, MAX_RELEASE_SEC) * sr_f;
    const float grace_samples = QUANTIZE_GRACE_SEC * sr_f;

    for (uint8_t c{0u}; c < cmd_count; ++c)
    {
      const AudioCmd& cmd = dsp.local_cmds[c];

      if (cmd.type == CMD_NOTE_ON || cmd.type == CMD_NOTE_ON_BASE)
      {
        const bool is_base = (cmd.type == CMD_NOTE_ON_BASE);
        const float note_freq = is_base ? tgt.base_freq_hz : cmd.freq_hz;
        const uint8_t rec_midi = (cmd.midi_note <= 127u) ? cmd.midi_note : freqToMidi(note_freq);

        if (tgt.seq_enabled && tgt.seq_record && tgt.seq_len > 0u)
        {
          const float progress = (dsp.cur_step_len > 0.0f) ? (dsp.step_sample_pos / dsp.cur_step_len) : 0.0f;
          const uint8_t rec_step = (progress < 0.5f) ? static_cast<uint8_t>(dsp.seq_step % tgt.seq_len) : static_cast<uint8_t>((dsp.seq_step + 1u) % tgt.seq_len);

          portENTER_CRITICAL(&_state_mux);
          SeqStep& st = dsp.seq_steps[rec_step];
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
            if (st.count < MAX_SEQ_STEP_NOTES)
              st.notes[st.count++] = rec_midi;
            else
              st.notes[MAX_SEQ_STEP_NOTES - 1u] = rec_midi;
          }
          portEXIT_CRITICAL(&_state_mux);
        }

        if (tgt.arp_mode != ArpMode::OFF)
        {
          bool exists{false};
          for (uint8_t i{0u}; i < dsp.held_key_count; ++i)
          {
            if (dsp.held_keys[i].id == cmd.id)
            {
              exists = true;
              break;
            }
          }

          if (!exists && dsp.held_key_count < MAX_HELD_KEYS)
          {
            uint8_t pos = dsp.held_key_count;
            while (pos > 0u && dsp.held_keys[pos - 1u].freq_hz > note_freq)
            {
              dsp.held_keys[pos] = dsp.held_keys[pos - 1u];
              --pos;
            }
            dsp.held_keys[pos].id = cmd.id;
            dsp.held_keys[pos].freq_hz = note_freq;
            ++dsp.held_key_count;
          }
          continue;
        }

        const bool on_beat_grace = (tgt.note_quantize == QuantizeGrid::OFF) ||
            (matchesGrid(dsp.clock_step_16th, tgt.note_quantize) && dsp.step_sample_pos <= grace_samples);

        if (on_beat_grace)
        {
          __triggerVoice(VOICE_SRC_MANUAL, cmd.id, note_freq, 1.0f, 0u, is_base);
        }
        else
        {
          bool already_held{false};
          for (uint32_t v{0u}; v < MAX_VOICES; ++v)
          {
            if (dsp.voices[v].gate && dsp.voices[v].src == VOICE_SRC_MANUAL && dsp.voices[v].id == cmd.id)
            {
              already_held = true;
              break;
            }
          }

          int32_t free_slot{-1};
          for (uint32_t p{0u}; p < MAX_VOICES; ++p)
          {
            PendingNote& pn = dsp.pending_notes[p];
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
            PendingNote& pn = dsp.pending_notes[free_slot];
            pn.freq_hz = note_freq;
            pn.id = cmd.id;
            pn.active = true;
            pn.released_early = false;
            pn.use_base_freq = is_base;
          }
        }
      }
      else if (cmd.type == CMD_NOTE_OFF)
      {
        for (uint8_t i{0u}; i < dsp.held_key_count; ++i)
        {
          if (dsp.held_keys[i].id == cmd.id)
          {
            for (uint8_t j = i; j + 1u < dsp.held_key_count; ++j)
              dsp.held_keys[j] = dsp.held_keys[j + 1u];

            --dsp.held_key_count;
            break;
          }
        }

        if (dsp.held_key_count == 0u && tgt.arp_mode != ArpMode::OFF)
          __releaseVoice(VOICE_SRC_ARP, MIDI_NOTE_NONE, release_samples);

        for (uint32_t p{0u}; p < MAX_VOICES; ++p)
        {
          if (dsp.pending_notes[p].active && dsp.pending_notes[p].id == cmd.id)
            dsp.pending_notes[p].released_early = true;
        }

        __releaseVoice(VOICE_SRC_MANUAL, cmd.id, release_samples);
      }
      else if (cmd.type == CMD_ALL_NOTES_OFF)
      {
        dsp.held_key_count = 0u;
        for (uint32_t p{0u}; p < MAX_VOICES; ++p)
          dsp.pending_notes[p].active = false;

        __releaseVoice(VOICE_SRC_MANUAL, MIDI_NOTE_NONE, release_samples);
        __releaseVoice(VOICE_SRC_SEQ, MIDI_NOTE_NONE, release_samples);
        __releaseVoice(VOICE_SRC_ARP, MIDI_NOTE_NONE, release_samples);
      }
      else if (cmd.type == CMD_STOP_ALL_SOUND)
      {
        dsp.held_key_count = 0u;
        for (uint32_t p{0u}; p < MAX_VOICES; ++p)
          dsp.pending_notes[p].active = false;

        for (uint32_t v{0u}; v < MAX_VOICES; ++v)
        {
          dsp.voices[v].stage = ENV_IDLE;
          dsp.voices[v].env = 0.0f;
          dsp.voices[v].gate = false;
          dsp.voices[v].auto_off_samples = 0u;
        }

        dsp.svf_ic1eq = 0.0f;
        dsp.svf_ic2eq = 0.0f;
        dsp.bc_phase = 0.0f;
        dsp.bc_hold = 0.0f;
        dsp.chorus_write_idx = 0u;
        dsp.chorus_active = false;
        memset(dsp.chorus_buf, 0, CHORUS_BUF_LEN * sizeof(float));

        dsp.delay_lp_state = 0.0f;
        dsp.delay_write_idx = 0u;
        dsp.delay_active = false;
        memset(dsp.delay_buf, 0, dsp.delay_buf_len * sizeof(float));

        dsp.reverb_active = false;
        memset(dsp.reverb_mem, 0, dsp.reverb_total_samples * sizeof(float));
        for (uint32_t i{0u}; i < REVERB_NUM_COMBS; ++i)
        {
          dsp.comb_l[i].filter_store = 0.0f;
          dsp.comb_l[i].idx = 0u;
          dsp.comb_r[i].filter_store = 0.0f;
          dsp.comb_r[i].idx = 0u;
        }
        for (uint32_t i{0u}; i < REVERB_NUM_ALLPASS; ++i)
        {
          dsp.ap_l[i].idx = 0u;
          dsp.ap_r[i].idx = 0u;
        }
      }
      else if (cmd.type >= CMD_LOOP_REC_START && cmd.type <= CMD_LOOP_CLEAR)
      {
        xSemaphoreTake(_loop_mutex, portMAX_DELAY);
        const bool mutating = (cmd.type == CMD_LOOP_REC_START) ||
            (cmd.type == CMD_LOOP_REC_STOP) || (cmd.type == CMD_LOOP_CLEAR);

        if (dsp.loop_buf && !dsp.loop_write_locked && (!dsp.loop_read_locked || !mutating))
        {
          const bool quantizable = (tgt.loop_quantize != QuantizeGrid::OFF) &&
              (cmd.type != CMD_LOOP_STOP) && (cmd.type != CMD_LOOP_CLEAR);

          if (quantizable)
          {
            if (cmd.type == CMD_LOOP_REC_STOP && dsp.pending_loop_cmd == CMD_LOOP_REC_START)
              dsp.pending_loop_cmd = 0u;
            else if (cmd.type == CMD_LOOP_OVERDUB_STOP && dsp.pending_loop_cmd == CMD_LOOP_OVERDUB_START)
              dsp.pending_loop_cmd = 0u;
            else
              dsp.pending_loop_cmd = cmd.type;
          }
          else
          {
            dsp.pending_loop_cmd = 0u;
            __executeLoopTransition(cmd.type);
          }
        }
        xSemaphoreGive(_loop_mutex);
      }
    }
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

    const TargetParams& tgt = dsp.block_tgt;
    const float sr_f = static_cast<float>(_sample_rate);
    const float release_samples = mapQuadratic(tgt.release, MIN_RELEASE_SEC, MAX_RELEASE_SEC) * sr_f;

    if (tgt.arp_mode != dsp.prev_arp_mode)
    {
      if (tgt.arp_mode == ArpMode::OFF)
      {
        dsp.held_key_count = 0u;
        __releaseVoice(VOICE_SRC_ARP, MIDI_NOTE_NONE, release_samples);
      }
      dsp.arp_index = 0;
      dsp.arp_dir = 1;
      dsp.prev_arp_mode = tgt.arp_mode;
    }

    if (tgt.seq_enabled != dsp.prev_seq_enabled)
    {
      if (!tgt.seq_enabled)
        __releaseVoice(VOICE_SRC_SEQ, MIDI_NOTE_NONE, release_samples);
      else
        dsp.seq_step = static_cast<uint8_t>(tgt.seq_len - 1u);

      dsp.prev_seq_enabled = tgt.seq_enabled;
    }

    if (tgt.note_quantize == QuantizeGrid::OFF)
    {
      const uint32_t tap_hold = static_cast<uint32_t>(QUANTIZE_TAP_HOLD_SEC * sr_f);
      for (uint32_t p{0u}; p < MAX_VOICES; ++p)
      {
        PendingNote& pn = dsp.pending_notes[p];
        if (!pn.active)
          continue;

        const float f = pn.use_base_freq ? tgt.base_freq_hz : pn.freq_hz;
        __triggerVoice(VOICE_SRC_MANUAL, pn.id, f, 1.0f, pn.released_early ? tap_hold : 0u, pn.use_base_freq);
        pn.active = false;
      }
    }

    for (uint32_t v{0u}; v < MAX_VOICES; ++v)
    {
      Voice& voice = dsp.voices[v];
      if (!voice.gate || voice.auto_off_samples == 0u)
        continue;

      if (voice.auto_off_samples <= BLOCK_FRAMES)
      {
        voice.auto_off_samples = 0u;
        voice.gate = false;
        if (voice.env <= 0.0f)
        {
          voice.env = 0.0f;
          voice.stage = ENV_IDLE;
        }
        else
        {
          voice.stage = ENV_RELEASE;
          voice.release_rate = (release_samples > 1.0f) ? (voice.env / release_samples) : 1.0f;
        }
      }
      else
      {
        voice.auto_off_samples -= BLOCK_FRAMES;
      }
    }

    dsp.cur_step_len = calcStepSamples(_sample_rate, tgt.bpm, tgt.swing, dsp.clock_step_16th);
    int32_t metro_trigger_offset{-1};
    bool metro_trigger_accent{false};
    int32_t loop_trigger_offset = (tgt.loop_quantize == QuantizeGrid::OFF) ? 0 : -1;

    if (dsp.step_sample_pos + static_cast<float>(BLOCK_FRAMES) >= dsp.cur_step_len)
    {
      int32_t tick_offset = static_cast<int32_t>(dsp.cur_step_len - dsp.step_sample_pos);
      if (tick_offset < 0)
      {
        tick_offset = 0;
        dsp.step_sample_pos = 0.0f;
      }
      else
      {
        dsp.step_sample_pos = dsp.step_sample_pos + static_cast<float>(BLOCK_FRAMES) - dsp.cur_step_len;
      }

      if (tick_offset >= static_cast<int32_t>(BLOCK_FRAMES))
        tick_offset = static_cast<int32_t>(BLOCK_FRAMES - 1u);

      dsp.clock_step_16th = static_cast<uint8_t>((dsp.clock_step_16th + 1u) & 15u);
      dsp.cur_step_len = calcStepSamples(_sample_rate, tgt.bpm, tgt.swing, dsp.clock_step_16th);

      if (tgt.metro_enabled && (dsp.clock_step_16th & 3u) == 0u)
      {
        metro_trigger_offset = tick_offset;
        metro_trigger_accent = (dsp.clock_step_16th == 0u);
      }

      if (tgt.loop_quantize != QuantizeGrid::OFF && matchesGrid(dsp.clock_step_16th, tgt.loop_quantize))
        loop_trigger_offset = tick_offset;

      if (tgt.note_quantize != QuantizeGrid::OFF && matchesGrid(dsp.clock_step_16th, tgt.note_quantize))
      {
        const uint32_t tap_hold = static_cast<uint32_t>(QUANTIZE_TAP_HOLD_SEC * sr_f);
        for (uint32_t p{0u}; p < MAX_VOICES; ++p)
        {
          PendingNote& pn = dsp.pending_notes[p];
          if (!pn.active)
            continue;

          const float f = pn.use_base_freq ? tgt.base_freq_hz : pn.freq_hz;
          __triggerVoice(VOICE_SRC_MANUAL, pn.id, f, 1.0f, pn.released_early ? tap_hold : 0u, pn.use_base_freq);
          pn.active = false;
        }
      }

      const float gate_ratio = 0.10f + 0.85f * tgt.seq_gate;

      if (tgt.seq_enabled && tgt.seq_len > 0u)
      {
        dsp.seq_step = static_cast<uint8_t>((dsp.seq_step + 1u) % tgt.seq_len);

        portENTER_CRITICAL(&_state_mux);
        const SeqStep st = dsp.seq_steps[dsp.seq_step];
        portEXIT_CRITICAL(&_state_mux);

        if (st.count > 0u)
        {
          __releaseVoice(VOICE_SRC_SEQ, MIDI_NOTE_NONE, release_samples);
          const uint32_t gate_samples = static_cast<uint32_t>(dsp.cur_step_len * gate_ratio);
          const float vel = st.accent ? SEQ_ACCENT_VEL : 1.0f;

          for (uint8_t i{0u}; i < st.count; ++i)
          {
            const uint8_t note = st.notes[i];
            if (note <= 127u)
            {
              const uint8_t snapped = snapMidiToScale(note, tgt.scale_type, tgt.scale_root);
              const float f = clampFloat(midiToFreq(snapped), MIN_FREQ_HZ, dsp.max_freq_hz);
              __triggerVoice(VOICE_SRC_SEQ, note, f, vel, (gate_samples > BLOCK_FRAMES) ? gate_samples : BLOCK_FRAMES, false);
            }
          }
        }
      }

      if (tgt.arp_mode != ArpMode::OFF && dsp.held_key_count > 0u && matchesGrid(dsp.clock_step_16th, tgt.arp_rate))
      {
        const int32_t total = static_cast<int32_t>(dsp.held_key_count) * static_cast<int32_t>(tgt.arp_octaves);
        if (total > 0)
        {
          int32_t idx = dsp.arp_index;
          if (idx < 0 || idx >= total)
            idx = 0;

          if (tgt.arp_mode == ArpMode::RANDOM)
            idx = static_cast<int32_t>(nextXorshift(dsp.noise_state) % static_cast<uint32_t>(total));

          const uint8_t key_idx = static_cast<uint8_t>(idx % dsp.held_key_count);
          const int32_t oct = idx / dsp.held_key_count;
          const float arp_freq = clampFloat(dsp.held_keys[key_idx].freq_hz * ldexpf(1.0f, oct), MIN_FREQ_HZ, dsp.max_freq_hz);

          float arp_step_samples = dsp.cur_step_len;
          if (tgt.arp_rate == QuantizeGrid::STEP_8TH)
            arp_step_samples *= 2.0f;
          else if (tgt.arp_rate == QuantizeGrid::BEAT)
            arp_step_samples *= 4.0f;

          const uint32_t arp_gate = static_cast<uint32_t>(arp_step_samples * gate_ratio);
          __releaseVoice(VOICE_SRC_ARP, MIDI_NOTE_NONE, release_samples);
          __triggerVoice(VOICE_SRC_ARP, 0u, arp_freq, 1.0f, (arp_gate > BLOCK_FRAMES) ? arp_gate : BLOCK_FRAMES, false);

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
      dsp.step_sample_pos += static_cast<float>(BLOCK_FRAMES);
    }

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
    dsp.smooth_loop_vol += (tgt.loop_vol - dsp.smooth_loop_vol) * BLOCK_SMOOTH_COEFF;
    dsp.smooth_pulse_width += (tgt.pulse_width - dsp.smooth_pulse_width) * BLOCK_SMOOTH_COEFF;
    dsp.smooth_detune += (tgt.detune - dsp.smooth_detune) * BLOCK_SMOOTH_COEFF;
    dsp.smooth_glide += (tgt.glide - dsp.smooth_glide) * BLOCK_SMOOTH_COEFF;

    if (tgt.chorus_mix == 0.0f && dsp.smooth_chorus_mix < EFFECT_OFF_THRESHOLD)
      dsp.smooth_chorus_mix = 0.0f;
    if (tgt.delay_mix == 0.0f && dsp.smooth_delay_mix < EFFECT_OFF_THRESHOLD)
      dsp.smooth_delay_mix = 0.0f;
    if (tgt.reverb_mix == 0.0f && dsp.smooth_reverb_mix < EFFECT_OFF_THRESHOLD)
      dsp.smooth_reverb_mix = 0.0f;

    float lfo_val{0.0f};
    if (tgt.lfo_target != LfoTarget::OFF && dsp.smooth_lfo_depth > EFFECT_OFF_THRESHOLD)
    {
      const float lfo_hz = mapQuadratic(dsp.smooth_lfo_rate, MIN_LFO_HZ, MAX_LFO_HZ);
      dsp.lfo_phase += lfo_hz * static_cast<float>(BLOCK_FRAMES) * dsp.inv_sample_rate;
      if (dsp.lfo_phase >= 1.0f)
      {
        dsp.lfo_phase -= floorf(dsp.lfo_phase);
        dsp.lfo_sh_val = static_cast<float>(static_cast<int32_t>(nextXorshift(dsp.noise_state))) * INV_INT32_MAX_F;
      }

      if (tgt.lfo_wave == LfoWave::SINE)
      {
        const float pos = dsp.lfo_phase * SINE_LUT_SIZE_F;
        const uint32_t idx_raw = static_cast<uint32_t>(pos);
        const uint32_t idx = idx_raw & (SINE_LUT_SIZE - 1u);
        const float frac = pos - static_cast<float>(idx_raw);
        lfo_val = dsp.sine_lut[idx] + (dsp.sine_lut[idx + 1u] - dsp.sine_lut[idx]) * frac;
      }
      else if (tgt.lfo_wave == LfoWave::TRIANGLE)
      {
        lfo_val = (dsp.lfo_phase < 0.5f) ? (4.0f * dsp.lfo_phase - 1.0f) : (3.0f - 4.0f * dsp.lfo_phase);
      }
      else if (tgt.lfo_wave == LfoWave::SQUARE)
      {
        lfo_val = (dsp.lfo_phase < 0.5f) ? 1.0f : -1.0f;
      }
      else
      {
        lfo_val = dsp.lfo_sh_val;
      }

      lfo_val *= dsp.smooth_lfo_depth;
    }

    float semitones = (dsp.smooth_detune - 0.5f) * 2.0f;
    if (tgt.lfo_target == LfoTarget::PITCH)
      semitones += lfo_val * LFO_MAX_PITCH_SEMITONES;

    const float detune_mult = (fabsf(semitones) > 1.0e-5f) ? powf(2.0f, semitones / 12.0f) : 1.0f;
    const float pitch_mult = ldexpf(1.0f, tgt.octave_shift) * detune_mult;

    float pw = 0.05f + 0.90f * dsp.smooth_pulse_width;
    if (tgt.lfo_target == LfoTarget::PULSE_WIDTH)
      pw = clampFloat(pw + lfo_val * LFO_MAX_PW_MOD, 0.05f, 0.95f);

    const float pw_dc_offset = 2.0f * pw - 1.0f;
    const float glide_sec = dsp.smooth_glide * dsp.smooth_glide * MAX_GLIDE_SEC;
    const float glide_coeff = (glide_sec > 0.0005f) ? (1.0f - expf(-1.0f / (glide_sec * sr_f))) : 1.0f;

    const float sustain_lvl = dsp.smooth_sustain;
    const float attack_samples = mapQuadratic(tgt.attack, MIN_ATTACK_SEC, MAX_ATTACK_SEC) * sr_f;
    const float attack_inc = (attack_samples > 1.0f) ? (1.0f / attack_samples) : 1.0f;
    const float decay_samples = mapQuadratic(tgt.decay, MIN_DECAY_SEC, MAX_DECAY_SEC) * sr_f;
    const float decay_dec = (decay_samples > 1.0f) ? (clampFloat(1.0f - sustain_lvl, 0.0f, 1.0f) / decay_samples) : 1.0f;

    memset(dsp.dry_mono, 0, sizeof(dsp.dry_mono));
    uint8_t active_voices{0u};
    float block_max_env{0.0f};

    for (uint32_t v{0u}; v < MAX_VOICES; ++v)
    {
      Voice& voice = dsp.voices[v];
      if (voice.stage == ENV_IDLE)
        continue;

      ++active_voices;
      if (voice.use_base_freq)
        voice.target_freq_hz = tgt.base_freq_hz;

      float phase = voice.phase;
      float freq_hz = voice.freq_hz;
      float env = voice.env;
      uint8_t stage = voice.stage;
      const float voice_gain = VOICE_GAIN * voice.vel;

      for (uint32_t s{0u}; s < BLOCK_FRAMES; ++s)
      {
        if (glide_coeff < 1.0f && fabsf(voice.target_freq_hz - freq_hz) > 0.01f)
          freq_hz += (voice.target_freq_hz - freq_hz) * glide_coeff;
        else
          freq_hz = voice.target_freq_hz;

        const float eff_freq = clampFloat(freq_hz * pitch_mult, MIN_FREQ_HZ, dsp.max_freq_hz);
        const float dt = eff_freq * dsp.inv_sample_rate;
        float sample{0.0f};

        if (tgt.wave_type == WaveType::SINE)
        {
          const float pos = phase * SINE_LUT_SIZE_F;
          const uint32_t idx_raw = static_cast<uint32_t>(pos);
          const uint32_t idx = idx_raw & (SINE_LUT_SIZE - 1u);
          const float frac = pos - static_cast<float>(idx_raw);
          sample = dsp.sine_lut[idx] + (dsp.sine_lut[idx + 1u] - dsp.sine_lut[idx]) * frac;
        }
        else if (tgt.wave_type == WaveType::TRIANGLE)
        {
          sample = (phase < 0.5f) ? (4.0f * phase - 1.0f) : (3.0f - 4.0f * phase);
        }
        else if (tgt.wave_type == WaveType::SAW)
        {
          sample = (2.0f * phase - 1.0f) - polyBlep(phase, dt);
        }
        else if (tgt.wave_type == WaveType::SQUARE)
        {
          float phase_half = phase + 0.5f;
          if (phase_half >= 1.0f)
            phase_half -= 1.0f;

          sample = ((phase < 0.5f) ? 1.0f : -1.0f) + polyBlep(phase, dt) - polyBlep(phase_half, dt);
        }
        else if (tgt.wave_type == WaveType::PULSE)
        {
          float phase_pw = phase - pw;
          if (phase_pw < 0.0f)
            phase_pw += 1.0f;

          sample = ((phase < pw) ? 1.0f : -1.0f) + polyBlep(phase, dt) - polyBlep(phase_pw, dt) - pw_dc_offset;
        }
        else
        {
          sample = static_cast<float>(static_cast<int32_t>(nextXorshift(dsp.noise_state))) * INV_INT32_MAX_F;
        }

        phase += dt;
        if (phase >= 1.0f)
          phase -= 1.0f;

        if (stage == ENV_ATTACK)
        {
          env += attack_inc;
          if (env >= 1.0f)
          {
            env = 1.0f;
            stage = ENV_DECAY;
          }
        }
        else if (stage == ENV_DECAY)
        {
          if (env > sustain_lvl)
          {
            env -= decay_dec;
            if (env <= sustain_lvl)
            {
              env = sustain_lvl;
              stage = ENV_SUSTAIN;
            }
          }
          else
          {
            env = sustain_lvl;
            stage = ENV_SUSTAIN;
          }
        }
        else if (stage == ENV_SUSTAIN)
        {
          const float diff = sustain_lvl - env;
          if (fabsf(diff) > 1.0e-5f)
            env += diff * SUSTAIN_SMOOTH_COEFF;
          else
            env = sustain_lvl;
        }
        else
        {
          env -= voice.release_rate;
          if (env <= 0.0f)
          {
            env = 0.0f;
            stage = ENV_IDLE;
            break;
          }
        }

        if (env > block_max_env)
          block_max_env = env;

        dsp.dry_mono[s] += sample * env * voice_gain;
      }

      voice.phase = phase;
      voice.freq_hz = freq_hz;
      voice.env = env;
      voice.stage = stage;
    }

    dsp.last_max_env += (block_max_env - dsp.last_max_env) * 0.35f;

    const float target_amp_gain = (tgt.lfo_target == LfoTarget::AMP) ? clampFloat(1.0f - 0.5f * (dsp.smooth_lfo_depth - lfo_val), 0.1f, 1.0f) : 1.0f;

    if (fabsf(target_amp_gain - 1.0f) > 1.0e-4f || fabsf(dsp.prev_lfo_amp_gain - 1.0f) > 1.0e-4f)
    {
      const float amp_step = (target_amp_gain - dsp.prev_lfo_amp_gain) / static_cast<float>(BLOCK_FRAMES);
      float cur_amp = dsp.prev_lfo_amp_gain;
      for (uint32_t s{0u}; s < BLOCK_FRAMES; ++s)
      {
        cur_amp += amp_step;
        dsp.dry_mono[s] *= cur_amp;
      }
      dsp.prev_lfo_amp_gain = target_amp_gain;
    }

    if (tgt.filter_type != dsp.prev_filter_type)
    {
      if (dsp.prev_filter_type == FilterType::BYPASS)
      {
        dsp.svf_ic1eq = 0.0f;
        dsp.svf_ic2eq = 0.0f;
      }
      dsp.prev_filter_type = tgt.filter_type;
    }

    if (tgt.filter_type != FilterType::BYPASS)
    {
      float eff_cutoff = dsp.smooth_cutoff + (dsp.smooth_filter_env - 0.5f) * FILTER_ENV_SPAN * dsp.last_max_env;
      if (tgt.lfo_target == LfoTarget::CUTOFF)
        eff_cutoff += lfo_val * LFO_MAX_CUTOFF_MOD;

      eff_cutoff = clampFloat(eff_cutoff, 0.0f, 1.0f);
      if (fabsf(eff_cutoff - dsp.last_eff_cutoff) > 1.0e-4f || fabsf(dsp.smooth_resonance - dsp.last_svf_res) > 1.0e-4f)
        __updateFilterCoeffs(eff_cutoff);

      const float a1 = dsp.svf_a1;
      const float a2 = dsp.svf_a2;
      const float a3 = dsp.svf_a3;
      const float k = dsp.svf_k;
      float ic1eq = dsp.svf_ic1eq;
      float ic2eq = dsp.svf_ic2eq;

      for (uint32_t s{0u}; s < BLOCK_FRAMES; ++s)
      {
        const float x = dsp.dry_mono[s];
        const float v3 = x - ic2eq;
        const float v1 = a1 * ic1eq + a2 * v3;
        const float v2 = ic2eq + a2 * ic1eq + a3 * v3;
        ic1eq = 2.0f * v1 - ic1eq;
        ic2eq = 2.0f * v2 - ic2eq;

        if (tgt.filter_type == FilterType::LOW_PASS)
          dsp.dry_mono[s] = v2;
        else if (tgt.filter_type == FilterType::BAND_PASS)
          dsp.dry_mono[s] = v1;
        else
          dsp.dry_mono[s] = x - k * v1 - v2;
      }

      dsp.svf_ic1eq = flushDenormal(ic1eq);
      dsp.svf_ic2eq = flushDenormal(ic2eq);
    }

    if (dsp.smooth_drive > EFFECT_OFF_THRESHOLD)
    {
      const float pre_gain = 1.0f + dsp.smooth_drive * 7.0f;
      const float post_gain = 1.0f / (1.0f + dsp.smooth_drive * 1.4f);
      for (uint32_t s{0u}; s < BLOCK_FRAMES; ++s)
        dsp.dry_mono[s] = fastTanh(dsp.dry_mono[s] * pre_gain) * post_gain;
    }

    if (dsp.smooth_bitcrush > EFFECT_OFF_THRESHOLD)
    {
      const float hold_step = 1.0f + dsp.smooth_bitcrush * dsp.smooth_bitcrush * 22.0f;
      const float levels = 128.0f * powf(2.0f, -dsp.smooth_bitcrush * 5.0f);
      const float inv_levels = 1.0f / levels;
      float bc_phase = dsp.bc_phase;
      float bc_hold = dsp.bc_hold;

      for (uint32_t s{0u}; s < BLOCK_FRAMES; ++s)
      {
        bc_phase += 1.0f;
        if (bc_phase >= hold_step)
        {
          bc_phase -= hold_step;
          bc_hold = roundf(dsp.dry_mono[s] * levels) * inv_levels;
        }
        dsp.dry_mono[s] = bc_hold;
      }

      dsp.bc_phase = bc_phase;
      dsp.bc_hold = bc_hold;
    }

    if (dsp.smooth_delay_mix > EFFECT_OFF_THRESHOLD)
      dsp.delay_active = true;

    if (dsp.delay_active)
    {
      if (dsp.smooth_delay_mix <= EFFECT_OFF_THRESHOLD && tgt.delay_mix == 0.0f)
      {
        memset(dsp.delay_buf, 0, dsp.delay_buf_len * sizeof(float));
        dsp.delay_lp_state = 0.0f;
        dsp.delay_write_idx = 0u;
        dsp.delay_active = false;
      }
      else
      {
        const float delay_sec = MIN_DELAY_SEC + (MAX_DELAY_SEC - MIN_DELAY_SEC) * dsp.smooth_delay_time;
        const float delay_samples = clampFloat(delay_sec * sr_f, 1.0f, static_cast<float>(dsp.delay_buf_len - 2u));
        const uint32_t d_int = static_cast<uint32_t>(delay_samples);
        const float d_frac = delay_samples - static_cast<float>(d_int);
        const float fb = dsp.smooth_delay_fb * MAX_DELAY_FEEDBACK;
        const float mix = dsp.smooth_delay_mix * MAX_DELAY_MIX;
        const uint32_t buf_len = dsp.delay_buf_len;
        float* buf = dsp.delay_buf;
        uint32_t w_idx = dsp.delay_write_idx;
        float lp_state = dsp.delay_lp_state;

        for (uint32_t s{0u}; s < BLOCK_FRAMES; ++s)
        {
          const uint32_t r0 = (w_idx >= d_int) ? (w_idx - d_int) : (w_idx + buf_len - d_int);
          const uint32_t r1 = (r0 == 0u) ? (buf_len - 1u) : (r0 - 1u);
          const float delayed = buf[r0] + (buf[r1] - buf[r0]) * d_frac;
          lp_state += (delayed - lp_state) * DELAY_LP_COEFF;

          const float dry = dsp.dry_mono[s];
          buf[w_idx] = flushDenormal(softClipHeadroom(dry + lp_state * fb));
          dsp.dry_mono[s] = dry + delayed * mix;

          if (++w_idx >= buf_len)
            w_idx = 0u;
        }

        dsp.delay_write_idx = w_idx;
        dsp.delay_lp_state = flushDenormal(lp_state);
      }
    }

    if (dsp.smooth_chorus_mix > EFFECT_OFF_THRESHOLD)
      dsp.chorus_active = true;

    if (!dsp.chorus_active)
    {
      memcpy(dsp.live_l, dsp.dry_mono, sizeof(dsp.live_l));
      memcpy(dsp.live_r, dsp.dry_mono, sizeof(dsp.live_r));
    }
    else if (dsp.smooth_chorus_mix <= EFFECT_OFF_THRESHOLD && tgt.chorus_mix == 0.0f)
    {
      memcpy(dsp.live_l, dsp.dry_mono, sizeof(dsp.live_l));
      memcpy(dsp.live_r, dsp.dry_mono, sizeof(dsp.live_r));
      memset(dsp.chorus_buf, 0, CHORUS_BUF_LEN * sizeof(float));
      dsp.chorus_write_idx = 0u;
      dsp.chorus_active = false;
    }
    else
    {
      const float base_d = CHORUS_BASE_SEC * sr_f;
      const float depth_d = CHORUS_DEPTH_SEC * sr_f;
      const float lfo_inc = CHORUS_RATE_HZ * dsp.inv_sample_rate;
      const float mix = dsp.smooth_chorus_mix * MAX_CHORUS_MIX;
      const float dry_g = 1.0f - mix * 0.35f;
      float* cbuf = dsp.chorus_buf;
      uint32_t w_idx = dsp.chorus_write_idx;
      float c_phase = dsp.chorus_lfo_phase;

      for (uint32_t s{0u}; s < BLOCK_FRAMES; ++s)
      {
        const float dry = dsp.dry_mono[s];
        cbuf[w_idx] = dry;

        const float pos = c_phase * SINE_LUT_SIZE_F;
        const uint32_t idx_raw = static_cast<uint32_t>(pos);
        const uint32_t idx = idx_raw & (SINE_LUT_SIZE - 1u);
        const float frac = pos - static_cast<float>(idx_raw);
        const float lfo_s = dsp.sine_lut[idx] + (dsp.sine_lut[idx + 1u] - dsp.sine_lut[idx]) * frac;

        const float dl = base_d + depth_d * lfo_s;
        const uint32_t dl_i = static_cast<uint32_t>(dl);
        const float dl_f = dl - static_cast<float>(dl_i);
        const uint32_t rl0 = (w_idx - dl_i) & CHORUS_BUF_MASK;
        const uint32_t rl1 = (rl0 - 1u) & CHORUS_BUF_MASK;
        const float wet_l = cbuf[rl0] + (cbuf[rl1] - cbuf[rl0]) * dl_f;

        const float dr = base_d - depth_d * lfo_s;
        const uint32_t dr_i = static_cast<uint32_t>(dr);
        const float dr_f = dr - static_cast<float>(dr_i);
        const uint32_t rr0 = (w_idx - dr_i) & CHORUS_BUF_MASK;
        const uint32_t rr1 = (rr0 - 1u) & CHORUS_BUF_MASK;
        const float wet_r = cbuf[rr0] + (cbuf[rr1] - cbuf[rr0]) * dr_f;

        dsp.live_l[s] = dry * dry_g + wet_l * mix;
        dsp.live_r[s] = dry * dry_g + wet_r * mix;

        w_idx = (w_idx + 1u) & CHORUS_BUF_MASK;
        c_phase += lfo_inc;
        if (c_phase >= 1.0f)
          c_phase -= 1.0f;
      }

      dsp.chorus_write_idx = w_idx;
      dsp.chorus_lfo_phase = c_phase;
    }

    if (dsp.smooth_reverb_mix > EFFECT_OFF_THRESHOLD)
      dsp.reverb_active = true;

    if (dsp.reverb_active)
    {
      if (dsp.smooth_reverb_mix <= EFFECT_OFF_THRESHOLD && tgt.reverb_mix == 0.0f)
      {
        memset(dsp.reverb_mem, 0, dsp.reverb_total_samples * sizeof(float));
        for (uint32_t i{0u}; i < REVERB_NUM_COMBS; ++i)
        {
          dsp.comb_l[i].filter_store = 0.0f;
          dsp.comb_l[i].idx = 0u;
          dsp.comb_r[i].filter_store = 0.0f;
          dsp.comb_r[i].idx = 0u;
        }
        for (uint32_t i{0u}; i < REVERB_NUM_ALLPASS; ++i)
        {
          dsp.ap_l[i].idx = 0u;
          dsp.ap_r[i].idx = 0u;
        }
        dsp.reverb_active = false;
      }
      else
      {
        memset(dsp.rev_l, 0, sizeof(dsp.rev_l));
        memset(dsp.rev_r, 0, sizeof(dsp.rev_r));

        const float fb = REVERB_MIN_FEEDBACK + dsp.smooth_reverb_room * REVERB_FEEDBACK_SPAN;
        const float damp1 = REVERB_MIN_DAMP + dsp.smooth_reverb_damp * REVERB_DAMP_SPAN;
        const float damp2 = 1.0f - damp1;

        for (uint32_t i{0u}; i < REVERB_NUM_COMBS; ++i)
        {
          CombFilter& cl = dsp.comb_l[i];
          float* buf_l = cl.buf;
          const uint32_t len_l = cl.len;
          uint32_t idx_l = cl.idx;
          float store_l = cl.filter_store;

          for (uint32_t s{0u}; s < BLOCK_FRAMES; ++s)
          {
            const float out = buf_l[idx_l];
            store_l = out * damp2 + store_l * damp1;
            buf_l[idx_l] = flushDenormal(dsp.dry_mono[s] * REVERB_INPUT_GAIN + store_l * fb);
            dsp.rev_l[s] += out;
            if (++idx_l >= len_l)
              idx_l = 0u;
          }
          cl.idx = idx_l;
          cl.filter_store = flushDenormal(store_l);

          CombFilter& cr = dsp.comb_r[i];
          float* buf_r = cr.buf;
          const uint32_t len_r = cr.len;
          uint32_t idx_r = cr.idx;
          float store_r = cr.filter_store;

          for (uint32_t s{0u}; s < BLOCK_FRAMES; ++s)
          {
            const float out = buf_r[idx_r];
            store_r = out * damp2 + store_r * damp1;
            buf_r[idx_r] = flushDenormal(dsp.dry_mono[s] * REVERB_INPUT_GAIN + store_r * fb);
            dsp.rev_r[s] += out;
            if (++idx_r >= len_r)
              idx_r = 0u;
          }
          cr.idx = idx_r;
          cr.filter_store = flushDenormal(store_r);
        }

        for (uint32_t i{0u}; i < REVERB_NUM_ALLPASS; ++i)
        {
          AllpassFilter& al = dsp.ap_l[i];
          float* buf_l = al.buf;
          const uint32_t len_l = al.len;
          uint32_t idx_l = al.idx;

          for (uint32_t s{0u}; s < BLOCK_FRAMES; ++s)
          {
            const float in_val = dsp.rev_l[s];
            const float buf_out = buf_l[idx_l];
            dsp.rev_l[s] = buf_out - in_val;
            buf_l[idx_l] = flushDenormal(in_val + buf_out * ALLPASS_FEEDBACK);
            if (++idx_l >= len_l)
              idx_l = 0u;
          }
          al.idx = idx_l;

          AllpassFilter& ar = dsp.ap_r[i];
          float* buf_r = ar.buf;
          const uint32_t len_r = ar.len;
          uint32_t idx_r = ar.idx;

          for (uint32_t s{0u}; s < BLOCK_FRAMES; ++s)
          {
            const float in_val = dsp.rev_r[s];
            const float buf_out = buf_r[idx_r];
            dsp.rev_r[s] = buf_out - in_val;
            buf_r[idx_r] = flushDenormal(in_val + buf_out * ALLPASS_FEEDBACK);
            if (++idx_r >= len_r)
              idx_r = 0u;
          }
          ar.idx = idx_r;
        }

        const float wet = dsp.smooth_reverb_mix;
        const float dry_gain = 1.0f - wet * 0.4f;
        for (uint32_t s{0u}; s < BLOCK_FRAMES; ++s)
        {
          dsp.live_l[s] = dsp.live_l[s] * dry_gain + dsp.rev_l[s] * wet;
          dsp.live_r[s] = dsp.live_r[s] * dry_gain + dsp.rev_r[s] * wet;
        }
      }
    }

    const float master_vol = dsp.smooth_master_vol;
    const float loop_vol = dsp.smooth_loop_vol;
    const float overdub_fb = tgt.overdub_fb;

    xSemaphoreTake(_loop_mutex, portMAX_DELAY);
    if (dsp.loop_buf && !dsp.loop_write_locked)
    {
      for (uint32_t s{0u}; s < BLOCK_FRAMES; ++s)
      {
        if (static_cast<int32_t>(s) == loop_trigger_offset && dsp.pending_loop_cmd != 0u)
        {
          const uint8_t cmd_to_run = dsp.pending_loop_cmd;
          const bool mutating = (cmd_to_run == CMD_LOOP_REC_START) ||
              (cmd_to_run == CMD_LOOP_REC_STOP) || (cmd_to_run == CMD_LOOP_CLEAR);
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
            dsp.loop_buf[offset] = static_cast<int16_t>(softClipHeadroom(dsp.live_l[s]) * LOOP_HEADROOM_SCALE);
            dsp.loop_buf[offset + 1u] = static_cast<int16_t>(softClipHeadroom(dsp.live_r[s]) * LOOP_HEADROOM_SCALE);
            ++dsp.loop_len_frames;

            if (dsp.loop_len_frames >= dsp.max_loop_frames)
            {
              __applyLoopSeamFade();
              dsp.loop_pos_frame = 0u;
              dsp.looper_state = LooperState::PLAYING;
              dsp.pending_loop_cmd = 0u;
            }
          }
        }
        else if (dsp.looper_state == LooperState::PLAYING)
        {
          if (dsp.loop_len_frames > 0u)
          {
            const uint32_t offset = dsp.loop_pos_frame * 2u;
            const float loop_l = static_cast<float>(dsp.loop_buf[offset]) * INV_LOOP_HEADROOM_SCALE;
            const float loop_r = static_cast<float>(dsp.loop_buf[offset + 1u]) * INV_LOOP_HEADROOM_SCALE;
            dsp.live_l[s] += loop_l * loop_vol;
            dsp.live_r[s] += loop_r * loop_vol;

            if (++dsp.loop_pos_frame >= dsp.loop_len_frames)
              dsp.loop_pos_frame = 0u;
          }
        }
        else if (dsp.looper_state == LooperState::OVERDUBBING)
        {
          if (dsp.loop_len_frames > 0u)
          {
            const uint32_t offset = dsp.loop_pos_frame * 2u;
            const float old_l = static_cast<float>(dsp.loop_buf[offset]) * INV_LOOP_HEADROOM_SCALE;
            const float old_r = static_cast<float>(dsp.loop_buf[offset + 1u]) * INV_LOOP_HEADROOM_SCALE;

            // Під час збереження WAV овердаб не модифікує буфер, але продовжує грати без розриву звуку
            if (!dsp.loop_read_locked)
            {
              const float new_l = softClipHeadroom(old_l * overdub_fb + dsp.live_l[s]);
              const float new_r = softClipHeadroom(old_r * overdub_fb + dsp.live_r[s]);
              dsp.loop_buf[offset] = static_cast<int16_t>(new_l * LOOP_HEADROOM_SCALE);
              dsp.loop_buf[offset + 1u] = static_cast<int16_t>(new_r * LOOP_HEADROOM_SCALE);
            }

            dsp.live_l[s] += old_l * loop_vol;
            dsp.live_r[s] += old_r * loop_vol;

            if (++dsp.loop_pos_frame >= dsp.loop_len_frames)
              dsp.loop_pos_frame = 0u;
          }
        }
      }
    }

    const LooperState snap_state = dsp.looper_state;
    const uint32_t snap_len = dsp.loop_len_frames;
    const uint32_t snap_pos = dsp.loop_pos_frame;
    const bool snap_pending = (dsp.pending_loop_cmd != 0u);
    xSemaphoreGive(_loop_mutex);

    if (metro_trigger_offset >= 0 || dsp.metro_env > EFFECT_OFF_THRESHOLD)
    {
      const float metro_vol = tgt.metro_vol * METRO_GAIN;
      for (uint32_t s{0u}; s < BLOCK_FRAMES; ++s)
      {
        if (static_cast<int32_t>(s) == metro_trigger_offset)
        {
          dsp.metro_phase = 0.0f;
          dsp.metro_freq = metro_trigger_accent ? METRO_ACCENT_HZ : METRO_BEAT_HZ;
          dsp.metro_env = metro_trigger_accent ? 1.0f : 0.65f;
        }

        if (dsp.metro_env > EFFECT_OFF_THRESHOLD)
        {
          const uint32_t idx = static_cast<uint32_t>(dsp.metro_phase * SINE_LUT_SIZE_F) & (SINE_LUT_SIZE - 1u);
          const float click = dsp.sine_lut[idx] * dsp.metro_env * metro_vol;
          dsp.live_l[s] += click;
          dsp.live_r[s] += click;

          dsp.metro_phase += dsp.metro_freq * dsp.inv_sample_rate;
          if (dsp.metro_phase >= 1.0f)
            dsp.metro_phase -= 1.0f;

          dsp.metro_env *= dsp.metro_decay_mult;
        }
      }

      if (dsp.metro_env <= EFFECT_OFF_THRESHOLD)
        dsp.metro_env = 0.0f;
    }

    for (uint32_t s{0u}; s < BLOCK_FRAMES; ++s)
    {
      const uint32_t out_off = s * 2u;
      dsp.i2s_buf[out_off] = static_cast<int16_t>(fastTanh(dsp.live_l[s] * master_vol) * PCM16_MAX_F);
      dsp.i2s_buf[out_off + 1u] = static_cast<int16_t>(fastTanh(dsp.live_r[s] * master_vol) * PCM16_MAX_F);
    }

    portENTER_CRITICAL(&_state_mux);
    dsp.snap_active_voices = active_voices;
    dsp.snap_looper_state = snap_state;
    dsp.snap_loop_len_frames = snap_len;
    dsp.snap_loop_pos_frame = snap_pos;
    dsp.snap_loop_pending = snap_pending;
    dsp.snap_beat = static_cast<uint8_t>(dsp.clock_step_16th >> 2u);
    dsp.snap_seq_step = dsp.seq_step;
    portEXIT_CRITICAL(&_state_mux);

    if (_i2s_out.write(dsp.i2s_buf, BLOCK_FRAMES * 2u, false) == 0u)
      delay(1u);
  }

  void SynthGenerator::__freeResources()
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

    if (_dsp)
    {
      free(_dsp->loop_buf);
      free(_dsp->reverb_mem);
      free(_dsp->delay_buf);
      free(_dsp->chorus_buf);

      delete _dsp;
      _dsp = nullptr;
    }
  }

  bool SynthGenerator::__pushCmd(uint8_t type, uint8_t id, uint8_t midi_note, float freq_hz)
  {
    bool pushed{false};

    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
    {
      const uint8_t next_head = static_cast<uint8_t>((_dsp->cmd_head + 1u) & CMD_QUEUE_MASK);
      if (next_head != _dsp->cmd_tail)
      {
        AudioCmd& cmd = _dsp->cmd_queue[_dsp->cmd_head];
        cmd.freq_hz = freq_hz;
        cmd.type = type;
        cmd.id = id;
        cmd.midi_note = midi_note;
        _dsp->cmd_head = next_head;
        pushed = true;
      }
    }
    portEXIT_CRITICAL(&_state_mux);

    return pushed;
  }
}  // namespace pixeler

#endif  // defined(CONFIG_IDF_TARGET_ESP32S3) || defined(CONFIG_IDF_TARGET_ESP32P4)
