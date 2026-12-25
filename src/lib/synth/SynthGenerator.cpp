#include "SynthGenerator.h"

#include <cmath>
#include <cstring>
#include <iterator>

#include "bus/I2S_Out_Bus.h"
#include "lib/audio/wav/WavDecoder.h"
#include "manager/FileManager.h"

static constexpr uint32_t MIN_SAMPLE_RATE{8000u};
static constexpr uint32_t MAX_SAMPLE_RATE{48000u};
static constexpr uint32_t MAX_WAV_SAMPLE_RATE{192000u};
static constexpr uint32_t MAX_LOOP_SECONDS{120u};
static constexpr uint32_t BLOCK_FRAMES{128u};
static constexpr uint32_t SVF_SUBBLOCK_FRAMES{16u};
static constexpr uint32_t IO_CHUNK_FRAMES{512u};
static constexpr uint32_t SINE_LUT_SIZE{256u};
static constexpr uint32_t MAX_VOICES{8u};
static constexpr uint32_t DRUM_COUNT{8u};
static constexpr uint32_t MAX_HELD_KEYS{8u};
static constexpr uint32_t MAX_SEQ_STEPS{32u};
static constexpr uint32_t MAX_SEQ_STEP_NOTES{4u};
static constexpr uint32_t CMD_QUEUE_SIZE{64u};
static constexpr uint32_t CMD_QUEUE_MASK{CMD_QUEUE_SIZE - 1u};
static constexpr uint32_t CHORUS_BUF_LEN{2048u};
static constexpr uint32_t CHORUS_BUF_MASK{CHORUS_BUF_LEN - 1u};
static constexpr uint32_t REVERB_NUM_COMBS{4u};
static constexpr uint32_t REVERB_NUM_ALLPASS{2u};
static constexpr uint32_t MIN_LOOP_FRAMES{256u};
static constexpr uint32_t LOOP_FADE_FRAMES{64u};

static constexpr uint32_t AUDIO_TASK_STACK_BYTES{6144u};
static constexpr UBaseType_t AUDIO_TASK_PRIORITY{12u};
static constexpr BaseType_t AUDIO_TASK_CORE{0};
static constexpr uint32_t STOP_TIMEOUT_MS{2000u};
static constexpr uint32_t MAX_SEEK_POS{0x7FFFFFFFu};
static constexpr uint32_t TAP_TIMEOUT_MS{2000u};
static constexpr uint32_t TAP_MIN_INTERVAL_MS{180u};
static constexpr char AUDIO_TASK_NAME[]{"synth_dsp"};

static constexpr uint16_t WAV_FMT_PCM{1u};
static constexpr uint16_t WAV_FMT_IEEE_FLOAT{3u};
static constexpr uint16_t WAV_FMT_EXTENSIBLE{0xFFFEu};
static constexpr char WAV_RIFF_ID[]{"RIFF"};
static constexpr char WAV_WAVE_ID[]{"WAVE"};
static constexpr char WAV_FMT_ID[]{"fmt "};
static constexpr char WAV_DATA_ID[]{"data"};
static constexpr char FILE_READ_BINARY[]{"rb"};
static constexpr char FILE_WRITE_BINARY[]{"wb"};
static constexpr char WAV_SAVE_RECORDING_ERROR[]{"зупиніть запис перед збереженням WAV"};
static constexpr char WAV_SAVE_EMPTY_ERROR[]{"немає записаної доріжки для збереження"};

static constexpr float PI_F{3.14159265f};
static constexpr float TWO_PI_F{6.28318530f};
static constexpr float LN_1000_F{6.90775528f};
static constexpr float SINE_LUT_SIZE_F{256.0f};
static constexpr float INV_INT32_MAX_F{4.65661287e-10f};
static constexpr float MIN_FREQ_HZ{20.0f};
static constexpr float MAX_FREQ_RATIO{0.45f};
static constexpr float DEFAULT_BASE_FREQ_HZ{261.62558f};
static constexpr uint32_t SVF_G_LUT_SIZE{256u};
static constexpr float SVF_G_LUT_SIZE_F{256.0f};
static constexpr float VOICE_GAIN{0.22f};
static constexpr float MASTER_MAKEUP_GAIN{3.15f};
static constexpr float SUB_OSC_GAIN{0.48f};
static constexpr float NOISE_LAYER_GAIN{0.42f};
static constexpr float SUPERSAW_NORM_GAIN{0.46f};
static constexpr float STEAL_FADE_STEP{1.0f / 64.0f};
static constexpr float BLOCK_SMOOTH_COEFF{0.18f};
static constexpr float SUSTAIN_SMOOTH_COEFF{0.008f};
static constexpr float PARAM_DEADBAND{0.002f};
static constexpr float CENTER_DEADZONE{0.025f};
static constexpr float ADC_EDGE_DEADZONE{0.01f};
static constexpr float DENORMAL_THRESHOLD{1.0e-18f};
static constexpr float EFFECT_OFF_THRESHOLD{0.0005f};
static constexpr float ENV_SILENCE_THRESHOLD{1.0e-4f};

static constexpr float MIN_BPM{40.0f};
static constexpr float MAX_BPM{240.0f};
static constexpr float DEFAULT_BPM{120.0f};
static constexpr float MAX_SWING_AMOUNT{0.36f};
static constexpr float QUANTIZE_GRACE_SEC{0.012f};
static constexpr float QUANTIZE_TAP_HOLD_SEC{0.055f};
static constexpr float METRO_ACCENT_HZ{1200.0f};
static constexpr float METRO_BEAT_HZ{800.0f};
static constexpr float METRO_DECAY_SEC{0.022f};
static constexpr float METRO_GAIN{0.45f};
static constexpr float SEQ_ACCENT_VEL{1.25f};
static constexpr float SEQ_SLIDE_GLIDE_SEC{0.065f};

static constexpr float MIN_ATTACK_SEC{0.002f};
static constexpr float MAX_ATTACK_SEC{2.0f};
static constexpr float MIN_DECAY_SEC{0.005f};
static constexpr float MAX_DECAY_SEC{3.0f};
static constexpr float MIN_RELEASE_SEC{0.003f};
static constexpr float MAX_RELEASE_SEC{4.0f};
static constexpr float MAX_GLIDE_SEC{0.35f};

static constexpr float MIN_CUTOFF_HZ{30.0f};
static constexpr float CUTOFF_RATIO_MAX{533.3333f};
static constexpr float MAX_RESONANCE_FACTOR{1.78f};
static constexpr float FILTER_ENV_SPAN{1.35f};

static constexpr float MIN_LFO_HZ{0.1f};
static constexpr float MAX_LFO_HZ{18.0f};
static constexpr float LFO_MAX_PITCH_SEMITONES{2.0f};
static constexpr float LFO_MAX_CUTOFF_MOD{0.45f};
static constexpr float LFO_MAX_PW_MOD{0.40f};

static constexpr float CHORUS_RATE_HZ{0.65f};
static constexpr float CHORUS_BASE_SEC{0.011f};
static constexpr float CHORUS_DEPTH_SEC{0.005f};
static constexpr float MAX_CHORUS_MIX{0.70f};

static constexpr float MIN_DELAY_SEC{0.02f};
static constexpr float MAX_DELAY_SEC{0.95f};
static constexpr float MAX_DELAY_FEEDBACK{0.82f};
static constexpr float MAX_DELAY_MIX{0.80f};
static constexpr float DELAY_LP_COEFF{0.35f};
static constexpr float DELAY_TIME_SMOOTH{0.0025f};

static constexpr float REVERB_REF_SR{44100.0f};
static constexpr float SVF_STATE_LIMIT{4.0f};
static constexpr float REVERB_INPUT_GAIN{0.14f};
static constexpr float REVERB_COMB_OUT_SCALE{0.25f};
static constexpr float REVERB_MIN_FEEDBACK{0.60f};
static constexpr float REVERB_FEEDBACK_SPAN{0.30f};
static constexpr float REVERB_MIN_DAMP{0.10f};
static constexpr float REVERB_DAMP_SPAN{0.65f};
static constexpr float ALLPASS_FEEDBACK{0.5f};

static constexpr float DRUM_BUS_GAIN{0.62f};
static constexpr float DRUM_ACCENT_VEL{1.30f};
static constexpr float DRUM_CLAP_BURST_SEC{0.011f};

static constexpr float MIN_LOOP_SPEED{0.25f};
static constexpr float MAX_LOOP_SPEED{4.0f};
static constexpr float LOOP_HEADROOM_SCALE{16383.0f};
static constexpr float INV_LOOP_HEADROOM_SCALE{1.0f / 16383.0f};
static constexpr float PCM16_MAX_F{32767.0f};
static constexpr float LIMITER_THRESH{0.75f};
static constexpr float LIMITER_HEAD{0.20f};
static constexpr float INV_LIMITER_HEAD{1.0f / 0.20f};
static constexpr float LIMITER_ATTACK_SEC{0.00015f};
static constexpr float LIMITER_RELEASE_SEC{0.065f};
static constexpr float WAV_LIMIT_KNEE{0.78f};
static constexpr float WAV_LIMIT_HEAD{0.20f};
static constexpr float INV_WAV_LIMIT_HEAD{1.0f / 0.20f};
static constexpr float MAX_WAV_LOAD_GAIN{2.0f};
static constexpr float DC_BLOCKER_R{0.9985f};

static constexpr uint32_t COMB_TUNING_L[REVERB_NUM_COMBS]{1116u, 1188u, 1277u, 1356u};
static constexpr uint32_t ALLPASS_TUNING_L[REVERB_NUM_ALLPASS]{556u, 441u};
static constexpr uint32_t REVERB_STEREO_SPREAD{23u};
static constexpr uint16_t SCALE_MASKS[6]{0x0FFFu, 0x0AB5u, 0x05ADu, 0x04A9u, 0x0295u, 0x06ADu};
static constexpr float VOICE_PAN_TABLE[MAX_VOICES]{-0.65f, 0.65f, -0.30f, 0.30f, -0.90f, 0.90f, -0.15f, 0.15f};
static constexpr float DRUM_PAN_TABLE[DRUM_COUNT]{0.0f, 0.0f, -0.28f, -0.35f, 0.24f, -0.38f, 0.38f, 0.30f};
static constexpr float DRUM_DEFAULT_VOL[DRUM_COUNT]{0.95f, 0.82f, 0.58f, 0.62f, 0.72f, 0.78f, 0.75f, 0.55f};
static constexpr float DRUM_DEFAULT_DECAY[DRUM_COUNT]{0.45f, 0.40f, 0.32f, 0.48f, 0.42f, 0.45f, 0.40f, 0.35f};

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

static constexpr uint32_t NOISE_INIT_SEED{0x12345678u};
static constexpr uint8_t MIDI_NOTE_NONE{0xFFu};

static constexpr uint8_t VOICE_SRC_MANUAL{0u};
static constexpr uint8_t VOICE_SRC_SEQ{1u};
static constexpr uint8_t VOICE_SRC_ARP{2u};
static constexpr int32_t VOICE_ID_ALL{-1};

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
static constexpr uint8_t CMD_DRUM_TRIGGER{13u};
static constexpr uint8_t CMD_RESET_TRANSPORT{14u};
static constexpr uint8_t CMD_NOTE_LEVEL{15u};
static constexpr uint8_t CMD_NOTE_TIMBRE{16u};
static constexpr float STRING_DETUNE{1.003f};

struct TimbreProfile
{
  float attack;
  float decay;
  float sustain;
  float release;
  pixeler::WaveType wave;
};

static constexpr TimbreProfile TIMBRE_PROFILES[] = {
    {0.0f, 0.0f, 0.0f, 0.0f, pixeler::WaveType::SINE},
    {0.12f, 0.15f, 1.00f, 0.16f, pixeler::WaveType::SINE},
    {0.004f, 1.20f, 0.00f, 0.12f, pixeler::WaveType::TRIANGLE},
    {0.002f, 0.65f, 0.00f, 0.10f, pixeler::WaveType::SINE},
    {0.012f, 0.15f, 0.90f, 0.08f, pixeler::WaveType::SQUARE},
    {0.003f, 0.85f, 0.00f, 0.10f, pixeler::WaveType::TRIANGLE},
    {0.006f, 0.50f, 0.60f, 0.08f, pixeler::WaveType::TRIANGLE},
    {0.003f, 0.60f, 0.00f, 0.10f, pixeler::WaveType::TRIANGLE},
    {0.10f, 0.20f, 0.80f, 0.18f, pixeler::WaveType::TRIANGLE},
    {0.045f, 0.20f, 0.80f, 0.09f, pixeler::WaveType::SAW},
    {0.035f, 0.20f, 0.75f, 0.08f, pixeler::WaveType::PULSE},
    {0.03f, 0.15f, 0.80f, 0.08f, pixeler::WaveType::SINE},
    {0.008f, 0.20f, 0.80f, 0.10f, pixeler::WaveType::SQUARE},
    {0.18f, 0.25f, 0.85f, 0.28f, pixeler::WaveType::TRIANGLE},
    {0.10f, 0.80f, 0.55f, 0.30f, pixeler::WaveType::SUPERSAW},
    {0.01f, 0.70f, 0.35f, 0.12f, pixeler::WaveType::TRIANGLE},
    {0.002f, 0.45f, 0.00f, 0.08f, pixeler::WaveType::SINE},
    {0.012f, 0.55f, 0.25f, 0.25f, pixeler::WaveType::NOISE},
    {0.001f, 0.26f, 0.00f, 0.18f, pixeler::WaveType::NOISE}};
static_assert(std::size(TIMBRE_PROFILES) == static_cast<uint8_t>(pixeler::NoteTimbre::COUNT), "Missing timbre profile");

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
    const float ax = fabsf(x);
    return (2.0f * x) / (2.0f + ax);
  }

  inline float softLimitUnit(float x)
  {
    const float ax = fabsf(x);
    if (ax <= WAV_LIMIT_KNEE)
      return x;

    const float excess = (ax - WAV_LIMIT_KNEE) * INV_WAV_LIMIT_HEAD;
    const float limited = WAV_LIMIT_KNEE + WAV_LIMIT_HEAD * (excess / (1.0f + excess));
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

  inline float applyCenterDeadzone(float norm)
  {
    const float diff = norm - 0.5f;
    if (fabsf(diff) <= CENTER_DEADZONE)
      return 0.5f;

    const float sign = (diff > 0.0f) ? 1.0f : -1.0f;
    const float scaled = (fabsf(diff) - CENTER_DEADZONE) / (0.5f - CENTER_DEADZONE);
    return 0.5f + sign * 0.5f * scaled;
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

  inline float calcExpDecayMult(float time_sec, float sample_rate_f)
  {
    const float samples = time_sec * sample_rate_f;
    if (samples <= 1.0f)
      return 0.0f;

    return expf(-LN_1000_F / samples);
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

  /**
   * @brief Знаходить найближчий крок патерну для живого запису.
   *
   * @param step Поточний крок.
   * @param length Довжина патерну, більша за нуль.
   * @param sample_pos Поточна позиція в кроці.
   * @param step_length Тривалість кроку в семплах.
   * @return Індекс найближчого кроку.
   */
  inline uint8_t nearestRecordStep(uint8_t step, uint8_t length, float sample_pos, float step_length)
  {
    const float progress = (step_length > 0.0f) ? (sample_pos / step_length) : 0.0f;
    return (progress < 0.5f) ? static_cast<uint8_t>(step % length) : static_cast<uint8_t>((step + 1u) % length);
  }

  inline float sampleSineLut(const float* sine_lut, float phase)
  {
    const float pos = phase * SINE_LUT_SIZE_F;
    const uint32_t idx_raw = static_cast<uint32_t>(pos);
    const uint32_t idx = idx_raw & (SINE_LUT_SIZE - 1u);
    const float frac = pos - static_cast<float>(idx_raw);
    return sine_lut[idx] + (sine_lut[idx + 1u] - sine_lut[idx]) * frac;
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

  inline float decodeWavSample(const uint8_t* ptr, uint16_t audio_format, uint16_t bits_per_sample)
  {
    return pixeler::WavDecoder::sample(ptr, audio_format, bits_per_sample);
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

  /**
   * @brief Готує вільний або відібраний голос до нової ноти.
   *
   * @param[in,out] voice Стан голосу.
   * @param freq_hz Початкова частота в герцах.
   * @param idle Чи був голос вільним.
   */
  static inline void resetVoice(Voice& voice, float freq_hz, bool idle)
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

  /**
   * @brief Завершує утримання голосу та запускає його затухання.
   *
   * @param[in,out] voice Стан голосу.
   */
  static inline void releaseVoice(Voice& voice)
  {
    voice.gate = false;
    voice.auto_off_samples = 0u;
    if (voice.env <= ENV_SILENCE_THRESHOLD)
    {
      voice.env = 0.0f;
      voice.stage = ENV_IDLE;
    }
    else
    {
      voice.stage = ENV_RELEASE;
    }
  }

  struct DrumVoice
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
    bool pressed;
  };

  struct SeqStep
  {
    uint8_t notes[MAX_SEQ_STEP_NOTES];
    uint8_t count;
    bool accent;
    bool slide;
  };

  /**
   * @brief Очищає ноти та параметри кроку секвенсора.
   *
   * @param[out] step Крок секвенсора.
   */
  static void clearSeqStepData(SeqStep& step)
  {
    memset(step.notes, MIDI_NOTE_NONE, sizeof(step.notes));
    step.count = 0u;
    step.accent = false;
    step.slide = false;
  }

  struct DrumStep
  {
    uint8_t mask;
    uint8_t accent_mask;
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
    float value;
    uint8_t type;
    uint8_t id;
    uint8_t param;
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
    float drum_track_vol[DRUM_COUNT];
    float drum_track_tune[DRUM_COUNT];
    float drum_track_decay[DRUM_COUNT];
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
    float sine_lut[SINE_LUT_SIZE + 1u];
    float svf_g_lut[SVF_G_LUT_SIZE + 1u];
    float synth_l[BLOCK_FRAMES];
    float synth_r[BLOCK_FRAMES];
    float drum_l[BLOCK_FRAMES];
    float drum_r[BLOCK_FRAMES];
    float live_l[BLOCK_FRAMES];
    float live_r[BLOCK_FRAMES];
    float rev_l[BLOCK_FRAMES];
    float rev_r[BLOCK_FRAMES];
    int16_t i2s_buf[BLOCK_FRAMES * 2u];

    Voice voices[MAX_VOICES];
    DrumVoice drums[DRUM_COUNT];
    PendingNote pending_notes[MAX_VOICES];
    HeldKey held_keys[MAX_HELD_KEYS];
    SeqStep seq_steps[MAX_SEQ_STEPS];
    DrumStep drum_steps[MAX_SEQ_STEPS];
    AudioCmd cmd_queue[CMD_QUEUE_SIZE];
    AudioCmd local_cmds[CMD_QUEUE_SIZE];
    CombFilter comb_l[REVERB_NUM_COMBS];
    CombFilter comb_r[REVERB_NUM_COMBS];
    AllpassFilter ap_l[REVERB_NUM_ALLPASS];
    AllpassFilter ap_r[REVERB_NUM_ALLPASS];
    TargetParams target;
    TargetParams block_tgt;

    float* chorus_buf;
    float* delay_buf_l;
    float* delay_buf_r;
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
    _dsp->noise_state = NOISE_INIT_SEED;
    _dsp->prev_lfo_amp_gain = 1.0f;
    _dsp->arp_dir = 1;
    _dsp->metro_decay_mult = expf(-1.0f / (METRO_DECAY_SEC * sr_f));
    _dsp->lim_attack_coeff = 1.0f - expf(-1.0f / (LIMITER_ATTACK_SEC * sr_f));
    _dsp->lim_release_coeff = 1.0f - expf(-1.0f / (LIMITER_RELEASE_SEC * sr_f));
    for (uint32_t i = 1; i < std::size(TIMBRE_PROFILES); ++i)
    {
      _dsp->timbre_attack_inc[i] = fminf(1.0f, 1.0f / (TIMBRE_PROFILES[i].attack * sr_f));
      _dsp->timbre_decay_mult[i] = calcExpDecayMult(TIMBRE_PROFILES[i].decay, sr_f);
      _dsp->timbre_release_mult[i] = calcExpDecayMult(TIMBRE_PROFILES[i].release, sr_f);
    }

    for (uint32_t i{0u}; i < SINE_LUT_SIZE; ++i)
      _dsp->sine_lut[i] = sinf(TWO_PI_F * static_cast<float>(i) / SINE_LUT_SIZE_F);

    _dsp->sine_lut[SINE_LUT_SIZE] = 0.0f;

    for (uint32_t i{0u}; i <= SVF_G_LUT_SIZE; ++i)
    {
      const float norm = static_cast<float>(i) / SVF_G_LUT_SIZE_F;
      const float cutoff_hz = clampFloat(MIN_CUTOFF_HZ * powf(CUTOFF_RATIO_MAX, norm), MIN_FREQ_HZ, _dsp->max_freq_hz);
      _dsp->svf_g_lut[i] = tanf(PI_F * cutoff_hz * _dsp->inv_sample_rate);
    }

    for (uint32_t s{0u}; s < MAX_SEQ_STEPS; ++s)
      memset(_dsp->seq_steps[s].notes, MIDI_NOTE_NONE, sizeof(_dsp->seq_steps[s].notes));

    for (uint32_t v{0u}; v < MAX_VOICES; ++v)
    {
      _dsp->voices[v].last_cutoff = -1.0f;
      _dsp->voices[v].last_res = -1.0f;
    }

    TargetParams& t = _dsp->target;
    t.base_freq_hz = DEFAULT_BASE_FREQ_HZ;
    t.bpm = DEFAULT_BPM;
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
    for (uint32_t d{0u}; d < DRUM_COUNT; ++d)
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
    _dsp->cur_step_len = calcStepSamples(sample_rate, t.bpm, t.swing, 0u);
    _dsp->cur_delay_samples = (MIN_DELAY_SEC + (MAX_DELAY_SEC - MIN_DELAY_SEC) * t.delay_time) * sr_f;

    _dsp->chorus_buf = static_cast<float*>(malloc(CHORUS_BUF_LEN * sizeof(float)));
    if (!_dsp->chorus_buf)
    {
      log_e("SynthGenerator: не вдалося виділити буфер хорусу");
      __freeResources();
      return false;
    }
    memset(_dsp->chorus_buf, 0, CHORUS_BUF_LEN * sizeof(float));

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
    _dsp->reverb_mem = static_cast<float*>(malloc(total_rev * sizeof(float)));
    if (!_dsp->reverb_mem)
    {
      log_e("SynthGenerator: не вдалося виділити буфер реверберації");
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
    _pcm_head = _pcm_tail = _pcm_count = 0;
    _pcm32_head = _pcm32_tail = _pcm32_count = 0;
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

  void SynthGenerator::setNoteLevel(uint8_t note_id, float level)
  {
    if (!std::isfinite(level))
      return;

    __pushCmd(CMD_NOTE_LEVEL, note_id, MIDI_NOTE_NONE, clampFloat(level, 0.0f, 1.0f));
  }

  void SynthGenerator::setNoteTimbre(uint8_t note_id, NoteTimbre timbre)
  {
    if (static_cast<uint8_t>(timbre) >= static_cast<uint8_t>(NoteTimbre::COUNT))
      return;

    __pushCmd(CMD_NOTE_TIMBRE, note_id, static_cast<uint8_t>(timbre), 0.0f);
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

  uint8_t SynthGenerator::commandSlotsFree() const
  {
    portENTER_CRITICAL(&_state_mux);
    const uint8_t free_slots = _is_inited && _dsp ? (_dsp->cmd_tail - _dsp->cmd_head - 1u) & CMD_QUEUE_MASK : 0;
    portEXIT_CRITICAL(&_state_mux);
    return free_slots;
  }

  bool SynthGenerator::queuePcm8k(const int16_t* samples, uint16_t count)
  {
    portENTER_CRITICAL(&_state_mux);
    const bool available = _is_inited && _sample_rate == 32000 && count <= 640 - _pcm_count;
    if (available)
    {
      for (uint16_t i = 0; i < count; ++i)
      {
        _pcm_8k[_pcm_head] = samples[i];
        _pcm_head = (_pcm_head + 1) % 640;
      }
      _pcm_count += count;
    }
    portEXIT_CRITICAL(&_state_mux);
    return available;
  }

  void SynthGenerator::clearPcm8k()
  {
    portENTER_CRITICAL(&_state_mux);
    _pcm_head = _pcm_tail = _pcm_count = 0;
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
    portENTER_CRITICAL(&_state_mux);
    const bool available = _is_inited && _sample_rate == 32000 && count <= 1024 - _pcm32_count;
    if (available)
    {
      for (uint16_t i = 0; i < count; ++i)
      {
        _pcm_32k[_pcm32_head * 2] = samples[i * 2];
        _pcm_32k[_pcm32_head * 2 + 1] = samples[i * 2 + 1];
        _pcm32_head = (_pcm32_head + 1) % 1024;
      }
      _pcm32_count += count;
    }
    portEXIT_CRITICAL(&_state_mux);
    return available;
  }

  void SynthGenerator::clearPcm32k()
  {
    portENTER_CRITICAL(&_state_mux);
    _pcm32_head = _pcm32_tail = _pcm32_count = 0;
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
    _synth_level = clampFloat(level, 0.0f, 1.0f);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setPcmLevel(float level, bool stereo)
  {
    if (!std::isfinite(level))
      return;

    portENTER_CRITICAL(&_state_mux);
    (stereo ? _pcm32_level : _pcm8_level) = clampFloat(level, 0.0f, 1.0f);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::resetTransport()
  {
    __pushCmd(CMD_RESET_TRANSPORT, 0u, 0u, 0.0f);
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
    if (std::isnan(norm) || std::isinf(norm))
      return;

    const float shaped = applyCenterDeadzone(clampFloat(norm, 0.0f, 1.0f));
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.detune, shaped);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setPulseWidth(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.pulse_width, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setSubOscLevel(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.sub_osc_level, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setNoiseLevel(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.noise_level, norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setStereoSpread(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.stereo_spread, norm);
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

  void SynthGenerator::loadSynthPreset(uint8_t preset_idx)
  {
    portENTER_CRITICAL(&_state_mux);
    if (!_is_inited || !_dsp)
    {
      portEXIT_CRITICAL(&_state_mux);
      return;
    }

    TargetParams& t = _dsp->target;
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
    if (std::isnan(norm) || std::isinf(norm))
      return;

    const float shaped = applyCenterDeadzone(clampFloat(norm, 0.0f, 1.0f));
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.filter_env, shaped);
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

  void SynthGenerator::setBpmNorm(float norm)
  {
    if (std::isnan(norm) || std::isinf(norm))
      return;

    const float clamped = clampFloat(norm, 0.0f, 1.0f);
    setBpm(MIN_BPM + (MAX_BPM - MIN_BPM) * clamped);
  }

  float SynthGenerator::getBpm() const
  {
    portENTER_CRITICAL(&_state_mux);
    const float bpm = (_is_inited && _dsp) ? _dsp->target.bpm : DEFAULT_BPM;
    portEXIT_CRITICAL(&_state_mux);
    return bpm;
  }

  void SynthGenerator::tapTempo()
  {
    const uint32_t now_ms = millis();
    float new_bpm{0.0f};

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
        new_bpm = clampFloat(60000.0f / avg_ms, MIN_BPM, MAX_BPM);
        _dsp->target.bpm = new_bpm;
      }
    }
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

  bool SynthGenerator::setSeqStepSlide(uint8_t step, bool slide)
  {
    if (step >= MAX_SEQ_STEPS)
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
        if (st.count == 0u)
          st.slide = false;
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
      clearSeqStepData(_dsp->seq_steps[step]);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::clearSeq()
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
    {
      for (uint32_t s{0u}; s < MAX_SEQ_STEPS; ++s)
        clearSeqStepData(_dsp->seq_steps[s]);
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

  void SynthGenerator::setArpLatch(bool enabled)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.arp_latch = enabled;
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::triggerDrum(DrumType drum, float velocity)
  {
    const uint8_t idx = static_cast<uint8_t>(drum);
    if (idx >= DRUM_COUNT || std::isnan(velocity) || std::isinf(velocity))
      return;

    const float vel = clampFloat(velocity, 0.05f, 1.5f);
    __pushCmd(CMD_DRUM_TRIGGER, idx, 0u, vel);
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
    else if (clamped > MAX_SEQ_STEPS)
      clamped = MAX_SEQ_STEPS;

    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      _dsp->target.drum_len = clamped;
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setDrumVolume(float norm)
  {
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.drum_vol, norm);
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
    if (idx >= DRUM_COUNT)
      return;

    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.drum_track_vol[idx], norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setDrumTrackTune(DrumType drum, float norm)
  {
    const uint8_t idx = static_cast<uint8_t>(drum);
    if (idx >= DRUM_COUNT || std::isnan(norm) || std::isinf(norm))
      return;

    const float shaped = applyCenterDeadzone(clampFloat(norm, 0.0f, 1.0f));
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.drum_track_tune[idx], shaped);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setDrumTrackDecay(DrumType drum, float norm)
  {
    const uint8_t idx = static_cast<uint8_t>(drum);
    if (idx >= DRUM_COUNT)
      return;

    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
      updateNormParam(_dsp->target.drum_track_decay[idx], norm);
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::setDrumTrackMute(DrumType drum, bool muted)
  {
    const uint8_t idx = static_cast<uint8_t>(drum);
    if (idx >= DRUM_COUNT)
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
    if (step >= MAX_SEQ_STEPS || idx >= DRUM_COUNT)
      return false;

    const uint8_t bit = static_cast<uint8_t>(1u << idx);
    bool ok{false};

    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
    {
      DrumStep& ds = _dsp->drum_steps[step];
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
    if (step >= MAX_SEQ_STEPS || idx >= DRUM_COUNT)
      return false;

    const uint8_t bit = static_cast<uint8_t>(1u << idx);
    bool ok{false};

    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
    {
      DrumStep& ds = _dsp->drum_steps[step];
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
    if (idx >= DRUM_COUNT)
      return;

    const uint8_t inv_bit = static_cast<uint8_t>(~(1u << idx));
    portENTER_CRITICAL(&_state_mux);
    if (_is_inited && _dsp)
    {
      for (uint32_t s{0u}; s < MAX_SEQ_STEPS; ++s)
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
    if (step >= MAX_SEQ_STEPS)
      return 0u;

    portENTER_CRITICAL(&_state_mux);
    const uint8_t mask = (_is_inited && _dsp) ? _dsp->drum_steps[step].mask : 0u;
    portEXIT_CRITICAL(&_state_mux);
    return mask;
  }

  uint8_t SynthGenerator::getDrumStepAccentMask(uint8_t step) const
  {
    if (step >= MAX_SEQ_STEPS)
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

  void SynthGenerator::setLoopSpeed(float speed)
  {
    if (std::isnan(speed) || std::isinf(speed))
      return;

    const float clamped = clampFloat(speed, MIN_LOOP_SPEED, MAX_LOOP_SPEED);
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

    const float shaped = applyCenterDeadzone(clampFloat(norm, 0.0f, 1.0f));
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

  float SynthGenerator::getOutputPeakLevel() const
  {
    portENTER_CRITICAL(&_state_mux);
    const float peak = (_is_inited && _dsp) ? _dsp->snap_peak_level : 0.0f;
    portEXIT_CRITICAL(&_state_mux);
    return peak;
  }

  void SynthGenerator::__endLoopIo(SemaphoreHandle_t io_mutex)
  {
    xSemaphoreGive(io_mutex);
    portENTER_CRITICAL(&_state_mux);
    --_active_io_count;
    portEXIT_CRITICAL(&_state_mux);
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
      __endLoopIo(io_mux);
      return false;
    }

    DspState& dsp = *_dsp;
    const size_t file_size = _fs.getFileSize(path);
    FILE* file = (file_size >= sizeof(WavFileHeader)) ? _fs.openFile(path, FILE_READ_BINARY) : nullptr;
    if (!file)
    {
      log_e("SynthGenerator: WAV-файл відсутній або не відкривається (%s)", path);
      __endLoopIo(io_mux);
      return false;
    }

    WavRiffHeader riff{};
    const bool header_ok = _fs.readFromFileExact(file, &riff, sizeof(riff), 0u) &&
        (memcmp(riff.riff_id, WAV_RIFF_ID, sizeof(riff.riff_id)) == 0) &&
        (memcmp(riff.wave_id, WAV_WAVE_ID, sizeof(riff.wave_id)) == 0);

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

      if (memcmp(chunk.id, WAV_FMT_ID, sizeof(chunk.id)) == 0)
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
      else if (memcmp(chunk.id, WAV_DATA_ID, sizeof(chunk.id)) == 0)
      {
        if (chunk.size > file_size - pos)
          break;

        data_offset = pos;
        data_size = chunk.size;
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
      __endLoopIo(io_mux);
      return false;
    }

    uint8_t* raw_buf = static_cast<uint8_t*>(malloc(IO_CHUNK_FRAMES * fmt.block_align));
    float* mix_buf = static_cast<float*>(malloc(IO_CHUNK_FRAMES * 2u * sizeof(float)));
    if (!raw_buf || !mix_buf)
    {
      log_e("SynthGenerator: не вдалося виділити тимчасові буфери читання WAV");
      free(raw_buf);
      free(mix_buf);
      _fs.closeFile(file);
      __endLoopIo(io_mux);
      return false;
    }

    xSemaphoreTake(_loop_mutex, portMAX_DELAY);
    const uint32_t saved_len = dsp.loop_len_frames;
    const uint32_t saved_pos = dsp.loop_pos_frame;
    const float saved_frac = dsp.loop_pos_frac;
    const LooperState saved_state = dsp.looper_state;
    const uint8_t saved_pending = dsp.pending_loop_cmd;
    dsp.loop_write_locked = true;
    portENTER_CRITICAL(&_state_mux);
    dsp.snap_loop_io_busy = true;
    portEXIT_CRITICAL(&_state_mux);
    xSemaphoreGive(_loop_mutex);

    const uint32_t backup_bytes = saved_len * 2u * sizeof(int16_t);
    int16_t* loop_backup = backup_bytes ? static_cast<int16_t*>(malloc(backup_bytes)) : nullptr;
    if (backup_bytes && !loop_backup)
    {
      log_e("SynthGenerator: не вдалося виділити резервний буфер лупера");
      xSemaphoreTake(_loop_mutex, portMAX_DELAY);
      dsp.loop_write_locked = false;
      portENTER_CRITICAL(&_state_mux);
      dsp.snap_loop_io_busy = false;
      portEXIT_CRITICAL(&_state_mux);
      xSemaphoreGive(_loop_mutex);
      free(raw_buf);
      free(mix_buf);
      _fs.closeFile(file);
      __endLoopIo(io_mux);
      return false;
    }

    if (backup_bytes)
      memcpy(loop_backup, dsp.loop_buf, backup_bytes);

    xSemaphoreTake(_loop_mutex, portMAX_DELAY);
    dsp.pending_loop_cmd = 0u;
    if (dsp.looper_state == LooperState::RECORDING)
      __finishLoopRecording(LooperState::PLAYING);

    const bool do_overlay = overlay && (dsp.loop_len_frames >= MIN_LOOP_FRAMES);
    const uint32_t existing_len = do_overlay ? dsp.loop_len_frames : 0u;
    if (!do_overlay)
    {
      dsp.looper_state = LooperState::STOPPED;
      dsp.loop_len_frames = 0u;
      dsp.loop_pos_frame = 0u;
      dsp.loop_pos_frac = 0.0f;
    }

    portENTER_CRITICAL(&_state_mux);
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

    const bool result = !io_error && (do_overlay ? dst_frame > 0u : dst_frame >= MIN_LOOP_FRAMES);
    if (!result && backup_bytes)
      memcpy(dsp.loop_buf, loop_backup, backup_bytes);

    free(loop_backup);
    xSemaphoreTake(_loop_mutex, portMAX_DELAY);
    if (result)
    {
      if (do_overlay)
      {
        if (dst_frame > existing_len)
          dsp.loop_len_frames = dst_frame;

        __applyLoopSeamFade();

        if (auto_play && dsp.looper_state == LooperState::STOPPED)
          dsp.looper_state = LooperState::PLAYING;
      }
      else
      {
        dsp.loop_len_frames = dst_frame;
        dsp.loop_pos_frame = 0u;
        dsp.loop_pos_frac = 0.0f;
        portENTER_CRITICAL(&_state_mux);
        dsp.loop_base_bpm = dsp.target.bpm;
        portEXIT_CRITICAL(&_state_mux);
        __applyLoopSeamFade();
        dsp.looper_state = auto_play ? LooperState::PLAYING : LooperState::STOPPED;
      }
    }
    else
    {
      dsp.loop_len_frames = saved_len;
      dsp.loop_pos_frame = saved_pos;
      dsp.loop_pos_frac = saved_frac;
      dsp.looper_state = saved_state;
      dsp.pending_loop_cmd = saved_pending;
    }

    dsp.loop_write_locked = false;
    portENTER_CRITICAL(&_state_mux);
    dsp.snap_looper_state = dsp.looper_state;
    dsp.snap_loop_len_frames = dsp.loop_len_frames;
    dsp.snap_loop_pos_frame = dsp.loop_pos_frame;
    dsp.snap_loop_pending = dsp.pending_loop_cmd != 0u;
    dsp.snap_loop_io_busy = false;
    portEXIT_CRITICAL(&_state_mux);
    xSemaphoreGive(_loop_mutex);

    __endLoopIo(io_mux);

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
      __endLoopIo(io_mux);
      return false;
    }

    DspState& dsp = *_dsp;
    xSemaphoreTake(_loop_mutex, portMAX_DELAY);
    if (dsp.looper_state == LooperState::RECORDING || dsp.loop_len_frames < MIN_LOOP_FRAMES)
    {
      const bool is_rec = (dsp.looper_state == LooperState::RECORDING);
      xSemaphoreGive(_loop_mutex);
      __endLoopIo(io_mux);
      log_e("SynthGenerator: %s", is_rec ? WAV_SAVE_RECORDING_ERROR : WAV_SAVE_EMPTY_ERROR);
      return false;
    }

    const uint32_t save_frames = dsp.loop_len_frames;
    dsp.loop_read_locked = true;
    portENTER_CRITICAL(&_state_mux);
    dsp.snap_loop_io_busy = true;
    portEXIT_CRITICAL(&_state_mux);
    xSemaphoreGive(_loop_mutex);

    int16_t* io_buf = static_cast<int16_t*>(malloc(IO_CHUNK_FRAMES * 2u * sizeof(int16_t)));
    bool ok{false};

    if (io_buf)
    {
      FILE* file = _fs.openFile(path, FILE_WRITE_BINARY);
      if (file)
      {
        const uint32_t data_bytes = save_frames * 2u * sizeof(int16_t);
        WavFileHeader hdr{};
        memcpy(hdr.riff_id, WAV_RIFF_ID, sizeof(hdr.riff_id));
        hdr.riff_size = 36u + data_bytes;
        memcpy(hdr.wave_id, WAV_WAVE_ID, sizeof(hdr.wave_id));
        memcpy(hdr.fmt_id, WAV_FMT_ID, sizeof(hdr.fmt_id));
        hdr.fmt_size = 16u;
        hdr.audio_format = WAV_FMT_PCM;
        hdr.num_channels = 2u;
        hdr.sample_rate = _sample_rate;
        hdr.block_align = 4u;
        hdr.byte_rate = _sample_rate * hdr.block_align;
        hdr.bits_per_sample = 16u;
        memcpy(hdr.data_id, WAV_DATA_ID, sizeof(hdr.data_id));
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

    __endLoopIo(io_mux);

    if (!ok)
      log_e("SynthGenerator: не вдалося зберегти WAV-файл (%s)", path);

    return ok;
  }

  void SynthGenerator::__triggerVoice(uint8_t src, uint8_t id, float freq_hz, float vel, uint32_t auto_off_samples, bool use_base_freq, bool slide)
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
        v.timbre = NoteTimbre::GLOBAL;
        const bool legato = v.gate;
        v.id = id;
        v.target_freq_hz = freq_hz;
        v.vel = vel;
        v.auto_off_samples = auto_off_samples;
        if (!legato)
          v.stage = ENV_ATTACK;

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

      Voice& v = dsp.voices[target_idx];
      v.timbre = NoteTimbre::GLOBAL;
      const bool is_idle = (v.stage == ENV_IDLE);
      v.id = id;
      v.src = VOICE_SRC_MANUAL;
      v.target_freq_hz = freq_hz;
      resetVoice(v, freq_hz, is_idle);
      v.vel = vel;
      v.auto_off_samples = auto_off_samples;
      v.stage = ENV_ATTACK;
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

    for (uint32_t v{0u}; v < MAX_VOICES; ++v)
    {
      const Voice& voice = dsp.voices[v];
      if (voice.gate && voice.src == src && voice.id == id)
        return;

      if (slide && src == VOICE_SRC_SEQ && voice.src == VOICE_SRC_SEQ && voice.stage != ENV_IDLE && slide_src_idx < 0)
        slide_src_idx = static_cast<int32_t>(v);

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

    if (slide && slide_src_idx >= 0)
    {
      Voice& v = dsp.voices[slide_src_idx];
      v.timbre = NoteTimbre::GLOBAL;
      v.id = id;
      v.target_freq_hz = freq_hz;
      v.vel = vel;
      v.auto_off_samples = auto_off_samples;
      v.gate = true;
      v.slide = true;
      v.stage = (v.stage == ENV_RELEASE) ? ENV_ATTACK : v.stage;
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

    Voice& v = dsp.voices[target_idx];
    v.timbre = NoteTimbre::GLOBAL;
    const bool is_retrigger = (v.stage != ENV_IDLE);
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
      resetVoice(v, freq_hz, !is_retrigger);
    }

    v.vel = vel;
    v.auto_off_samples = auto_off_samples;
    v.stage = ENV_ATTACK;
    v.gate = true;
    v.use_base_freq = use_base_freq;
    v.slide = slide;
    v.age = ++dsp.voice_age_counter;
  }

  void SynthGenerator::__releaseVoice(uint8_t src, int32_t id)
  {
    DspState& dsp = *_dsp;
    for (uint32_t v{0u}; v < MAX_VOICES; ++v)
    {
      Voice& voice = dsp.voices[v];
      if (!voice.gate || voice.src != src)
        continue;

      if (id != VOICE_ID_ALL && voice.id != id)
        continue;

      releaseVoice(voice);
    }
  }

  void SynthGenerator::__triggerDrum(uint8_t drum_idx, float vel)
  {
    if (drum_idx >= DRUM_COUNT)
      return;

    DspState& dsp = *_dsp;
    const TargetParams& tgt = dsp.block_tgt;
    const float sr_f = static_cast<float>(_sample_rate);
    const float track_vol = tgt.drum_track_vol[drum_idx];
    if (track_vol <= EFFECT_OFF_THRESHOLD)
      return;

    // Закритий хет миттєво приглушує відкритий (Hi-Hat Choke)
    if (drum_idx == static_cast<uint8_t>(DrumType::CLOSED_HAT))
    {
      DrumVoice& oh = dsp.drums[static_cast<uint8_t>(DrumType::OPEN_HAT)];
      if (oh.active)
        oh.decay_mult = calcExpDecayMult(0.004f, sr_f);
    }

    DrumVoice& dv = dsp.drums[drum_idx];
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
    dv.vel = clampFloat(vel, 0.05f, 1.5f) * track_vol;
    dv.tune_mult = tune_mult;
    dv.clap_timer = 0.0f;
    dv.clap_bursts = 0u;
    dv.active = true;

    const DrumType type = static_cast<DrumType>(drum_idx);
    if (type == DrumType::KICK)
    {
      const float decay_sec = 0.08f + 0.52f * (decay_norm * decay_norm);
      dv.decay_mult = calcExpDecayMult(decay_sec, sr_f);
      dv.pitch_decay_mult = calcExpDecayMult(0.032f, sr_f);
    }
    else if (type == DrumType::SNARE)
    {
      const float decay_sec = 0.06f + 0.34f * (decay_norm * decay_norm);
      dv.decay_mult = calcExpDecayMult(decay_sec, sr_f);
      dv.pitch_decay_mult = calcExpDecayMult(0.045f, sr_f);
    }
    else if (type == DrumType::CLOSED_HAT)
    {
      const float decay_sec = 0.020f + 0.095f * (decay_norm * decay_norm);
      dv.decay_mult = calcExpDecayMult(decay_sec, sr_f);
      dv.pitch_decay_mult = 0.0f;
    }
    else if (type == DrumType::OPEN_HAT)
    {
      const float decay_sec = 0.14f + 0.56f * (decay_norm * decay_norm);
      dv.decay_mult = calcExpDecayMult(decay_sec, sr_f);
      dv.pitch_decay_mult = 0.0f;
    }
    else if (type == DrumType::CLAP)
    {
      const float decay_sec = 0.09f + 0.34f * (decay_norm * decay_norm);
      dv.decay_mult = calcExpDecayMult(decay_sec, sr_f);
      dv.pitch_decay_mult = calcExpDecayMult(0.015f, sr_f);
      dv.clap_timer = DRUM_CLAP_BURST_SEC * sr_f;
      dv.clap_bursts = 3u;
    }
    else if (type == DrumType::TOM_LOW)
    {
      const float decay_sec = 0.10f + 0.48f * (decay_norm * decay_norm);
      dv.decay_mult = calcExpDecayMult(decay_sec, sr_f);
      dv.pitch_decay_mult = calcExpDecayMult(0.045f, sr_f);
    }
    else if (type == DrumType::TOM_HIGH)
    {
      const float decay_sec = 0.08f + 0.38f * (decay_norm * decay_norm);
      dv.decay_mult = calcExpDecayMult(decay_sec, sr_f);
      dv.pitch_decay_mult = calcExpDecayMult(0.038f, sr_f);
    }
    else
    {
      const float decay_sec = 0.07f + 0.35f * (decay_norm * decay_norm);
      dv.decay_mult = calcExpDecayMult(decay_sec, sr_f);
      dv.pitch_decay_mult = calcExpDecayMult(0.018f, sr_f);
    }
  }

  void SynthGenerator::__renderDrums(float* out_l, float* out_r, uint32_t frames)
  {
    DspState& dsp = *_dsp;
    memset(out_l, 0, frames * sizeof(float));
    memset(out_r, 0, frames * sizeof(float));

    const float level = dsp.smooth_drum_vol * DRUM_BUS_GAIN;
    const float drum_gain = (level <= EFFECT_OFF_THRESHOLD) ? 0.0f : level;
    if (drum_gain == 0.0f)
    {
      bool active{false};
      for (uint32_t d{0u}; d < DRUM_COUNT; ++d)
        active |= dsp.drums[d].active;

      if (!active)
        return;
    }

    const float sr_f = static_cast<float>(_sample_rate);
    const float inv_sr = dsp.inv_sample_rate;
    const float click_decay = calcExpDecayMult(0.006f, sr_f);
    const float clap_burst_samples = DRUM_CLAP_BURST_SEC * sr_f;

    for (uint32_t d{0u}; d < DRUM_COUNT; ++d)
    {
      DrumVoice& dv = dsp.drums[d];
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

      for (uint32_t s{0u}; s < frames; ++s)
      {
        float sample{0.0f};

        if (type == DrumType::KICK)
        {
          const float freq = clampFloat((46.0f + 135.0f * pitch_env * pitch_env) * tune, MIN_FREQ_HZ, dsp.max_freq_hz);
          const float body = sampleSineLut(dsp.sine_lut, phase);
          const float click = sampleSineLut(dsp.sine_lut, phase2) * click_env * 0.28f;
          sample = fastTanh((body * env + click) * 1.45f);

          phase += freq * inv_sr;
          if (phase >= 1.0f)
            phase -= 1.0f;

          phase2 += 1400.0f * inv_sr;
          if (phase2 >= 1.0f)
            phase2 -= 1.0f;

          pitch_env *= p_decay_m;
          click_env *= click_decay;
        }
        else if (type == DrumType::SNARE)
        {
          const float body_freq = clampFloat((175.0f + 95.0f * pitch_env) * tune, MIN_FREQ_HZ, dsp.max_freq_hz);
          const float body = sampleSineLut(dsp.sine_lut, phase) * pitch_env * 0.65f;
          const float noise = static_cast<float>(static_cast<int32_t>(nextXorshift(dsp.noise_state))) * INV_INT32_MAX_F;
          hp_state = 0.78f * (hp_state + noise - hp_prev_in);
          hp_prev_in = noise;
          sample = fastTanh((body + hp_state * 0.95f) * env * 1.25f);

          phase += body_freq * inv_sr;
          if (phase >= 1.0f)
            phase -= 1.0f;

          pitch_env *= p_decay_m;
        }
        else if (type == DrumType::CLOSED_HAT || type == DrumType::OPEN_HAT)
        {
          const float noise = static_cast<float>(static_cast<int32_t>(nextXorshift(dsp.noise_state))) * INV_INT32_MAX_F;
          const float sq1 = (phase < 0.5f) ? 1.0f : -1.0f;
          const float sq2 = (phase2 < 0.5f) ? 1.0f : -1.0f;
          const float metal = (sq1 * sq2) * 0.35f + noise * 0.65f;
          hp_state = 0.86f * (hp_state + metal - hp_prev_in);
          hp_prev_in = metal;
          sample = hp_state * env * 0.80f;

          phase += clampFloat(3150.0f * tune, 500.0f, dsp.max_freq_hz) * inv_sr;
          if (phase >= 1.0f)
            phase -= 1.0f;

          phase2 += clampFloat(4680.0f * tune, 700.0f, dsp.max_freq_hz) * inv_sr;
          if (phase2 >= 1.0f)
            phase2 -= 1.0f;
        }
        else if (type == DrumType::CLAP)
        {
          const float noise = static_cast<float>(static_cast<int32_t>(nextXorshift(dsp.noise_state))) * INV_INT32_MAX_F;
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
          sample = fastTanh(lp_state * burst_env * 1.6f) * 0.85f;
          pitch_env *= p_decay_m;
        }
        else if (type == DrumType::TOM_LOW || type == DrumType::TOM_HIGH)
        {
          const float base_hz = (type == DrumType::TOM_LOW) ? 74.0f : 128.0f;
          const float sweep_hz = (type == DrumType::TOM_LOW) ? 62.0f : 96.0f;
          const float freq = clampFloat((base_hz + sweep_hz * pitch_env) * tune, MIN_FREQ_HZ, dsp.max_freq_hz);
          const float body = sampleSineLut(dsp.sine_lut, phase);
          const float click = sampleSineLut(dsp.sine_lut, phase2) * click_env * 0.16f;
          sample = fastTanh((body + click) * env * 1.15f);

          phase += freq * inv_sr;
          if (phase >= 1.0f)
            phase -= 1.0f;

          phase2 += 1100.0f * inv_sr;
          if (phase2 >= 1.0f)
            phase2 -= 1.0f;

          pitch_env *= p_decay_m;
          click_env *= click_decay;
        }
        else
        {
          const float sq1 = (phase < 0.5f) ? 1.0f : -1.0f;
          const float sq2 = (phase2 < 0.5f) ? 1.0f : -1.0f;
          const float raw = (sq1 + sq2) * 0.5f;
          hp_state = 0.65f * (hp_state + raw - hp_prev_in);
          hp_prev_in = raw;
          lp_state += (hp_state - lp_state) * 0.32f;
          const float shaped_env = env * 0.72f + pitch_env * 0.28f;
          sample = lp_state * shaped_env * 0.85f;

          phase += clampFloat(540.0f * tune, MIN_FREQ_HZ, dsp.max_freq_hz) * inv_sr;
          if (phase >= 1.0f)
            phase -= 1.0f;

          phase2 += clampFloat(800.0f * tune, MIN_FREQ_HZ, dsp.max_freq_hz) * inv_sr;
          if (phase2 >= 1.0f)
            phase2 -= 1.0f;

          pitch_env *= p_decay_m;
        }

        out_l[s] += sample * gain_l;
        out_r[s] += sample * gain_r;

        if (clap_bursts == 0u)
          env *= decay_m;

        if (env <= ENV_SILENCE_THRESHOLD && clap_bursts == 0u)
        {
          env = 0.0f;
          dv.active = false;
          break;
        }
      }

      dv.phase = phase;
      dv.phase2 = phase2;
      dv.env = env;
      dv.pitch_env = flushDenormal(pitch_env);
      dv.click_env = flushDenormal(click_env);
      dv.hp_state = flushDenormal(hp_state);
      dv.hp_prev_in = flushDenormal(hp_prev_in);
      dv.lp_state = flushDenormal(lp_state);
      dv.clap_timer = clap_timer;
      dv.clap_bursts = clap_bursts;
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
      dsp.loop_pos_frac = 0.0f;
      dsp.loop_base_bpm = dsp.block_tgt.bpm;
      dsp.looper_state = LooperState::RECORDING;
    }
    else if (cmd_type == CMD_LOOP_REC_STOP)
    {
      if (dsp.looper_state == LooperState::RECORDING)
        __finishLoopRecording(LooperState::PLAYING);
    }
    else if (cmd_type == CMD_LOOP_OVERDUB_START)
    {
      if (dsp.looper_state == LooperState::RECORDING)
        __finishLoopRecording(LooperState::OVERDUBBING);
      else if (dsp.loop_len_frames >= MIN_LOOP_FRAMES)
      {
        dsp.loop_pos_frac = 0.0f;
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
        __finishLoopRecording(LooperState::PLAYING);
      else if (dsp.loop_len_frames >= MIN_LOOP_FRAMES)
      {
        dsp.looper_state = LooperState::PLAYING;
      }
    }
    else if (cmd_type == CMD_LOOP_STOP)
    {
      if (dsp.looper_state == LooperState::RECORDING)
        __finishLoopRecording(LooperState::STOPPED);
      else if (dsp.loop_len_frames >= MIN_LOOP_FRAMES)
      {
        dsp.loop_pos_frame = 0u;
        dsp.loop_pos_frac = 0.0f;
        dsp.looper_state = LooperState::STOPPED;
      }
    }
    else if (cmd_type == CMD_LOOP_CLEAR)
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
    if (dsp.loop_len_frames >= MIN_LOOP_FRAMES)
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

  void SynthGenerator::__clearHeldNotes()
  {
    DspState& dsp = *_dsp;
    dsp.held_key_count = 0u;
    dsp.physical_key_count = 0u;
    for (uint32_t p{0u}; p < MAX_VOICES; ++p)
      dsp.pending_notes[p].active = false;
  }

  void SynthGenerator::__clearReverb()
  {
    DspState& dsp = *_dsp;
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

  void SynthGenerator::__stopSound()
  {
    DspState& dsp = *_dsp;
    __clearHeldNotes();

    for (uint32_t v{0u}; v < MAX_VOICES; ++v)
    {
      dsp.voices[v].stage = ENV_IDLE;
      dsp.voices[v].env = 0.0f;
      dsp.voices[v].gate = false;
      dsp.voices[v].auto_off_samples = 0u;
      dsp.voices[v].svf_ic1eq = 0.0f;
      dsp.voices[v].svf_ic2eq = 0.0f;
      dsp.voices[v].prev_sample = 0.0f;
      dsp.voices[v].steal_fade = 0.0f;
    }

    for (uint32_t d{0u}; d < DRUM_COUNT; ++d)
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
    memset(dsp.chorus_buf, 0, CHORUS_BUF_LEN * sizeof(float));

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

  void SynthGenerator::__resetTransport()
  {
    DspState& dsp = *_dsp;
    const TargetParams& tgt = dsp.block_tgt;
    dsp.clock_step_16th = 15u;
    dsp.seq_step = (tgt.seq_len > 0u) ? static_cast<uint8_t>(tgt.seq_len - 1u) : 0u;
    dsp.drum_step = (tgt.drum_len > 0u) ? static_cast<uint8_t>(tgt.drum_len - 1u) : 0u;
    dsp.arp_index = 0;
    dsp.arp_dir = 1;
    dsp.cur_step_len = calcStepSamples(_sample_rate, tgt.bpm, tgt.swing, 15u);
    dsp.step_sample_pos = dsp.cur_step_len;

    xSemaphoreTake(_loop_mutex, portMAX_DELAY);
    if (dsp.loop_buf && !dsp.loop_write_locked && dsp.looper_state != LooperState::RECORDING)
    {
      dsp.loop_pos_frame = (tgt.loop_reverse && dsp.loop_len_frames > 0u) ? (dsp.loop_len_frames - 1u) : 0u;
      dsp.loop_pos_frac = 0.0f;
    }
    xSemaphoreGive(_loop_mutex);
  }

  void SynthGenerator::__processLoopCommand(uint8_t cmd_type)
  {
    DspState& dsp = *_dsp;
    xSemaphoreTake(_loop_mutex, portMAX_DELAY);
    const bool mutating = (cmd_type == CMD_LOOP_REC_START) ||
        (cmd_type == CMD_LOOP_REC_STOP) || (cmd_type == CMD_LOOP_CLEAR);

    if (dsp.loop_buf && !dsp.loop_write_locked && (!dsp.loop_read_locked || !mutating))
    {
      const bool quantizable = (dsp.block_tgt.loop_quantize != QuantizeGrid::OFF) &&
          (cmd_type != CMD_LOOP_STOP) && (cmd_type != CMD_LOOP_CLEAR);

      if (quantizable)
      {
        if (cmd_type == CMD_LOOP_REC_STOP && dsp.pending_loop_cmd == CMD_LOOP_REC_START)
          dsp.pending_loop_cmd = 0u;
        else if (cmd_type == CMD_LOOP_OVERDUB_STOP && dsp.pending_loop_cmd == CMD_LOOP_OVERDUB_START)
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
    const float grace_samples = QUANTIZE_GRACE_SEC * sr_f;

    for (uint8_t c{0u}; c < cmd_count; ++c)
    {
      const AudioCmd& cmd = dsp.local_cmds[c];

      if (cmd.type == CMD_NOTE_ON || cmd.type == CMD_NOTE_ON_BASE)
      {
        const bool is_base = (cmd.type == CMD_NOTE_ON_BASE);
        const float note_freq = is_base ? tgt.base_freq_hz : cmd.value;
        const uint8_t rec_midi = (cmd.param <= 127u) ? cmd.param : freqToMidi(note_freq);

        if (tgt.seq_enabled && tgt.seq_record && tgt.seq_len > 0u)
        {
          const uint8_t rec_step = nearestRecordStep(dsp.seq_step, tgt.seq_len, dsp.step_sample_pos, dsp.cur_step_len);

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
            dsp.held_keys[pos].pressed = true;
            ++dsp.held_key_count;
            ++dsp.physical_key_count;
          }
          continue;
        }

        const bool on_beat_grace = (tgt.note_quantize == QuantizeGrid::OFF) ||
            (matchesGrid(dsp.clock_step_16th, tgt.note_quantize) && dsp.step_sample_pos <= grace_samples);

        if (on_beat_grace)
        {
          __triggerVoice(VOICE_SRC_MANUAL, cmd.id, note_freq, 1.0f, 0u, is_base, false);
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
      else if (cmd.type == CMD_NOTE_LEVEL)
      {
        for (uint32_t v = 0; v < MAX_VOICES; ++v)
          if (dsp.voices[v].src == VOICE_SRC_MANUAL && dsp.voices[v].id == cmd.id && dsp.voices[v].stage != ENV_IDLE)
            dsp.voices[v].vel = cmd.value;
      }
      else if (cmd.type == CMD_NOTE_TIMBRE)
      {
        for (uint32_t v = 0; v < MAX_VOICES; ++v)
          if (dsp.voices[v].src == VOICE_SRC_MANUAL && dsp.voices[v].id == cmd.id && dsp.voices[v].stage != ENV_IDLE)
            dsp.voices[v].timbre = static_cast<NoteTimbre>(cmd.param);
      }
      else if (cmd.type == CMD_NOTE_OFF)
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
            __releaseVoice(VOICE_SRC_ARP, VOICE_ID_ALL);
        }

        for (uint32_t p{0u}; p < MAX_VOICES; ++p)
        {
          if (dsp.pending_notes[p].active && dsp.pending_notes[p].id == cmd.id)
            dsp.pending_notes[p].released_early = true;
        }

        __releaseVoice(VOICE_SRC_MANUAL, cmd.id);
      }
      else if (cmd.type == CMD_DRUM_TRIGGER)
      {
        const uint8_t drum_idx = cmd.id;
        if (drum_idx < DRUM_COUNT)
        {
          __triggerDrum(drum_idx, cmd.value);

          if (tgt.drum_enabled && tgt.drum_record && tgt.drum_len > 0u)
          {
            const uint8_t rec_step = nearestRecordStep(dsp.drum_step, tgt.drum_len, dsp.step_sample_pos, dsp.cur_step_len);
            const uint8_t bit = static_cast<uint8_t>(1u << drum_idx);

            portENTER_CRITICAL(&_state_mux);
            dsp.drum_steps[rec_step].mask |= bit;
            if (cmd.value >= 1.15f)
              dsp.drum_steps[rec_step].accent_mask |= bit;
            portEXIT_CRITICAL(&_state_mux);
          }
        }
      }
      else if (cmd.type == CMD_ALL_NOTES_OFF)
      {
        __clearHeldNotes();

        __releaseVoice(VOICE_SRC_MANUAL, VOICE_ID_ALL);
        __releaseVoice(VOICE_SRC_SEQ, VOICE_ID_ALL);
        __releaseVoice(VOICE_SRC_ARP, VOICE_ID_ALL);
      }
      else if (cmd.type == CMD_STOP_ALL_SOUND)
      {
        __stopSound();
      }
      else if (cmd.type == CMD_RESET_TRANSPORT)
      {
        __resetTransport();
      }
      else if (cmd.type >= CMD_LOOP_REC_START && cmd.type <= CMD_LOOP_CLEAR)
      {
        __processLoopCommand(cmd.type);
      }
    }
  }

  void SynthGenerator::__triggerPendingNotes()
  {
    DspState& dsp = *_dsp;
    const uint32_t tap_hold = static_cast<uint32_t>(QUANTIZE_TAP_HOLD_SEC * static_cast<float>(_sample_rate));
    for (uint32_t p{0u}; p < MAX_VOICES; ++p)
    {
      PendingNote& pn = dsp.pending_notes[p];
      if (!pn.active)
        continue;

      const float freq_hz = pn.use_base_freq ? dsp.block_tgt.base_freq_hz : pn.freq_hz;
      __triggerVoice(VOICE_SRC_MANUAL, pn.id, freq_hz, 1.0f, pn.released_early ? tap_hold : 0u, pn.use_base_freq, false);
      pn.active = false;
    }
  }

  void SynthGenerator::__smoothParameters()
  {
    DspState& dsp = *_dsp;
    const TargetParams& tgt = dsp.block_tgt;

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

    if (tgt.chorus_mix == 0.0f && dsp.smooth_chorus_mix < EFFECT_OFF_THRESHOLD)
      dsp.smooth_chorus_mix = 0.0f;
    if (tgt.delay_mix == 0.0f && dsp.smooth_delay_mix < EFFECT_OFF_THRESHOLD)
      dsp.smooth_delay_mix = 0.0f;
    if (tgt.reverb_mix == 0.0f && dsp.smooth_reverb_mix < EFFECT_OFF_THRESHOLD)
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

    const TargetParams& tgt = dsp.block_tgt;
    const float sr_f = static_cast<float>(_sample_rate);

    if (tgt.arp_mode != dsp.prev_arp_mode)
    {
      if (tgt.arp_mode == ArpMode::OFF)
      {
        dsp.held_key_count = 0u;
        dsp.physical_key_count = 0u;
        __releaseVoice(VOICE_SRC_ARP, VOICE_ID_ALL);
      }
      dsp.arp_index = 0;
      dsp.arp_dir = 1;
      dsp.prev_arp_mode = tgt.arp_mode;
    }

    if (!tgt.arp_latch && dsp.physical_key_count == 0u && dsp.held_key_count > 0u)
    {
      dsp.held_key_count = 0u;
      __releaseVoice(VOICE_SRC_ARP, VOICE_ID_ALL);
    }

    if (tgt.seq_enabled != dsp.prev_seq_enabled)
    {
      if (!tgt.seq_enabled)
        __releaseVoice(VOICE_SRC_SEQ, VOICE_ID_ALL);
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

    for (uint32_t v{0u}; v < MAX_VOICES; ++v)
    {
      Voice& voice = dsp.voices[v];
      if (!voice.gate || voice.auto_off_samples == 0u)
        continue;

      if (voice.auto_off_samples <= BLOCK_FRAMES)
      {
        releaseVoice(voice);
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
        __triggerPendingNotes();

      const float gate_ratio = 0.10f + 0.85f * tgt.seq_gate;

      if (tgt.seq_enabled && tgt.seq_len > 0u)
      {
        dsp.seq_step = static_cast<uint8_t>((dsp.seq_step + 1u) % tgt.seq_len);

        portENTER_CRITICAL(&_state_mux);
        const SeqStep st = dsp.seq_steps[dsp.seq_step];
        portEXIT_CRITICAL(&_state_mux);

        if (st.count > 0u)
        {
          if (!st.slide)
            __releaseVoice(VOICE_SRC_SEQ, VOICE_ID_ALL);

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

              const uint8_t snapped = snapMidiToScale(static_cast<uint8_t>(transposed), tgt.scale_type, tgt.scale_root);
              const float f = clampFloat(midiToFreq(snapped), MIN_FREQ_HZ, dsp.max_freq_hz);
              __triggerVoice(VOICE_SRC_SEQ, raw_note, f, vel, (gate_samples > BLOCK_FRAMES) ? gate_samples : BLOCK_FRAMES, false, st.slide && (i == 0u));
            }
          }
        }
      }

      if (tgt.drum_enabled && tgt.drum_len > 0u)
      {
        dsp.drum_step = static_cast<uint8_t>((dsp.drum_step + 1u) % tgt.drum_len);

        portENTER_CRITICAL(&_state_mux);
        const DrumStep ds = dsp.drum_steps[dsp.drum_step];
        portEXIT_CRITICAL(&_state_mux);

        const uint8_t active_mask = static_cast<uint8_t>(ds.mask & ~tgt.drum_mute_mask);
        if (active_mask != 0u)
        {
          for (uint8_t d{0u}; d < DRUM_COUNT; ++d)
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
          __releaseVoice(VOICE_SRC_ARP, VOICE_ID_ALL);
          __triggerVoice(VOICE_SRC_ARP, 0u, arp_freq, 1.0f, (arp_gate > BLOCK_FRAMES) ? arp_gate : BLOCK_FRAMES, false, false);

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

    __smoothParameters();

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
        lfo_val = sampleSineLut(dsp.sine_lut, dsp.lfo_phase);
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
        for (uint32_t v{0u}; v < MAX_VOICES; ++v)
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
      pw = clampFloat(pw + lfo_val * LFO_MAX_PW_MOD, 0.05f, 0.95f);

    const float pw_dc_offset = 2.0f * pw - 1.0f;
    const float ss_detune = 0.004f + 0.024f * dsp.smooth_pulse_width;
    const float sub_gain = dsp.smooth_sub_level * SUB_OSC_GAIN;
    const float noise_gain = dsp.smooth_noise_level * NOISE_LAYER_GAIN;
    const float glide_sec = dsp.smooth_glide * dsp.smooth_glide * MAX_GLIDE_SEC;
    const float base_glide_coeff = (glide_sec > 0.0005f) ? (1.0f - expf(-1.0f / (glide_sec * sr_f))) : 1.0f;
    const float slide_glide_coeff = 1.0f - expf(-1.0f / (SEQ_SLIDE_GLIDE_SEC * sr_f));

    const float sustain_lvl = dsp.smooth_sustain;
    const float attack_samples = mapQuadratic(tgt.attack, MIN_ATTACK_SEC, MAX_ATTACK_SEC) * sr_f;
    const float attack_inc = (attack_samples > 1.0f) ? (1.0f / attack_samples) : 1.0f;
    const float decay_sec = mapQuadratic(tgt.decay, MIN_DECAY_SEC, MAX_DECAY_SEC);
    const float decay_mult = calcExpDecayMult(decay_sec, sr_f);
    const float release_sec = mapQuadratic(tgt.release, MIN_RELEASE_SEC, MAX_RELEASE_SEC);
    const float release_mult = calcExpDecayMult(release_sec, sr_f);

    memset(dsp.synth_l, 0, sizeof(dsp.synth_l));
    memset(dsp.synth_r, 0, sizeof(dsp.synth_r));

    const bool use_filter = (tgt.filter_type != FilterType::BYPASS);
    const float filter_env_depth = (dsp.smooth_filter_env - 0.5f) * FILTER_ENV_SPAN;
    const float lfo_cut_mod = (tgt.lfo_target == LfoTarget::CUTOFF) ? (lfo_val * LFO_MAX_CUTOFF_MOD) : 0.0f;
    const float res_comp = 1.0f / (1.0f + 1.15f * dsp.smooth_resonance);
    const float spread = dsp.smooth_stereo_spread;
    uint8_t active_voices{0u};

    for (uint32_t v{0u}; v < MAX_VOICES; ++v)
    {
      Voice& voice = dsp.voices[v];
      if (voice.stage == ENV_IDLE)
        continue;

      ++active_voices;
      if (voice.use_base_freq)
        voice.target_freq_hz = tgt.base_freq_hz;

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
      float prev_sample = voice.prev_sample;
      const float steal_sample = voice.steal_sample;
      float steal_fade = voice.steal_fade;
      uint8_t stage = voice.stage;
      const bool strings = voice.timbre == NoteTimbre::STRINGS;
      const bool gunshot = voice.timbre == NoteTimbre::GUNSHOT;
      const bool sound_fx = voice.timbre == NoteTimbre::SOUND_EFFECTS;
      const bool percussive = voice.timbre == NoteTimbre::PERCUSSIVE;
      const uint8_t timbre = static_cast<uint8_t>(voice.timbre);
      const WaveType wave = timbre ? TIMBRE_PROFILES[timbre].wave : tgt.wave_type;
      const float voice_attack_inc = timbre ? dsp.timbre_attack_inc[timbre] : attack_inc;
      const float voice_decay_mult = timbre ? dsp.timbre_decay_mult[timbre] : decay_mult;
      const float voice_sustain = timbre ? TIMBRE_PROFILES[timbre].sustain : sustain_lvl;
      const float voice_release_mult = timbre ? dsp.timbre_release_mult[timbre] : release_mult;

      for (uint32_t s{0u}; s < BLOCK_FRAMES; ++s)
      {
        if (voice_glide < 1.0f && fabsf(voice.target_freq_hz - freq_hz) > 0.01f)
          freq_hz += (voice.target_freq_hz - freq_hz) * voice_glide;
        else
          freq_hz = voice.target_freq_hz;

        const float eff_freq = clampFloat(freq_hz * pitch_mult, MIN_FREQ_HZ, dsp.max_freq_hz);
        const float dt = eff_freq * dsp.inv_sample_rate;
        float sample{0.0f};

        if (gunshot)
        {
          const float env2 = env * env;
          const float body = sampleSineLut(dsp.sine_lut, phase2);
          phase2 += fminf(dt * (0.35f + 2.6f * env2), 0.45f);
          if (phase2 >= 1.0f)
            phase2 -= 1.0f;

          const float raw_noise = static_cast<float>(static_cast<int32_t>(nextXorshift(dsp.noise_state))) * INV_INT32_MAX_F;
          const float freq_scale = clampFloat(eff_freq * 0.004f, 0.45f, 1.8f);
          const float lp_alpha = clampFloat(0.08f + 0.78f * env2 * freq_scale, 0.08f, 0.90f);
          phase3 += (raw_noise - phase3) * lp_alpha;
          const float noise_comp = phase3 * (1.25f / sqrtf(lp_alpha));
          const float crack = (env > 0.7f) ? raw_noise * (env - 0.7f) * 2.5f : 0.0f;
          sample = fastTanh((noise_comp + crack + body * (0.85f + 0.65f * env)) * 1.8f);
        }
        else if (sound_fx)
        {
          const float raw_noise = static_cast<float>(static_cast<int32_t>(nextXorshift(dsp.noise_state))) * INV_INT32_MAX_F;
          const float lp_alpha = clampFloat(eff_freq * 0.0015f * (0.30f + 0.70f * env), 0.04f, 0.70f);
          phase3 += (raw_noise - phase3) * lp_alpha;
          const float noise_comp = phase3 * (1.15f / sqrtf(lp_alpha));
          const float rumble = sampleSineLut(dsp.sine_lut, phase2);
          phase2 += fminf(dt * (0.25f + 0.35f * env), 0.25f);
          if (phase2 >= 1.0f)
            phase2 -= 1.0f;
          sample = fastTanh((noise_comp + rumble * 0.45f * env) * 1.55f);
        }
        else if (percussive)
        {
          const float env2 = env * env;
          const float body = sampleSineLut(dsp.sine_lut, phase2);
          phase2 += fminf(dt * (0.65f + 1.15f * env2), 0.45f);
          if (phase2 >= 1.0f)
            phase2 -= 1.0f;

          float transient = 0.0f;
          if (env > 0.55f)
          {
            const float raw_noise = static_cast<float>(static_cast<int32_t>(nextXorshift(dsp.noise_state))) * INV_INT32_MAX_F;
            phase3 += (raw_noise - phase3) * 0.35f;
            transient = phase3 * (env - 0.55f) * 0.75f;
          }
          sample = body + transient;
        }
        else if (strings)
        {
          float harmonic_phase = phase * 2.0f;
          if (harmonic_phase >= 1.0f)
            harmonic_phase -= 1.0f;
          sample = 0.52f * sampleSineLut(dsp.sine_lut, phase) +
              0.28f * sampleSineLut(dsp.sine_lut, phase2) +
              0.20f * sampleSineLut(dsp.sine_lut, harmonic_phase);
          phase2 += dt * STRING_DETUNE;
          if (phase2 >= 1.0f)
            phase2 -= 1.0f;
        }
        else if (wave == WaveType::SINE)
        {
          sample = sampleSineLut(dsp.sine_lut, phase);
        }
        else if (wave == WaveType::TRIANGLE)
        {
          sample = (phase < 0.5f) ? (4.0f * phase - 1.0f) : (3.0f - 4.0f * phase);
        }
        else if (wave == WaveType::SAW)
        {
          sample = (2.0f * phase - 1.0f) - polyBlep(phase, dt);
        }
        else if (wave == WaveType::SQUARE)
        {
          float phase_half = phase + 0.5f;
          if (phase_half >= 1.0f)
            phase_half -= 1.0f;

          sample = ((phase < 0.5f) ? 1.0f : -1.0f) + polyBlep(phase, dt) - polyBlep(phase_half, dt);
        }
        else if (wave == WaveType::PULSE)
        {
          float phase_pw = phase - pw;
          if (phase_pw < 0.0f)
            phase_pw += 1.0f;

          sample = ((phase < pw) ? 1.0f : -1.0f) + polyBlep(phase, dt) - polyBlep(phase_pw, dt) - pw_dc_offset;
        }
        else if (wave == WaveType::SUPERSAW)
        {
          const float dt2 = fminf(dt * (1.0f + ss_detune), 0.48f);
          const float dt3 = fminf(dt * (1.0f - ss_detune), 0.48f);
          const float s1 = (2.0f * phase - 1.0f) - polyBlep(phase, dt);
          const float s2 = (2.0f * phase2 - 1.0f) - polyBlep(phase2, dt2);
          const float s3 = (2.0f * phase3 - 1.0f) - polyBlep(phase3, dt3);
          sample = (s1 + s2 + s3) * SUPERSAW_NORM_GAIN;

          phase2 += dt2;
          if (phase2 >= 1.0f)
            phase2 -= 1.0f;

          phase3 += dt3;
          if (phase3 >= 1.0f)
            phase3 -= 1.0f;
        }
        else
        {
          sample = static_cast<float>(static_cast<int32_t>(nextXorshift(dsp.noise_state))) * INV_INT32_MAX_F;
        }

        if (sub_gain > EFFECT_OFF_THRESHOLD)
        {
          sample += sampleSineLut(dsp.sine_lut, sub_phase) * sub_gain;
          sub_phase += dt * 0.5f;
          if (sub_phase >= 1.0f)
            sub_phase -= 1.0f;
        }

        if (noise_gain > EFFECT_OFF_THRESHOLD)
        {
          const float n = static_cast<float>(static_cast<int32_t>(nextXorshift(dsp.noise_state))) * INV_INT32_MAX_F;
          sample += n * noise_gain;
        }

        phase += dt;
        if (phase >= 1.0f)
          phase -= 1.0f;

        if (stage == ENV_ATTACK)
        {
          env += voice_attack_inc;
          if (env >= 1.0f)
          {
            env = 1.0f;
            stage = ENV_DECAY;
          }
        }
        else if (stage == ENV_DECAY)
        {
          if (env > voice_sustain)
          {
            env = voice_sustain + (env - voice_sustain) * voice_decay_mult;
            if (env - voice_sustain <= ENV_SILENCE_THRESHOLD)
            {
              env = voice_sustain;
              stage = ENV_SUSTAIN;
            }
          }
          else
          {
            env = voice_sustain;
            stage = ENV_SUSTAIN;
          }
        }
        else if (stage == ENV_SUSTAIN)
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
          if (env <= ENV_SILENCE_THRESHOLD)
          {
            env = 0.0f;
            stage = ENV_IDLE;
            prev_sample = 0.0f;
            steal_fade = 0.0f;
            break;
          }
        }

        if (use_filter)
        {
          if ((s & (SVF_SUBBLOCK_FRAMES - 1u)) == 0u || voice.last_cutoff < 0.0f)
          {
            const float eff_cutoff = clampFloat(dsp.smooth_cutoff + filter_env_depth * env + lfo_cut_mod, 0.0f, 1.0f);
            if (fabsf(eff_cutoff - voice.last_cutoff) > 1.0e-4f || fabsf(dsp.smooth_resonance - voice.last_res) > 1.0e-4f)
            {
              const float g_pos = eff_cutoff * SVF_G_LUT_SIZE_F;
              uint32_t g_idx = static_cast<uint32_t>(g_pos);
              if (g_idx >= SVF_G_LUT_SIZE)
                g_idx = SVF_G_LUT_SIZE - 1u;
              const float g_frac = g_pos - static_cast<float>(g_idx);
              const float g = dsp.svf_g_lut[g_idx] + (dsp.svf_g_lut[g_idx + 1u] - dsp.svf_g_lut[g_idx]) * g_frac;

              k = 2.0f - MAX_RESONANCE_FACTOR * dsp.smooth_resonance;
              a1 = 1.0f / (1.0f + g * (g + k));
              a2 = g * a1;
              a3 = g * a2;
              voice.svf_k = k;
              voice.svf_a1 = a1;
              voice.svf_a2 = a2;
              voice.svf_a3 = a3;
              voice.last_cutoff = eff_cutoff;
              voice.last_res = dsp.smooth_resonance;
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

          if (tgt.filter_type == FilterType::LOW_PASS)
            sample = v2;
          else if (tgt.filter_type == FilterType::BAND_PASS)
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
      voice.svf_ic1eq = flushDenormal(ic1eq);
      voice.svf_ic2eq = flushDenormal(ic2eq);
      voice.prev_sample = prev_sample;
      voice.steal_fade = steal_fade;
      voice.stage = stage;
    }

    const float target_amp_gain = (tgt.lfo_target == LfoTarget::AMP) ? clampFloat(1.0f - 0.5f * (dsp.smooth_lfo_depth - lfo_val), 0.1f, 1.0f) : 1.0f;
    if (fabsf(target_amp_gain - 1.0f) > 1.0e-4f || fabsf(dsp.prev_lfo_amp_gain - 1.0f) > 1.0e-4f)
    {
      const float amp_step = (target_amp_gain - dsp.prev_lfo_amp_gain) / static_cast<float>(BLOCK_FRAMES);
      float cur_amp = dsp.prev_lfo_amp_gain;
      for (uint32_t s{0u}; s < BLOCK_FRAMES; ++s)
      {
        cur_amp += amp_step;
        dsp.synth_l[s] *= cur_amp;
        dsp.synth_r[s] *= cur_amp;
      }
      dsp.prev_lfo_amp_gain = target_amp_gain;
    }

    if (dsp.smooth_drive > EFFECT_OFF_THRESHOLD)
    {
      const float pre_gain = 1.0f + dsp.smooth_drive * 6.5f;
      const float post_gain = 1.0f / (1.0f + dsp.smooth_drive * 1.65f);
      for (uint32_t s{0u}; s < BLOCK_FRAMES; ++s)
      {
        dsp.synth_l[s] = fastTanh(dsp.synth_l[s] * pre_gain) * post_gain;
        dsp.synth_r[s] = fastTanh(dsp.synth_r[s] * pre_gain) * post_gain;
      }
    }

    if (dsp.smooth_bitcrush > EFFECT_OFF_THRESHOLD)
    {
      const float hold_step = 1.0f + dsp.smooth_bitcrush * dsp.smooth_bitcrush * 22.0f;
      const float levels = 128.0f * powf(2.0f, -dsp.smooth_bitcrush * 5.0f);
      const float inv_levels = 1.0f / levels;
      float bc_phase = dsp.bc_phase;
      float bc_hold_l = dsp.bc_hold_l;
      float bc_hold_r = dsp.bc_hold_r;

      for (uint32_t s{0u}; s < BLOCK_FRAMES; ++s)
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

    if (dsp.smooth_chorus_mix > EFFECT_OFF_THRESHOLD)
      dsp.chorus_active = true;

    if (!dsp.chorus_active)
    {
      memcpy(dsp.live_l, dsp.synth_l, sizeof(dsp.live_l));
      memcpy(dsp.live_r, dsp.synth_r, sizeof(dsp.live_r));
    }
    else if (dsp.smooth_chorus_mix <= EFFECT_OFF_THRESHOLD && tgt.chorus_mix == 0.0f)
    {
      memcpy(dsp.live_l, dsp.synth_l, sizeof(dsp.live_l));
      memcpy(dsp.live_r, dsp.synth_r, sizeof(dsp.live_r));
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
      const float dry_g = 1.0f - mix * 0.45f;
      float* cbuf = dsp.chorus_buf;
      uint32_t w_idx = dsp.chorus_write_idx;
      float c_phase = dsp.chorus_lfo_phase;

      for (uint32_t s{0u}; s < BLOCK_FRAMES; ++s)
      {
        const float dry_l = dsp.synth_l[s];
        const float dry_r = dsp.synth_r[s];
        cbuf[w_idx] = (dry_l + dry_r) * 0.5f;

        const float lfo_s = sampleSineLut(dsp.sine_lut, c_phase);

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

        dsp.live_l[s] = dry_l * dry_g + wet_l * mix;
        dsp.live_r[s] = dry_r * dry_g + wet_r * mix;

        w_idx = (w_idx + 1u) & CHORUS_BUF_MASK;
        c_phase += lfo_inc;
        if (c_phase >= 1.0f)
          c_phase -= 1.0f;
      }

      dsp.chorus_write_idx = w_idx;
      dsp.chorus_lfo_phase = c_phase;
    }

    __renderDrums(dsp.drum_l, dsp.drum_r, BLOCK_FRAMES);
    if (tgt.drum_send_to_fx)
    {
      for (uint32_t s{0u}; s < BLOCK_FRAMES; ++s)
      {
        dsp.live_l[s] += dsp.drum_l[s];
        dsp.live_r[s] += dsp.drum_r[s];
      }
    }

    if (dsp.smooth_delay_mix > EFFECT_OFF_THRESHOLD)
      dsp.delay_active = true;

    if (dsp.delay_active)
    {
      if (dsp.smooth_delay_mix <= EFFECT_OFF_THRESHOLD && tgt.delay_mix == 0.0f)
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
        float delay_sec = MIN_DELAY_SEC + (MAX_DELAY_SEC - MIN_DELAY_SEC) * dsp.smooth_delay_time;
        if (tgt.delay_sync == QuantizeGrid::STEP_16TH)
          delay_sec = 15.0f / tgt.bpm;
        else if (tgt.delay_sync == QuantizeGrid::STEP_8TH)
          delay_sec = 30.0f / tgt.bpm;
        else if (tgt.delay_sync == QuantizeGrid::BEAT)
          delay_sec = 60.0f / tgt.bpm;
        else if (tgt.delay_sync == QuantizeGrid::BAR)
          delay_sec = 240.0f / tgt.bpm;

        const float target_delay_samples = clampFloat(delay_sec * sr_f, 1.0f, static_cast<float>(dsp.delay_buf_len - 2u));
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

        for (uint32_t s{0u}; s < BLOCK_FRAMES; ++s)
        {
          cur_d += (target_delay_samples - cur_d) * DELAY_TIME_SMOOTH;
          const uint32_t d_int = static_cast<uint32_t>(cur_d);
          const float d_frac = cur_d - static_cast<float>(d_int);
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
            buf_l[w_idx] = flushDenormal(softClipHeadroom(mono_in + lp_r * fb));
            buf_r[w_idx] = flushDenormal(softClipHeadroom(lp_l * fb));
          }
          else
          {
            buf_l[w_idx] = flushDenormal(softClipHeadroom(dry_l + lp_l * fb));
            buf_r[w_idx] = flushDenormal(softClipHeadroom(dry_r + lp_r * fb));
          }

          dsp.live_l[s] = dry_l * dry_g + del_l * mix;
          dsp.live_r[s] = dry_r * dry_g + del_r * mix;

          if (++w_idx >= buf_len)
            w_idx = 0u;
        }

        dsp.delay_write_idx = w_idx;
        dsp.delay_lp_l = flushDenormal(lp_l);
        dsp.delay_lp_r = flushDenormal(lp_r);
        dsp.cur_delay_samples = cur_d;
      }
    }

    if (dsp.smooth_reverb_mix > EFFECT_OFF_THRESHOLD)
      dsp.reverb_active = true;

    if (dsp.reverb_active)
    {
      if (dsp.smooth_reverb_mix <= EFFECT_OFF_THRESHOLD && tgt.reverb_mix == 0.0f)
      {
        __clearReverb();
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
            const float in_mono = (dsp.live_l[s] + dsp.live_r[s]) * (0.5f * REVERB_INPUT_GAIN);
            const float out = buf_l[idx_l];
            store_l = out * damp2 + store_l * damp1;
            buf_l[idx_l] = flushDenormal(in_mono + store_l * fb);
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
            const float in_mono = (dsp.live_l[s] + dsp.live_r[s]) * (0.5f * REVERB_INPUT_GAIN);
            const float out = buf_r[idx_r];
            store_r = out * damp2 + store_r * damp1;
            buf_r[idx_r] = flushDenormal(in_mono + store_r * fb);
            dsp.rev_r[s] += out;
            if (++idx_r >= len_r)
              idx_r = 0u;
          }
          cr.idx = idx_r;
          cr.filter_store = flushDenormal(store_r);
        }

        for (uint32_t s{0u}; s < BLOCK_FRAMES; ++s)
        {
          dsp.rev_l[s] *= REVERB_COMB_OUT_SCALE;
          dsp.rev_r[s] *= REVERB_COMB_OUT_SCALE;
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
            const float v = in_val + buf_out * ALLPASS_FEEDBACK;
            dsp.rev_l[s] = buf_out - v * ALLPASS_FEEDBACK;
            buf_l[idx_l] = flushDenormal(v);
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
            const float v = in_val + buf_out * ALLPASS_FEEDBACK;
            dsp.rev_r[s] = buf_out - v * ALLPASS_FEEDBACK;
            buf_r[idx_r] = flushDenormal(v);
            if (++idx_r >= len_r)
              idx_r = 0u;
          }
          ar.idx = idx_r;
        }

        const float wet = dsp.smooth_reverb_mix;
        const float dry_gain = 1.0f - wet * 0.40f;
        for (uint32_t s{0u}; s < BLOCK_FRAMES; ++s)
        {
          dsp.live_l[s] = dsp.live_l[s] * dry_gain + dsp.rev_l[s] * wet;
          dsp.live_r[s] = dsp.live_r[s] * dry_gain + dsp.rev_r[s] * wet;
        }
      }
    }

    if (!tgt.drum_send_to_fx)
    {
      for (uint32_t s{0u}; s < BLOCK_FRAMES; ++s)
      {
        dsp.live_l[s] += dsp.drum_l[s];
        dsp.live_r[s] += dsp.drum_r[s];
      }
    }

    const float master_vol = dsp.smooth_master_vol * MASTER_MAKEUP_GAIN;
    const float loop_vol = dsp.smooth_loop_vol;
    const float overdub_fb = tgt.overdub_fb;
    xSemaphoreTake(_loop_mutex, portMAX_DELAY);
    float eff_loop_speed = dsp.smooth_loop_speed;
    if (tgt.loop_sync_bpm && dsp.loop_base_bpm > 1.0f)
      eff_loop_speed = clampFloat(eff_loop_speed * (tgt.bpm / dsp.loop_base_bpm), MIN_LOOP_SPEED, MAX_LOOP_SPEED);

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
            const float l0 = static_cast<float>(dsp.loop_buf[idx0 * 2u]) * INV_LOOP_HEADROOM_SCALE;
            const float r0 = static_cast<float>(dsp.loop_buf[idx0 * 2u + 1u]) * INV_LOOP_HEADROOM_SCALE;
            const float l1 = static_cast<float>(dsp.loop_buf[idx1 * 2u]) * INV_LOOP_HEADROOM_SCALE;
            const float r1 = static_cast<float>(dsp.loop_buf[idx1 * 2u + 1u]) * INV_LOOP_HEADROOM_SCALE;

            dsp.live_l[s] += (l0 + (l1 - l0) * frac) * loop_vol;
            dsp.live_r[s] += (r0 + (r1 - r0) * frac) * loop_vol;

            if (!tgt.loop_reverse)
            {
              const float next_frac = frac + eff_loop_speed;
              const uint32_t step_int = static_cast<uint32_t>(next_frac);
              dsp.loop_pos_frac = next_frac - static_cast<float>(step_int);
              dsp.loop_pos_frame += step_int;
              if (dsp.loop_pos_frame >= len)
                dsp.loop_pos_frame %= len;
            }
            else
            {
              const float next_frac = frac - eff_loop_speed;
              if (next_frac < 0.0f)
              {
                uint32_t borrow = static_cast<uint32_t>(ceilf(-next_frac));
                float wrapped = next_frac + static_cast<float>(borrow);
                if (wrapped >= 1.0f)
                {
                  wrapped = 0.0f;
                  if (borrow > 0u)
                    --borrow;
                }
                dsp.loop_pos_frac = wrapped;
                const uint32_t rem = borrow % len;
                dsp.loop_pos_frame = (dsp.loop_pos_frame >= rem) ? (dsp.loop_pos_frame - rem) : (dsp.loop_pos_frame + len - rem);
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
            const float old_l = static_cast<float>(dsp.loop_buf[offset]) * INV_LOOP_HEADROOM_SCALE;
            const float old_r = static_cast<float>(dsp.loop_buf[offset + 1u]) * INV_LOOP_HEADROOM_SCALE;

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

    portENTER_CRITICAL(&_state_mux);
    dsp.snap_looper_state = dsp.looper_state;
    dsp.snap_loop_len_frames = dsp.loop_len_frames;
    dsp.snap_loop_pos_frame = dsp.loop_pos_frame;
    dsp.snap_loop_pending = (dsp.pending_loop_cmd != 0u);
    portEXIT_CRITICAL(&_state_mux);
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
          const float click = sampleSineLut(dsp.sine_lut, dsp.metro_phase) * dsp.metro_env * metro_vol;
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

    int16_t pcm[BLOCK_FRAMES / 4]{};
    int16_t pcm32[BLOCK_FRAMES * 2]{};
    portENTER_CRITICAL(&_state_mux);
    const float synth_level = _synth_level;
    const float pcm8_level = _pcm8_level;
    const float pcm32_level = _pcm32_level;
    for (uint32_t i = 0; i < BLOCK_FRAMES / 4 && _pcm_count; ++i)
    {
      pcm[i] = _pcm_8k[_pcm_tail];
      _pcm_tail = (_pcm_tail + 1) % 640;
      --_pcm_count;
    }
    for (uint32_t i = 0; i < BLOCK_FRAMES && _pcm32_count; ++i)
    {
      pcm32[i * 2] = _pcm_32k[_pcm32_tail * 2];
      pcm32[i * 2 + 1] = _pcm_32k[_pcm32_tail * 2 + 1];
      _pcm32_tail = (_pcm32_tail + 1) % 1024;
      --_pcm32_count;
    }
    portEXIT_CRITICAL(&_state_mux);
    for (uint32_t i = 0; i < BLOCK_FRAMES; ++i)
    {
      const float sample = pcm[i / 4] * (pcm8_level / 32768.0f);
      dsp.live_l[i] = dsp.live_l[i] * synth_level + sample + pcm32[i * 2] * (pcm32_level / 32768.0f);
      dsp.live_r[i] = dsp.live_r[i] * synth_level + sample + pcm32[i * 2 + 1] * (pcm32_level / 32768.0f);
    }

    float dc_in_l = dsp.dc_prev_in_l;
    float dc_out_l = dsp.dc_prev_out_l;
    float dc_in_r = dsp.dc_prev_in_r;
    float dc_out_r = dsp.dc_prev_out_r;
    float lim_env = dsp.lim_env;
    const float lim_att = dsp.lim_attack_coeff;
    const float lim_rel = dsp.lim_release_coeff;
    float block_peak{0.0f};

    for (uint32_t s{0u}; s < BLOCK_FRAMES; ++s)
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

      const float out_l = softLimitUnit(dc_l * lim_gain);
      const float out_r = softLimitUnit(dc_r * lim_gain);
      const float out_mag = fmaxf(fabsf(out_l), fabsf(out_r));
      if (out_mag > block_peak)
        block_peak = out_mag;

      const uint32_t out_off = s * 2u;
      dsp.i2s_buf[out_off] = static_cast<int16_t>(out_l * PCM16_MAX_F);
      dsp.i2s_buf[out_off + 1u] = static_cast<int16_t>(out_r * PCM16_MAX_F);
    }

    dsp.dc_prev_in_l = dc_in_l;
    dsp.dc_prev_out_l = flushDenormal(dc_out_l);
    dsp.dc_prev_in_r = dc_in_r;
    dsp.dc_prev_out_r = flushDenormal(dc_out_r);
    dsp.lim_env = flushDenormal(lim_env);

    portENTER_CRITICAL(&_state_mux);
    dsp.snap_active_voices = active_voices;
    dsp.snap_beat = static_cast<uint8_t>(dsp.clock_step_16th >> 2u);
    dsp.snap_seq_step = dsp.seq_step;
    dsp.snap_drum_step = dsp.drum_step;
    dsp.snap_peak_level = (block_peak > dsp.snap_peak_level) ? block_peak : (dsp.snap_peak_level * 0.88f);
    portEXIT_CRITICAL(&_state_mux);

    if (_i2s_out.write(dsp.i2s_buf, BLOCK_FRAMES * 2u, false) == 0u)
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
      const uint8_t next_head = static_cast<uint8_t>((_dsp->cmd_head + 1u) & CMD_QUEUE_MASK);
      if (next_head != _dsp->cmd_tail)
      {
        AudioCmd& cmd = _dsp->cmd_queue[_dsp->cmd_head];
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
