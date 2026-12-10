#include "SynthContext.h"

#if defined(KEYBOARD_SUPPORT) && !defined(CONFIG_IDF_TARGET_ESP32)

#include <cmath>
#include <cstring>
#include <vector>

#include "../WidgetCreator.h"
#include "context/menu/MenuContext.h"
#include "manager/FileManager.h"

using namespace pixeler;

namespace
{
  struct CMenuEntry
  {
    uint8_t id;
    const char* title;
  };
}  // namespace

static constexpr uint32_t PRESET_MAGIC{0x53594E50u};  // "SYNP"
static constexpr uint16_t PRESET_VERSION{2u};

static constexpr uint32_t SYNTH_SAMPLE_RATE{44100u};
static constexpr uint32_t SYNTH_MAX_LOOP_SEC{15u};
static constexpr uint32_t LOOP_PROG_MAX{1000u};

static constexpr unsigned long UI_REFRESH_MS{60u};
static constexpr unsigned long POT_POLL_MS{25u};
static constexpr unsigned long KEY_HOLD_MS{500u};

static constexpr uint8_t PIN_POT_1{12u};
static constexpr uint8_t PIN_POT_2{13u};
static constexpr uint8_t PIN_POT_3{14u};
static constexpr uint8_t POT_PINS[3]{PIN_POT_1, PIN_POT_2, PIN_POT_3};
static constexpr uint8_t POT_OVERSAMPLE{4u};

static constexpr float POT_EMA_ALPHA{0.28f};
static constexpr float POT_DEADBAND{0.008f};
static constexpr float POT_PICKUP_DELTA{0.045f};

static constexpr float MIN_BPM{40.0f};
static constexpr float MAX_BPM{240.0f};
static constexpr float MIN_LOOP_SPEED{0.25f};
static constexpr float MAX_LOOP_SPEED{4.0f};

static constexpr uint8_t MOD_SHIFT_MASK{0x02u | 0x20u};
static constexpr uint8_t MOD_CTRL_MASK{0x01u | 0x10u};

static constexpr uint8_t BASE_C_MIDI{48u};
static constexpr uint8_t MIDI_MIN{12u};
static constexpr uint8_t MIDI_MAX{108u};

static constexpr uint8_t WAVE_TYPE_COUNT{7u};
static constexpr uint8_t FILTER_TYPE_COUNT{4u};
static constexpr uint8_t LFO_TARGET_COUNT{5u};
static constexpr uint8_t LFO_WAVE_COUNT{4u};
static constexpr uint8_t SCALE_TYPE_COUNT{6u};
static constexpr uint8_t QUANT_GRID_COUNT{5u};
static constexpr uint8_t ARP_MODE_COUNT{5u};
static constexpr uint8_t SYNTH_PRESET_COUNT{8u};
static constexpr uint8_t DRUM_PRESET_COUNT{7u};
static constexpr uint8_t DRUM_TRACK_NUM{8u};

static constexpr uint16_t COLOR_PANEL_DARK{0x18E3u};
static constexpr uint16_t COLOR_ACCENT_CYAN{0x07FFu};
static constexpr uint16_t COLOR_ACCENT_AMBER{0xFD20u};
static constexpr uint16_t COLOR_ACCENT_REC{0xF800u};
static constexpr uint16_t COLOR_ACCENT_PLAY{0x07E0u};
static constexpr uint16_t COLOR_TEXT_DIM{0xAD55u};

static const char STR_MUSIC_DIR[] = "/music";
static const char STR_SYNTH_DIR[] = "/music/synth";
static const char STR_DEFAULT_PRESET[] = "default.syn";
static const char STR_EXT_SYN[] = ".syn";
static const char STR_EXT_WAV[] = ".wav";

static const char STR_TITLE_SYNTH[] = "PIXELER SYNTH";
static const char STR_TITLE_MENU[] = "МЕНЮ СИНТЕЗАТОРА";
static const char STR_ERR_INIT[] = "Помилка запуску SynthGenerator (перевірте PSRAM та I2S)";
static const char STR_ERR_NO_SD[] = "SD-карта не підключена";
static const char STR_ERR_IO_BUSY[] = "Зачекайте завершення I/O...";
static const char STR_ERR_EMPTY_NAME[] = "Введіть коректне ім'я файлу";
static const char STR_ERR_NO_FILES[] = "Файлів не знайдено";
static const char STR_MSG_SAVED[] = "Збережено успішно";
static const char STR_MSG_LOADED[] = "Завантажено успішно";
static const char STR_MSG_IO_FAIL[] = "Помилка файлової операції";
static const char STR_MSG_RESET[] = "Налаштування скинуто";
static const char STR_MSG_EXPORTING[] = "Експорт WAV...";
static const char STR_MSG_IMPORTING[] = "Імпорт WAV...";

static const char STR_HINT_MAIN[] =
    "Z-M/Q-P:Ноти | Ctrl+1-8:Drums | -/=:BPM | ,/.:LoopSpd | F1-F12:Керув.\n"
    "Tab:Seq | Shift+Tab:Ред.Drums | Утрим.Enter:Меню | Утрим.BS/Back:Вихід";

static const char STR_HINT_CMENU[] = "Вгору/Вниз:Вибір | Enter:Відкрити | BS/Esc:На головну";
static const char STR_HINT_SETTINGS[] = "Вгору/Вниз:Парам. | Ліво/Право:Зміна (+Shift:точно) | BS:Меню | Утрим.BS:Головна";
static const char STR_HINT_SEQ[] =
    "Ліво/Право:Крок | Нота/Enter:Додати | Вгору/Вниз:Висота | Space:Акц(+Shift:Slide)\n"
    "BS:Очист.крок | F6:Старт | Shift+Tab:Drums | Tab/Утрим.BS:Назад";
static const char STR_HINT_DRUM[] =
    "Ліво/Право:Крок | Вгору/Вниз:Канал | Enter:Удар | Space:Акц | 1-8:Педи\n"
    "BS:Очист.крок | Утрим.Enter:Очист.трек | Shift+F6:Старт | Tab/Утрим.BS:Назад";
static const char STR_HINT_FILES[] = "Вгору/Вниз:Файл | Enter:Обрати | BS:Меню | Утрим.BS:Головна";
static const char STR_HINT_INPUT[] = "Клавіатура:Ім'я | BS:Стерти | Утрим.Enter:Зберегти | Esc/Утрим.BS:Меню";

static const char* const WAVE_NAMES[WAVE_TYPE_COUNT] = {"SINE", "TRI", "SAW", "SQR", "PULSE", "NOISE", "SSAW"};
static const char* const FILTER_NAMES[FILTER_TYPE_COUNT] = {"BYPASS", "LPF", "HPF", "BPF"};
static const char* const LFO_TARGET_NAMES[LFO_TARGET_COUNT] = {"OFF", "PITCH", "CUTOFF", "AMP", "PW"};
static const char* const LFO_WAVE_NAMES[LFO_WAVE_COUNT] = {"SINE", "TRI", "SQR", "S&H"};
static const char* const SCALE_NAMES[SCALE_TYPE_COUNT] = {"CHROM", "MAJOR", "MINOR", "PENTm", "PENTM", "DORIAN"};
static const char* const QUANT_NAMES[QUANT_GRID_COUNT] = {"OFF", "1/16", "1/8", "BEAT", "BAR"};
static const char* const ARP_NAMES[ARP_MODE_COUNT] = {"OFF", "UP", "DOWN", "UP-DN", "RAND"};
static const char* const LOOPER_NAMES[5] = {"EMPTY", "REC", "PLAY", "OVERDUB", "STOP"};
static const char* const NOTE_NAMES[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char* const POT_BANK_NAMES[6] = {"FILTER", "ADSR", "LFO/OSC", "FX", "MIX", "SPD/DRM"};
static const char* const SYNTH_PRESET_NAMES[SYNTH_PRESET_COUNT] = {
    "Init Saw", "Warm Pad", "Acid Bass", "Pluck Lead",
    "Retro Sqr", "Supersaw", "Sub Bass", "Soft Keys"};
static const char* const DRUM_PRESET_NAMES[DRUM_PRESET_COUNT] = {
    "Пустий", "House 909", "Trap 808", "Funk Break",
    "Tribal Toms", "Minimal 3/4", "Retro 80s"};
static const char* const DRUM_TRACK_NAMES[DRUM_TRACK_NUM] = {
    "KICK", "SNARE", "CH", "OH", "CLAP", "TOM_L", "TOM_H", "COWB"};
static constexpr float DRUM_DEFAULT_VOL[DRUM_TRACK_NUM]{0.95f, 0.82f, 0.58f, 0.62f, 0.72f, 0.78f, 0.75f, 0.55f};
static constexpr float DRUM_DEFAULT_DECAY[DRUM_TRACK_NUM]{0.45f, 0.40f, 0.32f, 0.48f, 0.42f, 0.45f, 0.40f, 0.35f};

static const char* const CAT_TITLES[7] = {
    "ОСЦИЛЯТОР І ПРЕСЕТИ",
    "ОБВІДНА (ADSR)",
    "ФІЛЬТР І LFO",
    "ЕФЕКТИ (FX)",
    "РИТМ І АРПЕДЖІАТОР",
    "ДРАМ-МАШИНА",
    "ЛУПЕР, ШВИДКІСТЬ І МІКС",
};

static constexpr uint8_t CAT_ITEM_COUNTS[7]{12u, 4u, 8u, 11u, 14u, 11u, 11u};

static constexpr CMenuEntry CONTEXT_MENU_ENTRIES[] = {
    {1u, "Осцилятор і пресети"},
    {2u, "Обвідна (ADSR)"},
    {3u, "Фільтр і LFO"},
    {4u, "Ефекти (FX)"},
    {5u, "Ритм і Арпеджіатор"},
    {6u, "Драм-машина"},
    {7u, "Лупер, Швидкість і Мікс"},
    {8u, "Редактор: Мелодія (Seq)"},
    {9u, "Редактор: Ударні (Drums)"},
    {10u, "Пресет: Завантажити"},
    {11u, "Пресет: Зберегти"},
    {12u, "WAV: Імпорт (заміна)"},
    {13u, "WAV: Імпорт (овердаб)"},
    {14u, "WAV: Експорт лупера"},
    {15u, "Скинути налаштування"},
    {16u, "Вихід"},
};

static constexpr uint8_t PIANO_KEYCODES[29] = {
    HID_KEY_Z, HID_KEY_S, HID_KEY_X, HID_KEY_D, HID_KEY_C, HID_KEY_V,
    HID_KEY_G, HID_KEY_B, HID_KEY_H, HID_KEY_N, HID_KEY_J, HID_KEY_M,
    HID_KEY_Q, HID_KEY_2, HID_KEY_W, HID_KEY_3, HID_KEY_E, HID_KEY_R,
    HID_KEY_5, HID_KEY_T, HID_KEY_6, HID_KEY_Y, HID_KEY_7, HID_KEY_U,
    HID_KEY_I, HID_KEY_9, HID_KEY_O, HID_KEY_0, HID_KEY_P};

static constexpr uint8_t DRUM_PAD_KEYCODES[DRUM_TRACK_NUM] = {
    HID_KEY_1, HID_KEY_2, HID_KEY_3, HID_KEY_4,
    HID_KEY_5, HID_KEY_6, HID_KEY_7, HID_KEY_8};

static constexpr uint8_t KEYPAD_DRUM_KEYCODES[DRUM_TRACK_NUM] = {
    0x59u, 0x5Au, 0x5Bu, 0x5Cu,
    0x5Du, 0x5Eu, 0x5Fu, 0x60u};

static float clampNorm(float val)
{
  if (val < 0.0f)
    return 0.0f;
  if (val > 1.0f)
    return 1.0f;
  return val;
}

static uint8_t wrapEnum(uint8_t cur, uint8_t count, int8_t dir)
{
  if (dir > 0)
    return static_cast<uint8_t>((cur + 1u) % count);
  return static_cast<uint8_t>((cur + count - 1u) % count);
}

static bool hasExtensionIgnoreCase(const String& filename, const char* ext)
{
  String lower_name = filename;
  lower_name.toLowerCase();
  return lower_name.endsWith(ext);
}

// -----------------------------------------------------------------------------------------------------------------------

SynthContext::SynthContext()
{
  setCpuFrequency(FREQ_MAX);

  for (uint8_t i = 0u; i < PIANO_KEY_COUNT; ++i)
    _held_piano_midi[i] = -1;

  _io_done_sem = xSemaphoreCreateBinary();
  if (_io_done_sem)
    xSemaphoreGive(_io_done_sem);

  analogReadResolution(12);
  for (uint8_t i = 0u; i < POT_COUNT; ++i)
    pinMode(POT_PINS[i], INPUT);

  initDefaultPreset();

  if (!_synth.init(SYNTH_SAMPLE_RATE, SYNTH_MAX_LOOP_SEC))
  {
    log_e("Не вдалося ініціалізувати SynthGenerator");
    showErrTmpl(STR_ERR_INIT);
    return;
  }

  if (_fs.isMounted())
  {
    ensureSynthDir();
    if (!loadPreset(STR_DEFAULT_PRESET))
      applyPresetToSynth();
  }
  else
  {
    applyPresetToSynth();
  }

  _input.onKeyPressed(__keyPressedHandler, this);
  _input.onKeyReleased(__keyReleasedHandler, this);
  _input.setKeyboardLayout(ESP_USB_HOST_KEYBOARD_LAYOUT_EN_US);

  showMainTmpl();
}

SynthContext::~SynthContext()
{
  _is_exiting = true;

  _input.onKeyPressed(nullptr, nullptr);
  _input.onKeyReleased(nullptr, nullptr);

  if (_io_done_sem)
  {
    xSemaphoreTake(_io_done_sem, portMAX_DELAY);
    vSemaphoreDelete(_io_done_sem);
    _io_done_sem = nullptr;
  }

  _synth.deinit();
}

bool SynthContext::loop()
{
  return true;
}

void SynthContext::update()
{
  if (_input.isPressed(BtnID::BTN_BACK))
  {
    exitToMenu();
    return;
  }

  if (_view_mode == VIEW_ERR)
    return;

  pollKeyHolds();

  if (_preset.pots_enabled && _view_mode != VIEW_TEXT_INPUT)
    pollPotentiometers();

  const unsigned long now = millis();
  if (now - _ui_upd_ts >= UI_REFRESH_MS)
  {
    _ui_upd_ts = now;
    if (_view_mode == VIEW_MAIN)
      refreshMainUi();
    else if (_view_mode == VIEW_SEQUENCER)
      refreshSequencerUi();
    else if (_view_mode == VIEW_DRUM_SEQ)
      refreshDrumSeqUi();
  }
}

// -----------------------------------------------------------------------------------------------------------------------
// Пресети та синхронізація із SynthGenerator
// -----------------------------------------------------------------------------------------------------------------------

void SynthContext::initDefaultPreset()
{
  memset(&_preset, 0, sizeof(_preset));
  _preset.magic = PRESET_MAGIC;
  _preset.version = PRESET_VERSION;

  _preset.wave_type = static_cast<uint8_t>(WaveType::SAW);
  _preset.octave_shift = 0;
  _preset.detune = 0.5f;
  _preset.pulse_width = 0.5f;
  _preset.sub_osc_level = 0.0f;
  _preset.noise_level = 0.0f;
  _preset.stereo_spread = 0.25f;
  _preset.mono_mode = 0u;
  _preset.glide = 0.0f;
  _preset.scale_type = static_cast<uint8_t>(ScaleType::CHROMATIC);
  _preset.scale_root = 0u;

  _preset.attack = 0.02f;
  _preset.decay = 0.25f;
  _preset.sustain = 0.72f;
  _preset.release = 0.22f;

  _preset.filter_type = static_cast<uint8_t>(FilterType::LOW_PASS);
  _preset.filter_cutoff = 0.85f;
  _preset.filter_resonance = 0.0f;
  _preset.filter_env_amount = 0.5f;

  _preset.lfo_target = static_cast<uint8_t>(LfoTarget::OFF);
  _preset.lfo_wave = static_cast<uint8_t>(LfoWave::SINE);
  _preset.lfo_rate = 0.30f;
  _preset.lfo_depth = 0.0f;

  _preset.drive = 0.0f;
  _preset.bitcrush = 0.0f;
  _preset.chorus_mix = 0.0f;
  _preset.delay_sync = static_cast<uint8_t>(QuantizeGrid::OFF);
  _preset.delay_ping_pong = 0u;
  _preset.delay_time = 0.35f;
  _preset.delay_feedback = 0.30f;
  _preset.delay_mix = 0.0f;
  _preset.reverb_room = 0.45f;
  _preset.reverb_damp = 0.40f;
  _preset.reverb_mix = 0.0f;

  _preset.master_volume = 0.80f;
  _preset.loop_volume = 0.85f;
  _preset.overdub_feedback = 0.95f;
  _preset.loop_speed = 1.0f;
  _preset.loop_reverse = 0u;
  _preset.loop_sync_bpm = 0u;

  _preset.bpm = 120.0f;
  _preset.swing = 0.0f;
  _preset.metronome_enabled = 0u;
  _preset.metronome_volume = 0.45f;
  _preset.note_quantize = static_cast<uint8_t>(QuantizeGrid::OFF);
  _preset.loop_quantize = static_cast<uint8_t>(QuantizeGrid::BAR);

  _preset.arp_mode = static_cast<uint8_t>(ArpMode::OFF);
  _preset.arp_rate = static_cast<uint8_t>(QuantizeGrid::STEP_16TH);
  _preset.arp_octaves = 1u;
  _preset.arp_latch = 0u;

  _preset.seq_length = 16u;
  _preset.seq_gate = 0.55f;
  _preset.seq_transpose = 0;

  _preset.drum_volume = 0.85f;
  _preset.drum_length = 16u;
  _preset.drum_send_to_fx = 0u;
  _preset.drum_mute_mask = 0u;
  for (uint8_t d = 0u; d < DRUM_TRACK_COUNT; ++d)
  {
    _preset.drum_track_vol[d] = DRUM_DEFAULT_VOL[d];
    _preset.drum_track_tune[d] = 0.5f;
    _preset.drum_track_decay[d] = DRUM_DEFAULT_DECAY[d];
  }

  _preset.pots_enabled = 0u;
  _preset.pot_bank = static_cast<uint8_t>(BANK_FILTER);
  _synth_preset_idx = 0u;
  _drum_preset_idx = 0u;
}

void SynthContext::applyBuiltInSynthPreset(uint8_t preset_idx)
{
  const uint8_t idx = static_cast<uint8_t>(preset_idx % SYNTH_PRESET_COUNT);
  _synth_preset_idx = idx;

  _preset.detune = 0.5f;
  _preset.pulse_width = 0.5f;
  _preset.sub_osc_level = 0.0f;
  _preset.noise_level = 0.0f;
  _preset.stereo_spread = 0.25f;
  _preset.glide = 0.0f;
  _preset.lfo_target = static_cast<uint8_t>(LfoTarget::OFF);
  _preset.lfo_wave = static_cast<uint8_t>(LfoWave::SINE);
  _preset.lfo_rate = 0.35f;
  _preset.lfo_depth = 0.0f;
  _preset.drive = 0.0f;
  _preset.bitcrush = 0.0f;
  _preset.chorus_mix = 0.0f;
  _preset.delay_mix = 0.0f;
  _preset.reverb_mix = 0.0f;
  _preset.mono_mode = 0u;

  if (idx == 0u)
  {
    _preset.wave_type = static_cast<uint8_t>(WaveType::SAW);
    _preset.filter_type = static_cast<uint8_t>(FilterType::LOW_PASS);
    _preset.filter_cutoff = 0.85f;
    _preset.filter_resonance = 0.0f;
    _preset.filter_env_amount = 0.5f;
    _preset.attack = 0.02f;
    _preset.decay = 0.25f;
    _preset.sustain = 0.75f;
    _preset.release = 0.20f;
  }
  else if (idx == 1u)
  {
    _preset.wave_type = static_cast<uint8_t>(WaveType::SUPERSAW);
    _preset.pulse_width = 0.45f;
    _preset.sub_osc_level = 0.25f;
    _preset.stereo_spread = 0.70f;
    _preset.filter_type = static_cast<uint8_t>(FilterType::LOW_PASS);
    _preset.filter_cutoff = 0.52f;
    _preset.filter_resonance = 0.12f;
    _preset.filter_env_amount = 0.62f;
    _preset.attack = 0.48f;
    _preset.decay = 0.55f;
    _preset.sustain = 0.80f;
    _preset.release = 0.58f;
    _preset.chorus_mix = 0.45f;
    _preset.reverb_room = 0.72f;
    _preset.reverb_damp = 0.45f;
    _preset.reverb_mix = 0.38f;
  }
  else if (idx == 2u)
  {
    _preset.wave_type = static_cast<uint8_t>(WaveType::SAW);
    _preset.sub_osc_level = 0.35f;
    _preset.mono_mode = 1u;
    _preset.glide = 0.28f;
    _preset.filter_type = static_cast<uint8_t>(FilterType::LOW_PASS);
    _preset.filter_cutoff = 0.30f;
    _preset.filter_resonance = 0.68f;
    _preset.filter_env_amount = 0.84f;
    _preset.attack = 0.01f;
    _preset.decay = 0.34f;
    _preset.sustain = 0.18f;
    _preset.release = 0.14f;
    _preset.drive = 0.32f;
  }
  else if (idx == 3u)
  {
    _preset.wave_type = static_cast<uint8_t>(WaveType::PULSE);
    _preset.pulse_width = 0.28f;
    _preset.stereo_spread = 0.45f;
    _preset.filter_type = static_cast<uint8_t>(FilterType::LOW_PASS);
    _preset.filter_cutoff = 0.38f;
    _preset.filter_resonance = 0.20f;
    _preset.filter_env_amount = 0.80f;
    _preset.attack = 0.0f;
    _preset.decay = 0.28f;
    _preset.sustain = 0.05f;
    _preset.release = 0.22f;
    _preset.delay_time = 0.34f;
    _preset.delay_feedback = 0.40f;
    _preset.delay_mix = 0.30f;
    _preset.delay_ping_pong = 1u;
  }
  else if (idx == 4u)
  {
    _preset.wave_type = static_cast<uint8_t>(WaveType::SQUARE);
    _preset.filter_type = static_cast<uint8_t>(FilterType::BYPASS);
    _preset.filter_cutoff = 1.0f;
    _preset.filter_resonance = 0.0f;
    _preset.filter_env_amount = 0.5f;
    _preset.attack = 0.0f;
    _preset.decay = 0.22f;
    _preset.sustain = 0.50f;
    _preset.release = 0.10f;
    _preset.bitcrush = 0.18f;
  }
  else if (idx == 5u)
  {
    _preset.wave_type = static_cast<uint8_t>(WaveType::SUPERSAW);
    _preset.pulse_width = 0.65f;
    _preset.stereo_spread = 0.85f;
    _preset.filter_type = static_cast<uint8_t>(FilterType::LOW_PASS);
    _preset.filter_cutoff = 0.78f;
    _preset.filter_resonance = 0.10f;
    _preset.filter_env_amount = 0.60f;
    _preset.attack = 0.03f;
    _preset.decay = 0.35f;
    _preset.sustain = 0.75f;
    _preset.release = 0.30f;
    _preset.chorus_mix = 0.35f;
    _preset.reverb_mix = 0.22f;
  }
  else if (idx == 6u)
  {
    _preset.wave_type = static_cast<uint8_t>(WaveType::TRIANGLE);
    _preset.sub_osc_level = 0.75f;
    _preset.mono_mode = 1u;
    _preset.glide = 0.22f;
    _preset.stereo_spread = 0.0f;
    _preset.filter_type = static_cast<uint8_t>(FilterType::LOW_PASS);
    _preset.filter_cutoff = 0.42f;
    _preset.filter_resonance = 0.05f;
    _preset.filter_env_amount = 0.5f;
    _preset.attack = 0.02f;
    _preset.decay = 0.30f;
    _preset.sustain = 0.85f;
    _preset.release = 0.22f;
    _preset.drive = 0.15f;
  }
  else
  {
    _preset.wave_type = static_cast<uint8_t>(WaveType::TRIANGLE);
    _preset.noise_level = 0.06f;
    _preset.stereo_spread = 0.50f;
    _preset.filter_type = static_cast<uint8_t>(FilterType::LOW_PASS);
    _preset.filter_cutoff = 0.68f;
    _preset.filter_resonance = 0.0f;
    _preset.filter_env_amount = 0.65f;
    _preset.attack = 0.02f;
    _preset.decay = 0.48f;
    _preset.sustain = 0.35f;
    _preset.release = 0.40f;
    _preset.chorus_mix = 0.25f;
    _preset.reverb_room = 0.58f;
    _preset.reverb_mix = 0.28f;
  }

  applyPresetToSynth();
}

void SynthContext::applyBuiltInDrumPreset(uint8_t preset_idx)
{
  const uint8_t idx = static_cast<uint8_t>(preset_idx % DRUM_PRESET_COUNT);
  _drum_preset_idx = idx;

  memset(_preset.drum_masks, 0, sizeof(_preset.drum_masks));
  memset(_preset.drum_accents, 0, sizeof(_preset.drum_accents));
  _preset.drum_mute_mask = 0u;
  _preset.drum_length = 16u;

  for (uint8_t d = 0u; d < DRUM_TRACK_COUNT; ++d)
  {
    _preset.drum_track_vol[d] = DRUM_DEFAULT_VOL[d];
    _preset.drum_track_tune[d] = 0.5f;
    _preset.drum_track_decay[d] = DRUM_DEFAULT_DECAY[d];
  }

  constexpr uint8_t K = 1u << static_cast<uint8_t>(DrumType::KICK);
  constexpr uint8_t S = 1u << static_cast<uint8_t>(DrumType::SNARE);
  constexpr uint8_t CH = 1u << static_cast<uint8_t>(DrumType::CLOSED_HAT);
  constexpr uint8_t OH = 1u << static_cast<uint8_t>(DrumType::OPEN_HAT);
  constexpr uint8_t CP = 1u << static_cast<uint8_t>(DrumType::CLAP);
  constexpr uint8_t TL = 1u << static_cast<uint8_t>(DrumType::TOM_LOW);
  constexpr uint8_t TH = 1u << static_cast<uint8_t>(DrumType::TOM_HIGH);
  constexpr uint8_t CB = 1u << static_cast<uint8_t>(DrumType::COWBELL);

  if (idx == 1u)
  {
    // House 909: чистий прямий 4/4, панчовий кік і відкритий хет на слабку долю
    const uint8_t pat[16]{
        K, 0u, OH, 0u, K | CP, 0u, OH, 0u,
        K, 0u, OH, 0u, K | CP, 0u, OH, CH};
    memcpy(_preset.drum_masks, pat, sizeof(pat));
    _preset.drum_accents[0] = K;
    _preset.drum_accents[4] = CP;
    _preset.drum_accents[12] = CP;
    _preset.drum_track_tune[0] = 0.58f;
    _preset.drum_track_decay[0] = 0.35f;
    _preset.drum_track_vol[0] = 1.0f;
    _preset.drum_track_decay[3] = 0.42f;
    _preset.drum_track_tune[4] = 0.55f;
    _preset.drum_track_decay[4] = 0.34f;
  }
  else if (idx == 2u)
  {
    // Trap 808: half-time (снейр на 3-й долі), довгий саб-кік 808 і швидкий хет-ролл
    const uint8_t pat[16]{
        K | CH, 0u, CH, 0u, CH, 0u, CH, 0u,
        S | CH, 0u, K, CH, CH, CH, K, CH};
    memcpy(_preset.drum_masks, pat, sizeof(pat));
    _preset.drum_accents[0] = K;
    _preset.drum_accents[8] = S;
    _preset.drum_accents[10] = K;
    _preset.drum_track_tune[0] = 0.34f;
    _preset.drum_track_decay[0] = 0.90f;
    _preset.drum_track_vol[0] = 1.0f;
    _preset.drum_track_tune[1] = 0.65f;
    _preset.drum_track_decay[1] = 0.25f;
    _preset.drum_track_decay[2] = 0.16f;
  }
  else if (idx == 3u)
  {
    // Funk Break: синкопований брейк із гост-нотами снейра
    const uint8_t pat[16]{
        K | CH, 0u, K, 0u, S | CH, 0u, 0u, S,
        0u, S, K | CH, 0u, S | CH, 0u, OH, 0u};
    memcpy(_preset.drum_masks, pat, sizeof(pat));
    _preset.drum_accents[0] = K;
    _preset.drum_accents[4] = S;
    _preset.drum_accents[12] = S;
    _preset.drum_track_tune[0] = 0.52f;
    _preset.drum_track_decay[0] = 0.30f;
    _preset.drum_track_tune[1] = 0.58f;
    _preset.drum_track_decay[1] = 0.32f;
    _preset.drum_track_vol[1] = 0.92f;
    _preset.drum_track_decay[3] = 0.30f;
  }
  else if (idx == 4u)
  {
    // Tribal Toms: перкусійний том-грув із ковбелом без снейра й хетів
    const uint8_t pat[16]{
        K | TL, 0u, TH, CB, 0u, TL, K, TH,
        TL, 0u, CB, TH, K, TL, TH, CB};
    memcpy(_preset.drum_masks, pat, sizeof(pat));
    _preset.drum_accents[0] = K | TL;
    _preset.drum_accents[3] = CB;
    _preset.drum_accents[6] = K;
    _preset.drum_accents[10] = CB;
    _preset.drum_accents[12] = K;
    _preset.drum_track_tune[5] = 0.42f;
    _preset.drum_track_decay[5] = 0.68f;
    _preset.drum_track_vol[5] = 0.95f;
    _preset.drum_track_tune[6] = 0.58f;
    _preset.drum_track_decay[6] = 0.58f;
    _preset.drum_track_vol[6] = 0.90f;
    _preset.drum_track_vol[7] = 0.78f;
    _preset.drum_track_decay[7] = 0.40f;
  }
  else if (idx == 5u)
  {
    // Minimal 3/4: 12-кроковий розріджений грув
    _preset.drum_length = 12u;
    const uint8_t pat[12]{
        K, 0u, CH, 0u, CP, 0u,
        0u, CH, K, 0u, OH, 0u};
    memcpy(_preset.drum_masks, pat, sizeof(pat));
    _preset.drum_accents[0] = K;
    _preset.drum_accents[4] = CP;
    _preset.drum_track_tune[0] = 0.44f;
    _preset.drum_track_decay[0] = 0.52f;
    _preset.drum_track_tune[4] = 0.45f;
    _preset.drum_track_decay[4] = 0.50f;
    _preset.drum_track_vol[4] = 0.68f;
    _preset.drum_track_decay[3] = 0.55f;
  }
  else if (idx == 6u)
  {
    // Retro 80s: об'ємний снейр+клеп і том-брейк у кінці такту
    const uint8_t pat[16]{
        K | CH, 0u, CH, 0u, S | CP, 0u, CH, 0u,
        K | CH, 0u, K | CH, 0u, S | CP, TH, TL, TL};
    memcpy(_preset.drum_masks, pat, sizeof(pat));
    _preset.drum_accents[4] = S | CP;
    _preset.drum_accents[12] = S | CP;
    _preset.drum_accents[13] = TH;
    _preset.drum_accents[14] = TL;
    _preset.drum_track_tune[1] = 0.42f;
    _preset.drum_track_decay[1] = 0.58f;
    _preset.drum_track_vol[1] = 0.95f;
    _preset.drum_track_decay[4] = 0.55f;
    _preset.drum_track_vol[4] = 0.82f;
    _preset.drum_track_tune[5] = 0.38f;
    _preset.drum_track_decay[5] = 0.55f;
    _preset.drum_track_tune[6] = 0.50f;
    _preset.drum_track_decay[6] = 0.48f;
  }

  if (_drum_cursor_step >= _preset.drum_length)
    _drum_cursor_step = 0u;

  _synth.setDrumLength(_preset.drum_length);
  for (uint8_t d = 0u; d < DRUM_TRACK_COUNT; ++d)
  {
    const DrumType dt = static_cast<DrumType>(d);
    _synth.setDrumTrackVolume(dt, _preset.drum_track_vol[d]);
    _synth.setDrumTrackTune(dt, _preset.drum_track_tune[d]);
    _synth.setDrumTrackDecay(dt, _preset.drum_track_decay[d]);
    _synth.setDrumTrackMute(dt, false);
  }

  syncDrumsToSynth();

  const LooperState l_state = _synth.getLooperState();
  if (!_seq_playing && l_state != LooperState::PLAYING && l_state != LooperState::OVERDUBBING)
    _synth.resetTransport();
}

void SynthContext::applyPresetToSynth()
{
  _synth.setWaveType(static_cast<WaveType>(_preset.wave_type));
  _synth.setOctaveShift(_preset.octave_shift);
  _synth.setDetune(_preset.detune);
  _synth.setPulseWidth(_preset.pulse_width);
  _synth.setSubOscLevel(_preset.sub_osc_level);
  _synth.setNoiseLevel(_preset.noise_level);
  _synth.setStereoSpread(_preset.stereo_spread);
  _synth.setMonoMode(_preset.mono_mode != 0u);
  _synth.setGlide(_preset.glide);
  _synth.setScale(static_cast<ScaleType>(_preset.scale_type), _preset.scale_root);

  _synth.setAttack(_preset.attack);
  _synth.setDecay(_preset.decay);
  _synth.setSustain(_preset.sustain);
  _synth.setRelease(_preset.release);

  _synth.setFilterType(static_cast<FilterType>(_preset.filter_type));
  _synth.setFilterCutoff(_preset.filter_cutoff);
  _synth.setFilterResonance(_preset.filter_resonance);
  _synth.setFilterEnvAmount(_preset.filter_env_amount);

  _synth.setLfoTarget(static_cast<LfoTarget>(_preset.lfo_target));
  _synth.setLfoWave(static_cast<LfoWave>(_preset.lfo_wave));
  _synth.setLfoRate(_preset.lfo_rate);
  _synth.setLfoDepth(_preset.lfo_depth);

  _synth.setDrive(_preset.drive);
  _synth.setBitcrush(_preset.bitcrush);
  _synth.setChorusMix(_preset.chorus_mix);
  _synth.setDelaySync(static_cast<QuantizeGrid>(_preset.delay_sync));
  _synth.setDelayPingPong(_preset.delay_ping_pong != 0u);
  _synth.setDelayTime(_preset.delay_time);
  _synth.setDelayFeedback(_preset.delay_feedback);
  _synth.setDelayMix(_preset.delay_mix);
  _synth.setReverbRoomSize(_preset.reverb_room);
  _synth.setReverbDamping(_preset.reverb_damp);
  _synth.setReverbMix(_preset.reverb_mix);

  _synth.setMasterVolume(_preset.master_volume);
  _synth.setLoopVolume(_preset.loop_volume);
  _synth.setOverdubFeedback(_preset.overdub_feedback);
  _synth.setLoopSpeed(_preset.loop_speed);
  _synth.setLoopReverse(_preset.loop_reverse != 0u);
  _synth.setLoopSyncToBpm(_preset.loop_sync_bpm != 0u);

  _synth.setBpm(_preset.bpm);
  _synth.setSwing(_preset.swing);
  _synth.setMetronome(_preset.metronome_enabled != 0u);
  _synth.setMetronomeVolume(_preset.metronome_volume);
  _synth.setNoteQuantize(static_cast<QuantizeGrid>(_preset.note_quantize));
  _synth.setLoopQuantize(static_cast<QuantizeGrid>(_preset.loop_quantize));

  _synth.setArpMode(static_cast<ArpMode>(_preset.arp_mode));
  _synth.setArpRate(static_cast<QuantizeGrid>(_preset.arp_rate));
  _synth.setArpOctaves(_preset.arp_octaves);
  _synth.setArpLatch(_preset.arp_latch != 0u);

  _synth.setSeqLength(_preset.seq_length);
  _synth.setSeqGate(_preset.seq_gate);
  _synth.setSeqTranspose(_preset.seq_transpose);

  _synth.setDrumVolume(_preset.drum_volume);
  _synth.setDrumLength(_preset.drum_length);
  _synth.setDrumSendToFx(_preset.drum_send_to_fx != 0u);
  for (uint8_t d = 0u; d < DRUM_TRACK_COUNT; ++d)
  {
    const DrumType dt = static_cast<DrumType>(d);
    _synth.setDrumTrackVolume(dt, _preset.drum_track_vol[d]);
    _synth.setDrumTrackTune(dt, _preset.drum_track_tune[d]);
    _synth.setDrumTrackDecay(dt, _preset.drum_track_decay[d]);
    _synth.setDrumTrackMute(dt, (_preset.drum_mute_mask & (1u << d)) != 0u);
  }

  syncSequencerToSynth();
  syncDrumsToSynth();
}

void SynthContext::syncSequencerToSynth()
{
  _synth.clearSeq();
  for (uint8_t step = 0u; step < SEQ_MAX_STEPS; ++step)
  {
    const uint8_t count = _preset.seq_counts[step];
    if (count == 0u)
      continue;

    const bool accent = _preset.seq_accents[step] != 0u;
    _synth.setSeqStep(step, _preset.seq_notes[step][0], accent);

    for (uint8_t n = 1u; n < count && n < SEQ_MAX_POLY; ++n)
      _synth.toggleSeqStepNote(step, _preset.seq_notes[step][n]);

    _synth.setSeqStepSlide(step, _preset.seq_slides[step] != 0u);
  }
}

void SynthContext::syncDrumsToSynth()
{
  _synth.clearDrumPattern();
  for (uint8_t step = 0u; step < SEQ_MAX_STEPS; ++step)
  {
    const uint8_t mask = _preset.drum_masks[step];
    if (mask == 0u)
      continue;

    const uint8_t acc_mask = _preset.drum_accents[step];
    for (uint8_t d = 0u; d < DRUM_TRACK_COUNT; ++d)
    {
      const uint8_t bit = static_cast<uint8_t>(1u << d);
      if ((mask & bit) != 0u)
        _synth.setDrumStep(step, static_cast<DrumType>(d), true, (acc_mask & bit) != 0u);
    }
  }
}

void SynthContext::syncDrumsFromSynth()
{
  for (uint8_t step = 0u; step < SEQ_MAX_STEPS; ++step)
  {
    _preset.drum_masks[step] = _synth.getDrumStepMask(step);
    _preset.drum_accents[step] = _synth.getDrumStepAccentMask(step);
  }
}

bool SynthContext::ensureSynthDir()
{
  if (!_fs.isMounted())
    return false;

  if (!_fs.dirExistSilently(STR_MUSIC_DIR) && !_fs.createDir(STR_MUSIC_DIR))
    return false;

  if (!_fs.dirExistSilently(STR_SYNTH_DIR) && !_fs.createDir(STR_SYNTH_DIR))
    return false;

  return true;
}

bool SynthContext::savePreset(const String& name)
{
  if (!ensureSynthDir())
    return false;

  syncDrumsFromSynth();

  String path = STR_SYNTH_DIR;
  path += "/";
  path += name;
  if (!hasExtensionIgnoreCase(path, STR_EXT_SYN))
    path += STR_EXT_SYN;

  _preset.magic = PRESET_MAGIC;
  _preset.version = PRESET_VERSION;

  const size_t written = _fs.writeFile(path.c_str(), &_preset, sizeof(_preset));
  return written == sizeof(_preset);
}

bool SynthContext::loadPreset(const String& filename)
{
  if (!_fs.isMounted())
    return false;

  String path = STR_SYNTH_DIR;
  path += "/";
  path += filename;

  if (!_fs.fileExistSilently(path.c_str()))
    return false;

  SynthPreset temp{};
  const size_t read_bytes = _fs.readFile(path.c_str(), &temp, sizeof(temp));
  if (read_bytes != sizeof(temp) || temp.magic != PRESET_MAGIC || temp.version != PRESET_VERSION)
    return false;

  if (temp.wave_type >= WAVE_TYPE_COUNT)
    temp.wave_type = 0u;
  if (temp.octave_shift < -3)
    temp.octave_shift = -3;
  else if (temp.octave_shift > 3)
    temp.octave_shift = 3;
  if (temp.scale_type >= SCALE_TYPE_COUNT)
    temp.scale_type = 0u;
  temp.scale_root = static_cast<uint8_t>(temp.scale_root % 12u);
  if (temp.filter_type >= FILTER_TYPE_COUNT)
    temp.filter_type = 0u;
  if (temp.lfo_target >= LFO_TARGET_COUNT)
    temp.lfo_target = 0u;
  if (temp.lfo_wave >= LFO_WAVE_COUNT)
    temp.lfo_wave = 0u;
  if (temp.delay_sync >= QUANT_GRID_COUNT)
    temp.delay_sync = 0u;
  if (temp.note_quantize >= QUANT_GRID_COUNT)
    temp.note_quantize = 0u;
  if (temp.loop_quantize >= QUANT_GRID_COUNT)
    temp.loop_quantize = 0u;
  if (temp.arp_mode >= ARP_MODE_COUNT)
    temp.arp_mode = 0u;
  if (temp.arp_rate < static_cast<uint8_t>(QuantizeGrid::STEP_16TH) || temp.arp_rate > static_cast<uint8_t>(QuantizeGrid::BEAT))
    temp.arp_rate = static_cast<uint8_t>(QuantizeGrid::STEP_16TH);
  if (temp.arp_octaves < 1u || temp.arp_octaves > 3u)
    temp.arp_octaves = 1u;
  if (temp.seq_length < 1u || temp.seq_length > SEQ_MAX_STEPS)
    temp.seq_length = 16u;
  if (temp.seq_transpose < -24)
    temp.seq_transpose = -24;
  else if (temp.seq_transpose > 24)
    temp.seq_transpose = 24;
  if (temp.drum_length < 1u || temp.drum_length > SEQ_MAX_STEPS)
    temp.drum_length = 16u;
  if (temp.pot_bank >= BANK_COUNT)
    temp.pot_bank = 0u;
  if (std::isnan(temp.bpm) || temp.bpm < MIN_BPM || temp.bpm > MAX_BPM)
    temp.bpm = 120.0f;
  if (std::isnan(temp.loop_speed) || temp.loop_speed < MIN_LOOP_SPEED || temp.loop_speed > MAX_LOOP_SPEED)
    temp.loop_speed = 1.0f;

  for (uint8_t s = 0u; s < SEQ_MAX_STEPS; ++s)
  {
    if (temp.seq_counts[s] > SEQ_MAX_POLY)
      temp.seq_counts[s] = SEQ_MAX_POLY;
    for (uint8_t n = 0u; n < temp.seq_counts[s]; ++n)
    {
      if (temp.seq_notes[s][n] > 127u)
        temp.seq_notes[s][n] = 60u;
    }
  }

  _preset = temp;
  applyPresetToSynth();
  return true;
}

// -----------------------------------------------------------------------------------------------------------------------
// Фоновий WAV I/O лупера
// -----------------------------------------------------------------------------------------------------------------------

void SynthContext::startWavIoTask(const String& full_path, bool is_export, bool overlay)
{
  if (_io_busy || _synth.isLoopIoBusy())
  {
    showToast(STR_ERR_IO_BUSY);
    return;
  }

  if (!ensureSynthDir())
  {
    showToast(STR_ERR_NO_SD);
    return;
  }

  if (!_io_done_sem || xSemaphoreTake(_io_done_sem, 0) != pdTRUE)
  {
    showToast(STR_ERR_IO_BUSY);
    return;
  }

  _io_path = full_path;
  _io_export = is_export;
  _io_overlay = overlay;
  _io_busy = true;

  showToast(is_export ? STR_MSG_EXPORTING : STR_MSG_IMPORTING);

  const BaseType_t created = xTaskCreatePinnedToCore(__wavIoTask, "synth_wav_io", 4096u, this, 2, &_io_task_handle, 0);
  if (created != pdPASS)
  {
    _io_busy = false;
    xSemaphoreGive(_io_done_sem);
    showToast(STR_MSG_IO_FAIL);
  }
}

void SynthContext::__wavIoTask(void* arg)
{
  SynthContext* self = static_cast<SynthContext*>(arg);

  bool ok = false;
  if (self->_io_export)
    ok = self->_synth.saveLoopToWav(self->_io_path.c_str());
  else
    ok = self->_synth.loadLoopFromWav(self->_io_path.c_str(), self->_io_overlay, 1.0f, true);

  self->_io_busy = false;

  if (!self->_is_exiting)
  {
    const bool was_export = self->_io_export;
    self->post([self, ok, was_export]()
               {
      if (ok)
        self->showToast(was_export ? STR_MSG_SAVED : STR_MSG_LOADED);
      else
        self->showToast(STR_MSG_IO_FAIL); });
  }

  if (self->_io_done_sem)
    xSemaphoreGive(self->_io_done_sem);

  self->_io_task_handle = nullptr;
  vTaskDelete(nullptr);
}

// -----------------------------------------------------------------------------------------------------------------------
// Потенціометри (GPIO 12, 13, 14) із згладжуванням та soft takeover
// -----------------------------------------------------------------------------------------------------------------------

void SynthContext::pollPotentiometers()
{
  const unsigned long now = millis();
  if (now - _pot_poll_ts < POT_POLL_MS)
    return;

  _pot_poll_ts = now;

  for (uint8_t i = 0u; i < POT_COUNT; ++i)
  {
    uint32_t sum = 0u;
    for (uint8_t s = 0u; s < POT_OVERSAMPLE; ++s)
      sum += static_cast<uint32_t>(analogRead(POT_PINS[i]));

    const uint16_t avg_raw = static_cast<uint16_t>(sum / POT_OVERSAMPLE);
    const float norm = _synth.normalizeAdc(avg_raw, 4095u);

    if (!_pots_inited)
    {
      _pot_filtered[i] = norm;
      _pot_anchor[i] = norm;
      _pot_latched[i] = false;
      continue;
    }

    _pot_filtered[i] = _pot_filtered[i] * (1.0f - POT_EMA_ALPHA) + norm * POT_EMA_ALPHA;

    if (!_pot_latched[i])
    {
      if (fabsf(_pot_filtered[i] - _pot_anchor[i]) >= POT_PICKUP_DELTA)
      {
        _pot_latched[i] = true;
        _pot_applied[i] = _pot_filtered[i];
        applyPotValue(i, _pot_filtered[i]);
      }
      continue;
    }

    if (fabsf(_pot_filtered[i] - _pot_applied[i]) >= POT_DEADBAND)
    {
      _pot_applied[i] = _pot_filtered[i];
      applyPotValue(i, _pot_filtered[i]);
    }
  }

  _pots_inited = true;
}

void SynthContext::applyPotValue(uint8_t pot_idx, float norm)
{
  const float v = clampNorm(norm);

  switch (static_cast<PotBank>(_preset.pot_bank))
  {
    case BANK_FILTER:
      if (pot_idx == 0u)
      {
        _preset.filter_cutoff = v;
        _synth.setFilterCutoff(v);
      }
      else if (pot_idx == 1u)
      {
        _preset.filter_resonance = v;
        _synth.setFilterResonance(v);
      }
      else
      {
        _preset.filter_env_amount = v;
        _synth.setFilterEnvAmount(v);
      }
      break;

    case BANK_ADSR:
      if (pot_idx == 0u)
      {
        _preset.attack = v;
        _synth.setAttack(v);
      }
      else if (pot_idx == 1u)
      {
        _preset.decay = v;
        _synth.setDecay(v);
      }
      else
      {
        _preset.release = v;
        _synth.setRelease(v);
      }
      break;

    case BANK_LFO_OSC:
      if (pot_idx == 0u)
      {
        _preset.lfo_rate = v;
        _synth.setLfoRate(v);
      }
      else if (pot_idx == 1u)
      {
        _preset.lfo_depth = v;
        _synth.setLfoDepth(v);
      }
      else
      {
        _preset.pulse_width = v;
        _synth.setPulseWidth(v);
      }
      break;

    case BANK_FX:
      if (pot_idx == 0u)
      {
        _preset.drive = v;
        _synth.setDrive(v);
      }
      else if (pot_idx == 1u)
      {
        _preset.delay_mix = v;
        _synth.setDelayMix(v);
      }
      else
      {
        _preset.reverb_mix = v;
        _synth.setReverbMix(v);
      }
      break;

    case BANK_MIX:
      if (pot_idx == 0u)
      {
        _preset.master_volume = v;
        _synth.setMasterVolume(v);
      }
      else if (pot_idx == 1u)
      {
        _preset.loop_volume = v;
        _synth.setLoopVolume(v);
      }
      else
      {
        _preset.chorus_mix = v;
        _synth.setChorusMix(v);
      }
      break;

    case BANK_SPEED_DRUM:
      if (pot_idx == 0u)
      {
        _preset.bpm = MIN_BPM + (MAX_BPM - MIN_BPM) * v;
        _synth.setBpm(_preset.bpm);
      }
      else if (pot_idx == 1u)
      {
        _synth.setLoopSpeedNorm(v);
        _preset.loop_speed = _synth.getLoopSpeed();
      }
      else
      {
        _preset.drum_volume = v;
        _synth.setDrumVolume(v);
      }
      break;

    default:
      break;
  }
}

void SynthContext::cyclePotBank()
{
  _preset.pot_bank = static_cast<uint8_t>((_preset.pot_bank + 1u) % BANK_COUNT);
  for (uint8_t i = 0u; i < POT_COUNT; ++i)
  {
    _pot_latched[i] = false;
    _pot_anchor[i] = _pot_filtered[i];
  }
}

void SynthContext::triggerSmartLooper()
{
  const LooperState state = _synth.getLooperState();
  switch (state)
  {
    case LooperState::EMPTY:
    case LooperState::STOPPED:
      _synth.startLoopRecord();
      break;

    case LooperState::RECORDING:
      _synth.stopLoopRecord();
      break;

    case LooperState::PLAYING:
      _synth.startOverdub();
      break;

    case LooperState::OVERDUBBING:
      _synth.stopOverdub();
      break;
  }
}

void SynthContext::adjustLoopSpeed(int8_t dir, bool fine)
{
  const float prev = _preset.loop_speed;
  const float delta = (fine ? 0.01f : 0.05f) * static_cast<float>(dir);
  float next = prev + delta;

  if ((prev < 1.0f && next > 1.0f) || (prev > 1.0f && next < 1.0f) || fabsf(next - 1.0f) < 0.005f)
    next = 1.0f;

  if (next < MIN_LOOP_SPEED)
    next = MIN_LOOP_SPEED;
  else if (next > MAX_LOOP_SPEED)
    next = MAX_LOOP_SPEED;

  _preset.loop_speed = next;
  _synth.setLoopSpeed(next);
}

// -----------------------------------------------------------------------------------------------------------------------
// Екрани GUI
// -----------------------------------------------------------------------------------------------------------------------

void SynthContext::clearWidgetPtrs()
{
  _osc_info_lbl = nullptr;
  _mod_info_lbl = nullptr;
  _clock_info_lbl = nullptr;
  _loop_info_lbl = nullptr;
  _loop_prog_bar = nullptr;
  _seq_bar_lbl = nullptr;
  _pots_info_lbl = nullptr;
  _seq_step_info_lbl = nullptr;
  _seq_grid_lbl = nullptr;
  _seq_notes_lbl = nullptr;
  _drum_info_lbl = nullptr;
  _drum_grid_lbl = nullptr;
  _drum_tracks_lbl = nullptr;
  _context_menu = nullptr;
  _settings_menu = nullptr;
  _file_menu = nullptr;
  _name_tb = nullptr;
}

void SynthContext::addHintLabel(const String& text, uint8_t lines)
{
  Label* hint_lbl = new Label(ID_HINT_LBL);
  getLayout()->addWidget(hint_lbl);
  hint_lbl->setText(text);
  hint_lbl->setFont(font_6x12);
  hint_lbl->setWidth(UI_WIDTH - DISPLAY_PADDING * 2u);
  hint_lbl->setMultiline(true);
  hint_lbl->setHeight(hint_lbl->getCharHgt() * lines);
  hint_lbl->setPos(DISPLAY_PADDING, UI_HEIGHT - hint_lbl->getHeight() - 2u);
  hint_lbl->setBackColor(getLayout()->getBackColor());
  hint_lbl->setTextColor(COLOR_TEXT_DIM);
}

void SynthContext::showErrTmpl(const String& msg)
{
  clearWidgetPtrs();
  _view_mode = VIEW_ERR;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  Label* err_lbl = new Label(ID_ERR_LBL);
  layout->addWidget(err_lbl);
  err_lbl->setText(msg);
  err_lbl->setFont(font_10x20);
  err_lbl->setWidth(UI_WIDTH - DISPLAY_PADDING * 2u);
  err_lbl->setMultiline(true);
  err_lbl->setHeight(err_lbl->getCharHgt() * 4u);
  err_lbl->setPos(DISPLAY_PADDING, getCenterY(err_lbl));
  err_lbl->setBackColor(layout->getBackColor());
  err_lbl->setTextColor(COLOR_RED);
  err_lbl->setAlign(IWidget::ALIGN_CENTER);
}

void SynthContext::showMainTmpl()
{
  clearWidgetPtrs();
  _view_mode = VIEW_MAIN;
  _return_to_menu = false;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  const uint16_t content_w = UI_WIDTH - DISPLAY_PADDING * 2u;

  Label* header = WidgetCreator::getWindowHeader(ID_HEADER_LBL, STR_TITLE_SYNTH);
  layout->addWidget(header);
  uint16_t y = header->getBottomYPos() + 4u;

  _osc_info_lbl = new Label(ID_OSC_INFO_LBL);
  layout->addWidget(_osc_info_lbl);
  _osc_info_lbl->setFont(font_8x13);
  _osc_info_lbl->setWidth(content_w);
  _osc_info_lbl->setHeight(_osc_info_lbl->getCharHgt() + 6u);
  _osc_info_lbl->setPos(DISPLAY_PADDING, y);
  _osc_info_lbl->setBackColor(COLOR_PANEL_DARK);
  _osc_info_lbl->setTextColor(COLOR_ACCENT_CYAN);
  _osc_info_lbl->setHPadding(4u);
  _osc_info_lbl->setGravity(IWidget::GRAVITY_CENTER);
  _osc_info_lbl->setCornerRadius(3u);
  y = _osc_info_lbl->getBottomYPos() + 4u;

  _mod_info_lbl = new Label(ID_MOD_INFO_LBL);
  layout->addWidget(_mod_info_lbl);
  _mod_info_lbl->setFont(font_8x13);
  _mod_info_lbl->setWidth(content_w);
  _mod_info_lbl->setHeight(_mod_info_lbl->getCharHgt() + 6u);
  _mod_info_lbl->setPos(DISPLAY_PADDING, y);
  _mod_info_lbl->setBackColor(COLOR_PANEL_DARK);
  _mod_info_lbl->setTextColor(COLOR_WHITE);
  _mod_info_lbl->setHPadding(4u);
  _mod_info_lbl->setGravity(IWidget::GRAVITY_CENTER);
  _mod_info_lbl->setCornerRadius(3u);
  y = _mod_info_lbl->getBottomYPos() + 4u;

  _clock_info_lbl = new Label(ID_CLOCK_INFO_LBL);
  layout->addWidget(_clock_info_lbl);
  _clock_info_lbl->setFont(font_8x13);
  _clock_info_lbl->setWidth(content_w);
  _clock_info_lbl->setHeight(_clock_info_lbl->getCharHgt() + 6u);
  _clock_info_lbl->setPos(DISPLAY_PADDING, y);
  _clock_info_lbl->setBackColor(COLOR_PANEL_DARK);
  _clock_info_lbl->setTextColor(COLOR_ACCENT_AMBER);
  _clock_info_lbl->setHPadding(4u);
  _clock_info_lbl->setGravity(IWidget::GRAVITY_CENTER);
  _clock_info_lbl->setCornerRadius(3u);
  y = _clock_info_lbl->getBottomYPos() + 4u;

  _loop_info_lbl = new Label(ID_LOOP_INFO_LBL);
  layout->addWidget(_loop_info_lbl);
  _loop_info_lbl->setFont(font_8x13);
  _loop_info_lbl->setWidth(content_w);
  _loop_info_lbl->setHeight(_loop_info_lbl->getCharHgt() + 4u);
  _loop_info_lbl->setPos(DISPLAY_PADDING, y);
  _loop_info_lbl->setBackColor(layout->getBackColor());
  _loop_info_lbl->setTextColor(COLOR_WHITE);
  _loop_info_lbl->setHPadding(2u);
  y = _loop_info_lbl->getBottomYPos() + 2u;

  _loop_prog_bar = new ProgressBar(ID_LOOP_PROG_BAR);
  layout->addWidget(_loop_prog_bar);
  _loop_prog_bar->setPos(DISPLAY_PADDING, y);
  _loop_prog_bar->setWidth(content_w);
  _loop_prog_bar->setHeight(10u);
  _loop_prog_bar->setBackColor(COLOR_PANEL_DARK);
  _loop_prog_bar->setProgressColor(COLOR_ACCENT_PLAY);
  _loop_prog_bar->setCornerRadius(3u);
  _loop_prog_bar->setMax(LOOP_PROG_MAX);
  _loop_prog_bar->setProgress(1u);
  y = _loop_prog_bar->getBottomYPos() + 4u;

  _seq_bar_lbl = new Label(ID_SEQ_BAR_LBL);
  layout->addWidget(_seq_bar_lbl);
  _seq_bar_lbl->setFont(font_6x12);
  _seq_bar_lbl->setWidth(content_w);
  _seq_bar_lbl->setHeight(_seq_bar_lbl->getCharHgt() + 6u);
  _seq_bar_lbl->setPos(DISPLAY_PADDING, y);
  _seq_bar_lbl->setBackColor(COLOR_PANEL_DARK);
  _seq_bar_lbl->setTextColor(COLOR_WHITE);
  _seq_bar_lbl->setAlign(IWidget::ALIGN_CENTER);
  _seq_bar_lbl->setGravity(IWidget::GRAVITY_CENTER);
  _seq_bar_lbl->setCornerRadius(3u);
  y = _seq_bar_lbl->getBottomYPos() + 4u;

  _pots_info_lbl = new Label(ID_POTS_INFO_LBL);
  layout->addWidget(_pots_info_lbl);
  _pots_info_lbl->setFont(font_6x12);
  _pots_info_lbl->setWidth(content_w);
  _pots_info_lbl->setHeight(_pots_info_lbl->getCharHgt() + 6u);
  _pots_info_lbl->setPos(DISPLAY_PADDING, y);
  _pots_info_lbl->setBackColor(COLOR_PANEL_DARK);
  _pots_info_lbl->setTextColor(COLOR_LIGHTGREY);
  _pots_info_lbl->setHPadding(4u);
  _pots_info_lbl->setGravity(IWidget::GRAVITY_CENTER);
  _pots_info_lbl->setCornerRadius(3u);

  addHintLabel(STR_HINT_MAIN, 2u);

  _last_looper_state = 0xFFu;
  refreshMainUi();
}

void SynthContext::refreshMainUi()
{
  const uint8_t voices = _synth.getActiveVoiceCount();
  const uint8_t beat = _synth.getCurrentBeat();
  const uint8_t cur_step = _synth.getCurrentSeqStep();
  const uint8_t cur_drum = _synth.getCurrentDrumStep();
  const uint8_t peak_pct = static_cast<uint8_t>(_synth.getOutputPeakLevel() * 100.0f + 0.5f);
  const LooperState l_state = _synth.getLooperState();

  String osc_str = WAVE_NAMES[_preset.wave_type];
  osc_str += " | OCT:";
  if (_preset.octave_shift > 0)
    osc_str += "+";
  osc_str += _preset.octave_shift;
  osc_str += " | ";
  osc_str += (_preset.mono_mode ? "MONO" : "POLY");
  osc_str += " | ";
  osc_str += SCALE_NAMES[_preset.scale_type];
  osc_str += "(";
  osc_str += NOTE_NAMES[_preset.scale_root % 12u];
  osc_str += ")";
  _osc_info_lbl->setText(osc_str);

  String mod_str = "FLT:";
  mod_str += FILTER_NAMES[_preset.filter_type];
  mod_str += " ";
  mod_str += static_cast<uint16_t>(_preset.filter_cutoff * 100.0f + 0.5f);
  mod_str += "% | ARP:";
  mod_str += ARP_NAMES[_preset.arp_mode];
  mod_str += " | DRM:";
  mod_str += (_drum_playing ? "ON" : "OFF");
  _mod_info_lbl->setText(mod_str);

  String clk_str = "BPM:";
  clk_str += static_cast<uint16_t>(_preset.bpm + 0.5f);
  clk_str += " [";
  for (uint8_t b = 0u; b < 4u; ++b)
    clk_str += (b == beat ? "*" : ".");
  clk_str += "] ";
  if (_preset.metronome_enabled)
    clk_str += "M ";
  clk_str += "V:";
  clk_str += voices;
  clk_str += "/8 PK:";
  clk_str += peak_pct;
  clk_str += "%";
  _clock_info_lbl->setText(clk_str);

  const uint32_t dur_ms = _synth.getLoopDurationMs();
  String loop_str = "LOOP:";
  loop_str += LOOPER_NAMES[static_cast<uint8_t>(l_state)];
  if (_synth.isLoopQuantizePending())
    loop_str += "[W]";
  if (_io_busy)
    loop_str += "[IO]";
  loop_str += " ";
  loop_str += String(_preset.loop_speed, 2);
  loop_str += "x";
  if (_preset.loop_reverse)
    loop_str += "R";
  if (_preset.loop_sync_bpm)
    loop_str += "S";
  loop_str += " ";
  loop_str += String(static_cast<float>(dur_ms) / 1000.0f, 1);
  loop_str += "s";
  _loop_info_lbl->setText(loop_str);

  if (static_cast<uint8_t>(l_state) != _last_looper_state)
  {
    _last_looper_state = static_cast<uint8_t>(l_state);
    if (l_state == LooperState::RECORDING || l_state == LooperState::OVERDUBBING)
      _loop_prog_bar->setProgressColor(COLOR_ACCENT_REC);
    else if (l_state == LooperState::PLAYING)
      _loop_prog_bar->setProgressColor(COLOR_ACCENT_PLAY);
    else
      _loop_prog_bar->setProgressColor(COLOR_LIGHTGREY);
  }

  uint32_t prog = static_cast<uint32_t>(_synth.getLoopProgress() * static_cast<float>(LOOP_PROG_MAX));
  if (prog < 1u)
    prog = 1u;
  if (prog > LOOP_PROG_MAX)
    prog = LOOP_PROG_MAX;
  _loop_prog_bar->setProgress(prog);

  String seq_str;
  if (!_seq_playing && _drum_playing)
  {
    seq_str = _drum_recording ? "DRM REC: " : "DRM RUN: ";
    const uint8_t vis_steps = (_preset.drum_length < SEQ_PAGE_STEPS) ? _preset.drum_length : SEQ_PAGE_STEPS;
    const uint8_t page_offset = (cur_drum >= SEQ_PAGE_STEPS) ? SEQ_PAGE_STEPS : 0u;
    for (uint8_t i = 0u; i < vis_steps; ++i)
    {
      const uint8_t step_idx = page_offset + i;
      if (step_idx >= _preset.drum_length)
        break;

      const bool active = (step_idx == cur_drum);
      const bool has_hit = (_synth.getDrumStepMask(step_idx) != 0u);
      if (active)
        seq_str += has_hit ? "#" : "^";
      else
        seq_str += has_hit ? "o" : ".";

      if ((i & 3u) == 3u && i + 1u < vis_steps)
        seq_str += " ";
    }
  }
  else
  {
    seq_str = _seq_playing ? (_seq_recording ? "SEQ REC: " : "SEQ RUN: ") : "SEQ STP: ";
    const uint8_t vis_steps = (_preset.seq_length < SEQ_PAGE_STEPS) ? _preset.seq_length : SEQ_PAGE_STEPS;
    const uint8_t page_offset = (cur_step >= SEQ_PAGE_STEPS) ? SEQ_PAGE_STEPS : 0u;
    for (uint8_t i = 0u; i < vis_steps; ++i)
    {
      const uint8_t step_idx = page_offset + i;
      if (step_idx >= _preset.seq_length)
        break;

      const bool active = _seq_playing && (step_idx == cur_step);
      const bool has_note = _synth.getSeqStepNoteCount(step_idx) > 0u;
      if (active)
        seq_str += has_note ? "#" : "^";
      else
        seq_str += has_note ? "o" : ".";

      if ((i & 3u) == 3u && i + 1u < vis_steps)
        seq_str += " ";
    }
  }
  _seq_bar_lbl->setText(seq_str);

  String pot_str = "POTS[";
  pot_str += POT_BANK_NAMES[_preset.pot_bank];
  pot_str += "]: ";
  if (!_preset.pots_enabled)
  {
    pot_str += "OFF (F12-увімк)";
  }
  else
  {
    pot_str += "1:";
    pot_str += static_cast<uint16_t>(_pot_filtered[0] * 100.0f + 0.5f);
    pot_str += "% 2:";
    pot_str += static_cast<uint16_t>(_pot_filtered[1] * 100.0f + 0.5f);
    pot_str += "% 3:";
    pot_str += static_cast<uint16_t>(_pot_filtered[2] * 100.0f + 0.5f);
    pot_str += "%";
  }
  _pots_info_lbl->setText(pot_str);
}

// -----------------------------------------------------------------------------------------------------------------------
// Повноекранне меню налаштувань (окремий макет із збереженням фокусу)
// -----------------------------------------------------------------------------------------------------------------------

void SynthContext::showContextMenu(bool restore_focus)
{
  clearWidgetPtrs();
  _view_mode = VIEW_CONTEXT_MENU;
  _synth.allNotesOff();

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  Label* header = WidgetCreator::getWindowHeader(ID_HEADER_LBL, STR_TITLE_MENU);
  layout->addWidget(header);

  _context_menu = new FixedMenu(ID_C_MENU);
  layout->addWidget(_context_menu);
  _context_menu->setBackColor(COLOR_MAIN_BACK);
  _context_menu->setWidth(UI_WIDTH - DISPLAY_PADDING * 2u);
  _context_menu->setHeight(UI_HEIGHT - header->getBottomYPos() - 28u);
  _context_menu->setItemHeight(24u);
  _context_menu->setItemsSpacing(2u);
  _context_menu->setPos(DISPLAY_PADDING, header->getBottomYPos() + 4u);
  _context_menu->setLooped(true);

  for (const CMenuEntry& entry : CONTEXT_MENU_ENTRIES)
  {
    MenuItem* item = WidgetCreator::getMenuItem(entry.id);
    _context_menu->addItem(item);
    Label* lbl = WidgetCreator::getItemLabel(entry.title, font_unifont);
    lbl->setHPadding(4u);
    item->setLabel(lbl);
  }

  if (restore_focus && _last_cmenu_focus < _context_menu->getSize())
    _context_menu->setCurrFocusPos(_last_cmenu_focus);
  else
    _last_cmenu_focus = 0u;

  addHintLabel(STR_HINT_CMENU, 1u);
}

// -----------------------------------------------------------------------------------------------------------------------
// Меню налаштувань параметрів
// -----------------------------------------------------------------------------------------------------------------------

void SynthContext::showSettingsTmpl(SettingsCategory cat)
{
  clearWidgetPtrs();
  _view_mode = VIEW_SETTINGS_MENU;
  _settings_cat = cat;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  Label* header = WidgetCreator::getWindowHeader(ID_HEADER_LBL, CAT_TITLES[cat]);
  layout->addWidget(header);

  _settings_menu = new FixedMenu(ID_SETTINGS_MENU);
  layout->addWidget(_settings_menu);
  _settings_menu->setBackColor(COLOR_MAIN_BACK);
  _settings_menu->setWidth(UI_WIDTH - DISPLAY_PADDING * 2u);
  _settings_menu->setHeight(UI_HEIGHT - header->getBottomYPos() - 28u);
  _settings_menu->setItemHeight(24u);
  _settings_menu->setItemsSpacing(2u);
  _settings_menu->setPos(DISPLAY_PADDING, header->getBottomYPos() + 4u);
  _settings_menu->setLooped(true);

  populateSettingsMenu();
  addHintLabel(STR_HINT_SETTINGS, 1u);
}

void SynthContext::populateSettingsMenu()
{
  const uint8_t count = CAT_ITEM_COUNTS[_settings_cat];

  for (uint8_t i = 1u; i <= count; ++i)
  {
    MenuItem* item = WidgetCreator::getMenuItem(i);
    _settings_menu->addItem(item);
    Label* lbl = WidgetCreator::getItemLabel(formatSettingItem(i), font_8x13);
    lbl->setHPadding(4u);
    item->setLabel(lbl);
  }
}

void SynthContext::updateCurrentSettingLabel()
{
  if (!_settings_menu)
    return;

  IWidget* cur = _settings_menu->getCurrItem();
  if (!cur)
    return;

  MenuItem* item = cur->castTo<MenuItem>();
  item->setText(formatSettingItem(_settings_menu->getCurrItemID()));
}

void SynthContext::refreshAllSettingLabels()
{
  if (!_settings_menu)
    return;

  const uint16_t count = _settings_menu->getSize();
  for (uint16_t i = 0u; i < count; ++i)
  {
    IWidget* w = _settings_menu->getWidgetByIndx(i);
    if (!w)
      continue;

    MenuItem* item = w->castTo<MenuItem>();
    item->setText(formatSettingItem(item->getID()));
  }
}

String SynthContext::formatSettingItem(uint16_t item_id) const
{
  auto fmtPct = [](const char* name, float v) -> String
  {
    String s = name;
    s += ": ";
    s += static_cast<uint16_t>(v * 100.0f + 0.5f);
    s += "%";
    return s;
  };

  switch (_settings_cat)
  {
    case CAT_OSC:
      switch (item_id)
      {
        case 1u:
          return String("Тембр (Пресет): ") + SYNTH_PRESET_NAMES[_synth_preset_idx];
        case 2u:
          return String("Форма хвилі: ") + WAVE_NAMES[_preset.wave_type];
        case 3u:
          return String("Зсув октави: ") + String(_preset.octave_shift);
        case 4u:
          return fmtPct("Підлаштування (Detune)", _preset.detune);
        case 5u:
          return fmtPct("Ширина імпульсу (PW)", _preset.pulse_width);
        case 6u:
          return fmtPct("Суб-осцилятор (-1 окт)", _preset.sub_osc_level);
        case 7u:
          return fmtPct("Шум осцилятора", _preset.noise_level);
        case 8u:
          return fmtPct("Стерео-рознесення", _preset.stereo_spread);
        case 9u:
          return String("Режим: ") + (_preset.mono_mode ? "MONO (легато)" : "POLY (8 гол.)");
        case 10u:
          return fmtPct("Портаменто (Glide)", _preset.glide);
        case 11u:
          return String("Лад (Scale): ") + SCALE_NAMES[_preset.scale_type];
        case 12u:
          return String("Тоніка (Root): ") + NOTE_NAMES[_preset.scale_root % 12u];
        default:
          return "";
      }

    case CAT_ADSR:
      switch (item_id)
      {
        case 1u:
          return fmtPct("Атака (Attack)", _preset.attack);
        case 2u:
          return fmtPct("Спад (Decay)", _preset.decay);
        case 3u:
          return fmtPct("Утримання (Sustain)", _preset.sustain);
        case 4u:
          return fmtPct("Затухання (Release)", _preset.release);
        default:
          return "";
      }

    case CAT_FILTER_LFO:
      switch (item_id)
      {
        case 1u:
          return String("Тип фільтра: ") + FILTER_NAMES[_preset.filter_type];
        case 2u:
          return fmtPct("Зріз (Cutoff)", _preset.filter_cutoff);
        case 3u:
          return fmtPct("Резонанс (Res)", _preset.filter_resonance);
        case 4u:
          return fmtPct("Фільтр Env Amt", _preset.filter_env_amount);
        case 5u:
          return String("Ціль LFO: ") + LFO_TARGET_NAMES[_preset.lfo_target];
        case 6u:
          return String("Хвиля LFO: ") + LFO_WAVE_NAMES[_preset.lfo_wave];
        case 7u:
          return fmtPct("Частота LFO", _preset.lfo_rate);
        case 8u:
          return fmtPct("Глибина LFO", _preset.lfo_depth);
        default:
          return "";
      }

    case CAT_FX:
      switch (item_id)
      {
        case 1u:
          return fmtPct("Овердрайв (Drive)", _preset.drive);
        case 2u:
          return fmtPct("Біткрашер", _preset.bitcrush);
        case 3u:
          return fmtPct("Хорус (Mix)", _preset.chorus_mix);
        case 4u:
          return String("Ділей: Синхр. BPM: ") + QUANT_NAMES[_preset.delay_sync];
        case 5u:
          return String("Ділей: Ping-Pong: ") + (_preset.delay_ping_pong ? "УВІМК" : "ВИМК");
        case 6u:
          return fmtPct("Ділей: Час", _preset.delay_time);
        case 7u:
          return fmtPct("Ділей: Звор. зв'язок", _preset.delay_feedback);
        case 8u:
          return fmtPct("Ділей: Мікс", _preset.delay_mix);
        case 9u:
          return fmtPct("Реверб: Кімната", _preset.reverb_room);
        case 10u:
          return fmtPct("Реверб: Демпфування", _preset.reverb_damp);
        case 11u:
          return fmtPct("Реверб: Мікс", _preset.reverb_mix);
        default:
          return "";
      }

    case CAT_RHYTHM_ARP:
      switch (item_id)
      {
        case 1u:
          return String("Темп (BPM): ") + String(static_cast<uint16_t>(_preset.bpm + 0.5f));
        case 2u:
          return fmtPct("Свінг (Swing)", _preset.swing);
        case 3u:
          return String("Метроном: ") + (_preset.metronome_enabled ? "УВІМК" : "ВИМК");
        case 4u:
          return fmtPct("Гучність метронома", _preset.metronome_volume);
        case 5u:
          return String("Квантизація нот: ") + QUANT_NAMES[_preset.note_quantize];
        case 6u:
          return String("Квантизація лупера: ") + QUANT_NAMES[_preset.loop_quantize];
        case 7u:
          return String("Арпеджіатор: ") + ARP_NAMES[_preset.arp_mode];
        case 8u:
          return String("Темп арп.: ") + QUANT_NAMES[_preset.arp_rate];
        case 9u:
          return String("Октави арп.: ") + String(_preset.arp_octaves);
        case 10u:
          return String("Утримання арп. (Latch): ") + (_preset.arp_latch ? "УВІМК" : "ВИМК");
        case 11u:
          return String("Довжина секв.: ") + String(_preset.seq_length);
        case 12u:
          return fmtPct("Gate секв./арп.", _preset.seq_gate);
        case 13u:
          return String("Транспонування секв.: ") + (_preset.seq_transpose > 0 ? "+" : "") + String(_preset.seq_transpose);
        case 14u:
          return String("Скинути такт (Reset)");
        default:
          return "";
      }

    case CAT_DRUMS:
    {
      const uint8_t tr = _drum_edit_track;
      const bool muted = (_preset.drum_mute_mask & (1u << tr)) != 0u;
      switch (item_id)
      {
        case 1u:
          return String("Драм-секвенсор: ") + (_drum_playing ? "ГРАЄ" : "СТОП");
        case 2u:
          return String("Драм-пресет: ") + DRUM_PRESET_NAMES[_drum_preset_idx];
        case 3u:
          return fmtPct("Гучність драмів", _preset.drum_volume);
        case 4u:
          return String("Довжина патерну: ") + String(_preset.drum_length);
        case 5u:
          return String("Ударні в FX (Del/Rev): ") + (_preset.drum_send_to_fx ? "УВІМК" : "ВИМК");
        case 6u:
          return String("Канал ударних: ") + DRUM_TRACK_NAMES[tr];
        case 7u:
          return fmtPct("Канал: Гучність", _preset.drum_track_vol[tr]);
        case 8u:
          return fmtPct("Канал: Висота (Tune)", _preset.drum_track_tune[tr]);
        case 9u:
          return fmtPct("Канал: Затухання", _preset.drum_track_decay[tr]);
        case 10u:
          return String("Канал: Приглушити: ") + (muted ? "ТАК" : "НІ");
        case 11u:
          return String("Тест удару (") + DRUM_TRACK_NAMES[tr] + ")";
        default:
          return "";
      }
    }

    case CAT_LOOPER_MIX:
      switch (item_id)
      {
        case 1u:
          return fmtPct("Загальна гучність", _preset.master_volume);
        case 2u:
          return fmtPct("Гучність лупера", _preset.loop_volume);
        case 3u:
          return String("Швидкість лупера: ") + String(_preset.loop_speed, 2) + "x";
        case 4u:
          return String("Реверс лупера: ") + (_preset.loop_reverse ? "УВІМК" : "ВИМК");
        case 5u:
          return String("Синхр. лупера з BPM: ") + (_preset.loop_sync_bpm ? "УВІМК" : "ВИМК");
        case 6u:
          return fmtPct("Звор. зв'язок овердабу", _preset.overdub_feedback);
        case 7u:
          return String("Потенціометри (12-14): ") + (_preset.pots_enabled ? "УВІМК" : "ВИМК");
        case 8u:
          return String("Банк потенціометрів: ") + POT_BANK_NAMES[_preset.pot_bank];
        case 9u:
          return String("Дія лупера: ") + LOOPER_NAMES[static_cast<uint8_t>(_synth.getLooperState())];
        case 10u:
          return String("Стоп / Старт лупера");
        case 11u:
          return String("Очистити лупер");
        default:
          return "";
      }
  }

  return "";
}

void SynthContext::adjustSetting(int8_t dir, bool fine)
{
  if (!_settings_menu)
    return;

  const uint16_t item_id = _settings_menu->getCurrItemID();
  const float step = (fine ? 0.01f : 0.05f) * static_cast<float>(dir);
  bool refresh_all = false;

  switch (_settings_cat)
  {
    case CAT_OSC:
      switch (item_id)
      {
        case 1u:
          applyBuiltInSynthPreset(wrapEnum(_synth_preset_idx, SYNTH_PRESET_COUNT, dir));
          refresh_all = true;
          break;
        case 2u:
          _preset.wave_type = wrapEnum(_preset.wave_type, WAVE_TYPE_COUNT, dir);
          _synth.setWaveType(static_cast<WaveType>(_preset.wave_type));
          break;
        case 3u:
          _preset.octave_shift = static_cast<int8_t>(_preset.octave_shift + dir);
          if (_preset.octave_shift < -3)
            _preset.octave_shift = -3;
          else if (_preset.octave_shift > 3)
            _preset.octave_shift = 3;
          _synth.setOctaveShift(_preset.octave_shift);
          break;
        case 4u:
          _preset.detune = clampNorm(_preset.detune + step);
          _synth.setDetune(_preset.detune);
          break;
        case 5u:
          _preset.pulse_width = clampNorm(_preset.pulse_width + step);
          _synth.setPulseWidth(_preset.pulse_width);
          break;
        case 6u:
          _preset.sub_osc_level = clampNorm(_preset.sub_osc_level + step);
          _synth.setSubOscLevel(_preset.sub_osc_level);
          break;
        case 7u:
          _preset.noise_level = clampNorm(_preset.noise_level + step);
          _synth.setNoiseLevel(_preset.noise_level);
          break;
        case 8u:
          _preset.stereo_spread = clampNorm(_preset.stereo_spread + step);
          _synth.setStereoSpread(_preset.stereo_spread);
          break;
        case 9u:
          _preset.mono_mode = _preset.mono_mode ? 0u : 1u;
          _synth.setMonoMode(_preset.mono_mode != 0u);
          break;
        case 10u:
          _preset.glide = clampNorm(_preset.glide + step);
          _synth.setGlide(_preset.glide);
          break;
        case 11u:
          _preset.scale_type = wrapEnum(_preset.scale_type, SCALE_TYPE_COUNT, dir);
          _synth.setScale(static_cast<ScaleType>(_preset.scale_type), _preset.scale_root);
          break;
        case 12u:
          _preset.scale_root = wrapEnum(_preset.scale_root, 12u, dir);
          _synth.setScale(static_cast<ScaleType>(_preset.scale_type), _preset.scale_root);
          break;
        default:
          break;
      }
      break;

    case CAT_ADSR:
      switch (item_id)
      {
        case 1u:
          _preset.attack = clampNorm(_preset.attack + step);
          _synth.setAttack(_preset.attack);
          break;
        case 2u:
          _preset.decay = clampNorm(_preset.decay + step);
          _synth.setDecay(_preset.decay);
          break;
        case 3u:
          _preset.sustain = clampNorm(_preset.sustain + step);
          _synth.setSustain(_preset.sustain);
          break;
        case 4u:
          _preset.release = clampNorm(_preset.release + step);
          _synth.setRelease(_preset.release);
          break;
        default:
          break;
      }
      break;

    case CAT_FILTER_LFO:
      switch (item_id)
      {
        case 1u:
          _preset.filter_type = wrapEnum(_preset.filter_type, FILTER_TYPE_COUNT, dir);
          _synth.setFilterType(static_cast<FilterType>(_preset.filter_type));
          break;
        case 2u:
          _preset.filter_cutoff = clampNorm(_preset.filter_cutoff + step);
          _synth.setFilterCutoff(_preset.filter_cutoff);
          break;
        case 3u:
          _preset.filter_resonance = clampNorm(_preset.filter_resonance + step);
          _synth.setFilterResonance(_preset.filter_resonance);
          break;
        case 4u:
          _preset.filter_env_amount = clampNorm(_preset.filter_env_amount + step);
          _synth.setFilterEnvAmount(_preset.filter_env_amount);
          break;
        case 5u:
          _preset.lfo_target = wrapEnum(_preset.lfo_target, LFO_TARGET_COUNT, dir);
          _synth.setLfoTarget(static_cast<LfoTarget>(_preset.lfo_target));
          break;
        case 6u:
          _preset.lfo_wave = wrapEnum(_preset.lfo_wave, LFO_WAVE_COUNT, dir);
          _synth.setLfoWave(static_cast<LfoWave>(_preset.lfo_wave));
          break;
        case 7u:
          _preset.lfo_rate = clampNorm(_preset.lfo_rate + step);
          _synth.setLfoRate(_preset.lfo_rate);
          break;
        case 8u:
          _preset.lfo_depth = clampNorm(_preset.lfo_depth + step);
          _synth.setLfoDepth(_preset.lfo_depth);
          break;
        default:
          break;
      }
      break;

    case CAT_FX:
      switch (item_id)
      {
        case 1u:
          _preset.drive = clampNorm(_preset.drive + step);
          _synth.setDrive(_preset.drive);
          break;
        case 2u:
          _preset.bitcrush = clampNorm(_preset.bitcrush + step);
          _synth.setBitcrush(_preset.bitcrush);
          break;
        case 3u:
          _preset.chorus_mix = clampNorm(_preset.chorus_mix + step);
          _synth.setChorusMix(_preset.chorus_mix);
          break;
        case 4u:
          _preset.delay_sync = wrapEnum(_preset.delay_sync, QUANT_GRID_COUNT, dir);
          _synth.setDelaySync(static_cast<QuantizeGrid>(_preset.delay_sync));
          break;
        case 5u:
          _preset.delay_ping_pong = _preset.delay_ping_pong ? 0u : 1u;
          _synth.setDelayPingPong(_preset.delay_ping_pong != 0u);
          break;
        case 6u:
          _preset.delay_time = clampNorm(_preset.delay_time + step);
          _synth.setDelayTime(_preset.delay_time);
          break;
        case 7u:
          _preset.delay_feedback = clampNorm(_preset.delay_feedback + step);
          _synth.setDelayFeedback(_preset.delay_feedback);
          break;
        case 8u:
          _preset.delay_mix = clampNorm(_preset.delay_mix + step);
          _synth.setDelayMix(_preset.delay_mix);
          break;
        case 9u:
          _preset.reverb_room = clampNorm(_preset.reverb_room + step);
          _synth.setReverbRoomSize(_preset.reverb_room);
          break;
        case 10u:
          _preset.reverb_damp = clampNorm(_preset.reverb_damp + step);
          _synth.setReverbDamping(_preset.reverb_damp);
          break;
        case 11u:
          _preset.reverb_mix = clampNorm(_preset.reverb_mix + step);
          _synth.setReverbMix(_preset.reverb_mix);
          break;
        default:
          break;
      }
      break;

    case CAT_RHYTHM_ARP:
      switch (item_id)
      {
        case 1u:
          _preset.bpm += static_cast<float>(fine ? dir : dir * 5);
          if (_preset.bpm < MIN_BPM)
            _preset.bpm = MIN_BPM;
          else if (_preset.bpm > MAX_BPM)
            _preset.bpm = MAX_BPM;
          _synth.setBpm(_preset.bpm);
          break;
        case 2u:
          _preset.swing = clampNorm(_preset.swing + step);
          _synth.setSwing(_preset.swing);
          break;
        case 3u:
          _preset.metronome_enabled = _preset.metronome_enabled ? 0u : 1u;
          _synth.setMetronome(_preset.metronome_enabled != 0u);
          break;
        case 4u:
          _preset.metronome_volume = clampNorm(_preset.metronome_volume + step);
          _synth.setMetronomeVolume(_preset.metronome_volume);
          break;
        case 5u:
          _preset.note_quantize = wrapEnum(_preset.note_quantize, QUANT_GRID_COUNT, dir);
          _synth.setNoteQuantize(static_cast<QuantizeGrid>(_preset.note_quantize));
          break;
        case 6u:
          _preset.loop_quantize = wrapEnum(_preset.loop_quantize, QUANT_GRID_COUNT, dir);
          _synth.setLoopQuantize(static_cast<QuantizeGrid>(_preset.loop_quantize));
          break;
        case 7u:
          _preset.arp_mode = wrapEnum(_preset.arp_mode, ARP_MODE_COUNT, dir);
          _synth.setArpMode(static_cast<ArpMode>(_preset.arp_mode));
          break;
        case 8u:
        {
          uint8_t rate = _preset.arp_rate;
          if (dir > 0)
            rate = (rate >= static_cast<uint8_t>(QuantizeGrid::BEAT)) ? static_cast<uint8_t>(QuantizeGrid::STEP_16TH) : static_cast<uint8_t>(rate + 1u);
          else
            rate = (rate <= static_cast<uint8_t>(QuantizeGrid::STEP_16TH)) ? static_cast<uint8_t>(QuantizeGrid::BEAT) : static_cast<uint8_t>(rate - 1u);
          _preset.arp_rate = rate;
          _synth.setArpRate(static_cast<QuantizeGrid>(rate));
          break;
        }
        case 9u:
        {
          int8_t oct = static_cast<int8_t>(_preset.arp_octaves) + dir;
          if (oct < 1)
            oct = 3;
          else if (oct > 3)
            oct = 1;
          _preset.arp_octaves = static_cast<uint8_t>(oct);
          _synth.setArpOctaves(_preset.arp_octaves);
          break;
        }
        case 10u:
          _preset.arp_latch = _preset.arp_latch ? 0u : 1u;
          _synth.setArpLatch(_preset.arp_latch != 0u);
          break;
        case 11u:
        {
          int8_t len = static_cast<int8_t>(_preset.seq_length) + (fine ? dir : dir * 4);
          if (len < 1)
            len = 1;
          else if (len > SEQ_MAX_STEPS)
            len = SEQ_MAX_STEPS;
          _preset.seq_length = static_cast<uint8_t>(len);
          _synth.setSeqLength(_preset.seq_length);
          break;
        }
        case 12u:
          _preset.seq_gate = clampNorm(_preset.seq_gate + step);
          _synth.setSeqGate(_preset.seq_gate);
          break;
        case 13u:
        {
          int8_t tr = static_cast<int8_t>(_preset.seq_transpose + (fine ? dir : dir * 12));
          if (tr < -24)
            tr = -24;
          else if (tr > 24)
            tr = 24;
          _preset.seq_transpose = tr;
          _synth.setSeqTranspose(_preset.seq_transpose);
          break;
        }
        case 14u:
          _synth.resetTransport();
          showToast("Такт скинуто");
          break;
        default:
          break;
      }
      break;

    case CAT_DRUMS:
    {
      const uint8_t tr = _drum_edit_track;
      const DrumType dt = static_cast<DrumType>(tr);
      switch (item_id)
      {
        case 1u:
          _drum_playing = !_drum_playing;
          _synth.setDrumEnabled(_drum_playing);
          break;
        case 2u:
        {
          const uint8_t next_idx = wrapEnum(_drum_preset_idx, DRUM_PRESET_COUNT, dir);
          applyBuiltInDrumPreset(next_idx);
          if (next_idx != 0u && !_drum_playing)
          {
            _drum_playing = true;
            _synth.setDrumEnabled(true);
          }
          else if (next_idx == 0u && _drum_playing)
          {
            _drum_playing = false;
            _synth.setDrumEnabled(false);
          }
          refresh_all = true;
          break;
        }
        case 3u:
          _preset.drum_volume = clampNorm(_preset.drum_volume + step);
          _synth.setDrumVolume(_preset.drum_volume);
          break;
        case 4u:
        {
          int8_t len = static_cast<int8_t>(_preset.drum_length) + (fine ? dir : dir * 4);
          if (len < 1)
            len = 1;
          else if (len > SEQ_MAX_STEPS)
            len = SEQ_MAX_STEPS;
          _preset.drum_length = static_cast<uint8_t>(len);
          _synth.setDrumLength(_preset.drum_length);
          break;
        }
        case 5u:
          _preset.drum_send_to_fx = _preset.drum_send_to_fx ? 0u : 1u;
          _synth.setDrumSendToFx(_preset.drum_send_to_fx != 0u);
          break;
        case 6u:
          _drum_edit_track = wrapEnum(_drum_edit_track, DRUM_TRACK_COUNT, dir);
          refresh_all = true;
          break;
        case 7u:
          _preset.drum_track_vol[tr] = clampNorm(_preset.drum_track_vol[tr] + step);
          _synth.setDrumTrackVolume(dt, _preset.drum_track_vol[tr]);
          break;
        case 8u:
          _preset.drum_track_tune[tr] = clampNorm(_preset.drum_track_tune[tr] + step);
          _synth.setDrumTrackTune(dt, _preset.drum_track_tune[tr]);
          break;
        case 9u:
          _preset.drum_track_decay[tr] = clampNorm(_preset.drum_track_decay[tr] + step);
          _synth.setDrumTrackDecay(dt, _preset.drum_track_decay[tr]);
          break;
        case 10u:
        {
          const uint8_t bit = static_cast<uint8_t>(1u << tr);
          _preset.drum_mute_mask ^= bit;
          _synth.setDrumTrackMute(dt, (_preset.drum_mute_mask & bit) != 0u);
          break;
        }
        case 11u:
          _synth.triggerDrum(dt, 1.0f);
          break;
        default:
          break;
      }
      break;
    }

    case CAT_LOOPER_MIX:
      switch (item_id)
      {
        case 1u:
          _preset.master_volume = clampNorm(_preset.master_volume + step);
          _synth.setMasterVolume(_preset.master_volume);
          break;
        case 2u:
          _preset.loop_volume = clampNorm(_preset.loop_volume + step);
          _synth.setLoopVolume(_preset.loop_volume);
          break;
        case 3u:
          adjustLoopSpeed(dir, fine);
          break;
        case 4u:
          _preset.loop_reverse = _preset.loop_reverse ? 0u : 1u;
          _synth.setLoopReverse(_preset.loop_reverse != 0u);
          break;
        case 5u:
          _preset.loop_sync_bpm = _preset.loop_sync_bpm ? 0u : 1u;
          _synth.setLoopSyncToBpm(_preset.loop_sync_bpm != 0u);
          break;
        case 6u:
          _preset.overdub_feedback = clampNorm(_preset.overdub_feedback + step);
          _synth.setOverdubFeedback(_preset.overdub_feedback);
          break;
        case 7u:
          _preset.pots_enabled = _preset.pots_enabled ? 0u : 1u;
          _pots_inited = false;
          break;
        case 8u:
          cyclePotBank();
          break;
        case 9u:
          triggerSmartLooper();
          break;
        case 10u:
          if (_synth.getLooperState() == LooperState::PLAYING)
            _synth.stopLoop();
          else
            _synth.playLoop();
          break;
        case 11u:
          _synth.clearLoop();
          showToast("Лупер очищено");
          break;
        default:
          break;
      }
      break;
  }

  if (refresh_all)
    refreshAllSettingLabels();
  else
    updateCurrentSettingLabel();
}

// -----------------------------------------------------------------------------------------------------------------------
// Редактор мелодичного крокового секвенсора
// -----------------------------------------------------------------------------------------------------------------------

void SynthContext::showSequencerTmpl(bool from_menu)
{
  clearWidgetPtrs();
  _view_mode = VIEW_SEQUENCER;
  _return_to_menu = from_menu;

  if (_seq_cursor_step >= _preset.seq_length)
    _seq_cursor_step = 0u;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  const uint16_t content_w = UI_WIDTH - DISPLAY_PADDING * 2u;
  Label* header = WidgetCreator::getWindowHeader(ID_HEADER_LBL, "КРОКОВИЙ СЕКВЕНСОР");
  layout->addWidget(header);

  uint16_t y = header->getBottomYPos() + 6u;

  _seq_step_info_lbl = new Label(ID_SEQ_STEP_INFO_LBL);
  layout->addWidget(_seq_step_info_lbl);
  _seq_step_info_lbl->setFont(font_8x13);
  _seq_step_info_lbl->setWidth(content_w);
  _seq_step_info_lbl->setHeight(_seq_step_info_lbl->getCharHgt() + 8u);
  _seq_step_info_lbl->setPos(DISPLAY_PADDING, y);
  _seq_step_info_lbl->setBackColor(COLOR_PANEL_DARK);
  _seq_step_info_lbl->setTextColor(COLOR_ACCENT_CYAN);
  _seq_step_info_lbl->setHPadding(4u);
  _seq_step_info_lbl->setGravity(IWidget::GRAVITY_CENTER);
  _seq_step_info_lbl->setCornerRadius(3u);
  y = _seq_step_info_lbl->getBottomYPos() + 6u;

  _seq_grid_lbl = new Label(ID_SEQ_GRID_LBL);
  layout->addWidget(_seq_grid_lbl);
  _seq_grid_lbl->setFont(font_8x13);
  _seq_grid_lbl->setWidth(content_w);
  _seq_grid_lbl->setMultiline(true);
  _seq_grid_lbl->setHeight(_seq_grid_lbl->getCharHgt() * 3u + 8u);
  _seq_grid_lbl->setPos(DISPLAY_PADDING, y);
  _seq_grid_lbl->setBackColor(COLOR_PANEL_DARK);
  _seq_grid_lbl->setTextColor(COLOR_WHITE);
  _seq_grid_lbl->setHPadding(4u);
  _seq_grid_lbl->setCornerRadius(3u);
  y = _seq_grid_lbl->getBottomYPos() + 6u;

  _seq_notes_lbl = new Label(ID_SEQ_NOTES_LBL);
  layout->addWidget(_seq_notes_lbl);
  _seq_notes_lbl->setFont(font_8x13);
  _seq_notes_lbl->setWidth(content_w);
  _seq_notes_lbl->setHeight(_seq_notes_lbl->getCharHgt() + 8u);
  _seq_notes_lbl->setPos(DISPLAY_PADDING, y);
  _seq_notes_lbl->setBackColor(COLOR_PANEL_DARK);
  _seq_notes_lbl->setTextColor(COLOR_ACCENT_AMBER);
  _seq_notes_lbl->setHPadding(4u);
  _seq_notes_lbl->setGravity(IWidget::GRAVITY_CENTER);
  _seq_notes_lbl->setCornerRadius(3u);

  addHintLabel(STR_HINT_SEQ, 2u);
  refreshSequencerUi();
}

void SynthContext::refreshSequencerUi()
{
  const uint8_t play_step = _synth.getCurrentSeqStep();

  String info = "Крок ";
  info += (_seq_cursor_step + 1u);
  info += "/";
  info += _preset.seq_length;
  info += " | Нота: ";
  info += midiToNoteName(_seq_edit_note);
  info += " | ";
  info += (_seq_playing ? "PLAY" : "STOP");
  if (_preset.seq_accents[_seq_cursor_step])
    info += " [A]";
  if (_preset.seq_slides[_seq_cursor_step])
    info += " [S]";
  _seq_step_info_lbl->setText(info);

  const uint8_t page_start = (_seq_cursor_step >= SEQ_PAGE_STEPS) ? SEQ_PAGE_STEPS : 0u;
  const uint8_t page_end = (page_start + SEQ_PAGE_STEPS < _preset.seq_length) ? static_cast<uint8_t>(page_start + SEQ_PAGE_STEPS) : _preset.seq_length;

  String grid = "Кроки ";
  grid += (page_start + 1u);
  grid += "-";
  grid += page_end;
  grid += ":\n";

  for (uint8_t i = 0u; i < SEQ_PAGE_STEPS; ++i)
  {
    const uint8_t idx = static_cast<uint8_t>(page_start + i);
    if (idx >= _preset.seq_length)
    {
      grid += " ";
      continue;
    }

    const bool is_cur = (idx == _seq_cursor_step);
    const bool is_play = _seq_playing && (idx == play_step);
    const bool has_note = _preset.seq_counts[idx] > 0u;

    if (is_cur)
      grid += "[";

    if (is_play)
      grid += has_note ? "#" : "^";
    else if (has_note)
      grid += _preset.seq_slides[idx] ? "~" : (_preset.seq_accents[idx] ? "!" : "o");
    else
      grid += ".";

    if (is_cur)
      grid += "]";

    if ((i & 3u) == 3u && i + 1u < SEQ_PAGE_STEPS)
      grid += " ";
  }
  _seq_grid_lbl->setText(grid);

  String notes = "Ноти кроку: ";
  const uint8_t cnt = _preset.seq_counts[_seq_cursor_step];
  if (cnt == 0u)
  {
    notes += "(порожньо)";
  }
  else
  {
    for (uint8_t i = 0u; i < cnt; ++i)
    {
      if (i > 0u)
        notes += ", ";
      notes += midiToNoteName(_preset.seq_notes[_seq_cursor_step][i]);
    }
  }
  _seq_notes_lbl->setText(notes);
}

void SynthContext::toggleSequencerNote(uint8_t midi_note)
{
  const uint8_t step = _seq_cursor_step;
  uint8_t& count = _preset.seq_counts[step];

  for (uint8_t i = 0u; i < count; ++i)
  {
    if (_preset.seq_notes[step][i] == midi_note)
    {
      for (uint8_t j = i; j + 1u < count; ++j)
        _preset.seq_notes[step][j] = _preset.seq_notes[step][j + 1u];
      --count;
      if (count == 0u)
      {
        _preset.seq_accents[step] = 0u;
        _preset.seq_slides[step] = 0u;
      }
      syncSequencerToSynth();
      refreshSequencerUi();
      return;
    }
  }

  if (count >= SEQ_MAX_POLY)
  {
    showToast("Макс. 4 ноти на крок");
    return;
  }

  _preset.seq_notes[step][count] = midi_note;
  ++count;
  syncSequencerToSynth();
  refreshSequencerUi();
}

// -----------------------------------------------------------------------------------------------------------------------
// Редактор драм-секвенсора
// -----------------------------------------------------------------------------------------------------------------------

void SynthContext::showDrumSeqTmpl(bool from_menu)
{
  clearWidgetPtrs();
  _view_mode = VIEW_DRUM_SEQ;
  _return_to_menu = from_menu;

  if (_drum_cursor_step >= _preset.drum_length)
    _drum_cursor_step = 0u;

  syncDrumsFromSynth();

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  const uint16_t content_w = UI_WIDTH - DISPLAY_PADDING * 2u;
  Label* header = WidgetCreator::getWindowHeader(ID_HEADER_LBL, "ДРАМ-СЕКВЕНСОР");
  layout->addWidget(header);

  uint16_t y = header->getBottomYPos() + 6u;

  _drum_info_lbl = new Label(ID_DRUM_INFO_LBL);
  layout->addWidget(_drum_info_lbl);
  _drum_info_lbl->setFont(font_8x13);
  _drum_info_lbl->setWidth(content_w);
  _drum_info_lbl->setHeight(_drum_info_lbl->getCharHgt() + 8u);
  _drum_info_lbl->setPos(DISPLAY_PADDING, y);
  _drum_info_lbl->setBackColor(COLOR_PANEL_DARK);
  _drum_info_lbl->setTextColor(COLOR_ACCENT_CYAN);
  _drum_info_lbl->setHPadding(4u);
  _drum_info_lbl->setGravity(IWidget::GRAVITY_CENTER);
  _drum_info_lbl->setCornerRadius(3u);
  y = _drum_info_lbl->getBottomYPos() + 6u;

  _drum_grid_lbl = new Label(ID_DRUM_GRID_LBL);
  layout->addWidget(_drum_grid_lbl);
  _drum_grid_lbl->setFont(font_8x13);
  _drum_grid_lbl->setWidth(content_w);
  _drum_grid_lbl->setMultiline(true);
  _drum_grid_lbl->setHeight(_drum_grid_lbl->getCharHgt() * 3u + 8u);
  _drum_grid_lbl->setPos(DISPLAY_PADDING, y);
  _drum_grid_lbl->setBackColor(COLOR_PANEL_DARK);
  _drum_grid_lbl->setTextColor(COLOR_WHITE);
  _drum_grid_lbl->setHPadding(4u);
  _drum_grid_lbl->setCornerRadius(3u);
  y = _drum_grid_lbl->getBottomYPos() + 6u;

  _drum_tracks_lbl = new Label(ID_DRUM_TRACKS_LBL);
  layout->addWidget(_drum_tracks_lbl);
  _drum_tracks_lbl->setFont(font_6x12);
  _drum_tracks_lbl->setWidth(content_w);
  _drum_tracks_lbl->setMultiline(true);
  _drum_tracks_lbl->setHeight(_drum_tracks_lbl->getCharHgt() * 2u + 8u);
  _drum_tracks_lbl->setPos(DISPLAY_PADDING, y);
  _drum_tracks_lbl->setBackColor(COLOR_PANEL_DARK);
  _drum_tracks_lbl->setTextColor(COLOR_ACCENT_AMBER);
  _drum_tracks_lbl->setHPadding(4u);
  _drum_tracks_lbl->setCornerRadius(3u);

  addHintLabel(STR_HINT_DRUM, 2u);
  refreshDrumSeqUi();
}

void SynthContext::refreshDrumSeqUi()
{
  if (_drum_recording && _drum_playing)
    syncDrumsFromSynth();

  const uint8_t play_step = _synth.getCurrentDrumStep();
  const uint8_t tr = _drum_edit_track;
  const uint8_t tr_bit = static_cast<uint8_t>(1u << tr);
  const bool muted = (_preset.drum_mute_mask & tr_bit) != 0u;

  String info = DRUM_TRACK_NAMES[tr];
  if (muted)
    info += "[M]";
  info += " | Крок ";
  info += (_drum_cursor_step + 1u);
  info += "/";
  info += _preset.drum_length;
  info += " | ";
  info += _drum_playing ? (_drum_recording ? "REC" : "PLAY") : "STOP";
  _drum_info_lbl->setText(info);

  const uint8_t page_start = (_drum_cursor_step >= SEQ_PAGE_STEPS) ? SEQ_PAGE_STEPS : 0u;
  const uint8_t page_end = (page_start + SEQ_PAGE_STEPS < _preset.drum_length) ? static_cast<uint8_t>(page_start + SEQ_PAGE_STEPS) : _preset.drum_length;

  String grid = "Кроки ";
  grid += (page_start + 1u);
  grid += "-";
  grid += page_end;
  grid += ":\n";

  for (uint8_t i = 0u; i < SEQ_PAGE_STEPS; ++i)
  {
    const uint8_t idx = static_cast<uint8_t>(page_start + i);
    if (idx >= _preset.drum_length)
    {
      grid += " ";
      continue;
    }

    const bool is_cur = (idx == _drum_cursor_step);
    const bool is_play = _drum_playing && (idx == play_step);
    const bool has_hit = (_preset.drum_masks[idx] & tr_bit) != 0u;
    const bool has_acc = (_preset.drum_accents[idx] & tr_bit) != 0u;

    if (is_cur)
      grid += "[";

    if (is_play)
      grid += has_hit ? "#" : "^";
    else if (has_hit)
      grid += has_acc ? "!" : "o";
    else
      grid += ".";

    if (is_cur)
      grid += "]";

    if ((i & 3u) == 3u && i + 1u < SEQ_PAGE_STEPS)
      grid += " ";
  }
  _drum_grid_lbl->setText(grid);

  const uint8_t cur_mask = _preset.drum_masks[_drum_cursor_step];
  String tracks = "Крок: ";
  for (uint8_t d = 0u; d < DRUM_TRACK_COUNT; ++d)
  {
    const bool hit = (cur_mask & (1u << d)) != 0u;
    if (d == 4u)
      tracks += "\n      ";
    else if (d > 0u)
      tracks += " ";

    if (d == tr)
      tracks += ">";
    tracks += DRUM_TRACK_NAMES[d];
    tracks += hit ? "*" : ".";
  }
  _drum_tracks_lbl->setText(tracks);
}

// -----------------------------------------------------------------------------------------------------------------------
// Списки файлів та вікно вводу імені
// -----------------------------------------------------------------------------------------------------------------------

void SynthContext::showFileListTmpl(FileListMode mode)
{
  if (!ensureSynthDir())
  {
    showToast(STR_ERR_NO_SD);
    showContextMenu(true);
    return;
  }

  clearWidgetPtrs();
  _view_mode = VIEW_FILE_LIST;
  _file_list_mode = mode;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  const char* title = "ЗАВАНТАЖИТИ ПРЕСЕТ";
  const char* ext = STR_EXT_SYN;
  if (mode == FILES_IMPORT_WAV_REPLACE)
  {
    title = "ІМПОРТ WAV (ЗАМІНА)";
    ext = STR_EXT_WAV;
  }
  else if (mode == FILES_IMPORT_WAV_OVERLAY)
  {
    title = "ІМПОРТ WAV (ОВЕРДАБ)";
    ext = STR_EXT_WAV;
  }

  Label* header = WidgetCreator::getWindowHeader(ID_HEADER_LBL, title);
  layout->addWidget(header);

  _file_menu = new FixedMenu(ID_FILE_MENU);
  layout->addWidget(_file_menu);
  _file_menu->setBackColor(COLOR_MAIN_BACK);
  _file_menu->setWidth(UI_WIDTH - DISPLAY_PADDING * 2u);
  _file_menu->setHeight(UI_HEIGHT - header->getBottomYPos() - 28u);
  _file_menu->setItemHeight(24u);
  _file_menu->setItemsSpacing(2u);
  _file_menu->setPos(DISPLAY_PADDING, header->getBottomYPos() + 4u);
  _file_menu->setLooped(true);

  std::vector<FileInfo> files;
  const bool indexed = _fs.indexFiles(STR_SYNTH_DIR, &files);
  if (!indexed)
    log_e("Не вдалося прочитати каталог синтезатора");
  uint16_t id = 1u;
  for (const FileInfo& info : files)
  {
    if (!info.isDir() && hasExtensionIgnoreCase(info.getName(), ext))
    {
      MenuItem* item = WidgetCreator::getMenuItem(id++);
      _file_menu->addItem(item);
      Label* lbl = WidgetCreator::getItemLabel(info.getName(), font_8x13);
      lbl->setHPadding(4u);
      item->setLabel(lbl);
    }
  }

  if (!indexed)
    showToast(STR_ERR_NO_SD);
  else if (_file_menu->getSize() == 0u)
    showToast(STR_ERR_NO_FILES);

  addHintLabel(STR_HINT_FILES, 1u);
}

void SynthContext::showTextInputTmpl(TextInputMode mode)
{
  if (!ensureSynthDir())
  {
    showToast(STR_ERR_NO_SD);
    showContextMenu(true);
    return;
  }

  clearWidgetPtrs();
  _view_mode = VIEW_TEXT_INPUT;
  _text_input_mode = mode;
  _synth.allNotesOff();

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  const char* title = (mode == INPUT_SAVE_PRESET) ? "ЗБЕРЕГТИ ПРЕСЕТ (.syn)" : "ЕКСПОРТ ЛУПЕРА (.wav)";
  Label* header = WidgetCreator::getWindowHeader(ID_HEADER_LBL, title);
  layout->addWidget(header);

  _name_tb = new TextBox(ID_NAME_TB);
  layout->addWidget(_name_tb);
  _name_tb->setWidth(UI_WIDTH - DISPLAY_PADDING * 4u);
  _name_tb->setHeight(36u);
  _name_tb->setPos(DISPLAY_PADDING * 2u, getCenterY(_name_tb) - 10u);
  _name_tb->setBackColor(COLOR_WHITE);
  _name_tb->setTextColor(COLOR_BLACK);
  _name_tb->setHPadding(6u);
  _name_tb->setCornerRadius(4u);
  _name_tb->setFont(font_10x20);
  _name_tb->setHint(mode == INPUT_SAVE_PRESET ? "patch_01" : "loop_01");
  _name_tb->setText(mode == INPUT_SAVE_PRESET ? "patch_01" : "loop_01");

  addHintLabel(STR_HINT_INPUT, 1u);
}

// -----------------------------------------------------------------------------------------------------------------------
// Обробка USB-клавіатури (кліки, утримання, ноти, педи)
// -----------------------------------------------------------------------------------------------------------------------

void SynthContext::pollKeyHolds()
{
  const unsigned long now = millis();

  if (_enter_down && !_enter_hold_handled && (now - _enter_down_ts >= KEY_HOLD_MS))
  {
    _enter_hold_handled = true;
    handleEnterHold();
  }

  if (_bs_down && !_bs_hold_handled && (now - _bs_down_ts >= KEY_HOLD_MS))
  {
    _bs_hold_handled = true;
    handleBackspaceHold();
  }
}

void SynthContext::handleEnterClick()
{
  switch (_view_mode)
  {
    case VIEW_CONTEXT_MENU:
    {
      if (!_context_menu)
        return;

      _last_cmenu_focus = _context_menu->getCurrFocusPos();
      const uint16_t cid = _context_menu->getCurrItemID();

      switch (cid)
      {
        case CID_OSC:
          showSettingsTmpl(CAT_OSC);
          break;
        case CID_ADSR:
          showSettingsTmpl(CAT_ADSR);
          break;
        case CID_FILTER_LFO:
          showSettingsTmpl(CAT_FILTER_LFO);
          break;
        case CID_FX:
          showSettingsTmpl(CAT_FX);
          break;
        case CID_RHYTHM_ARP:
          showSettingsTmpl(CAT_RHYTHM_ARP);
          break;
        case CID_DRUMS:
          showSettingsTmpl(CAT_DRUMS);
          break;
        case CID_LOOPER_MIX:
          showSettingsTmpl(CAT_LOOPER_MIX);
          break;
        case CID_SEQUENCER:
          showSequencerTmpl(true);
          break;
        case CID_DRUM_SEQ:
          showDrumSeqTmpl(true);
          break;
        case CID_LOAD_PRESET:
          showFileListTmpl(FILES_LOAD_PRESET);
          break;
        case CID_SAVE_PRESET:
          showTextInputTmpl(INPUT_SAVE_PRESET);
          break;
        case CID_IMPORT_WAV_REPLACE:
          showFileListTmpl(FILES_IMPORT_WAV_REPLACE);
          break;
        case CID_IMPORT_WAV_OVERLAY:
          showFileListTmpl(FILES_IMPORT_WAV_OVERLAY);
          break;
        case CID_EXPORT_WAV:
          if (_synth.getLooperState() == LooperState::EMPTY)
            showToast("Лупер порожній");
          else
            showTextInputTmpl(INPUT_EXPORT_WAV);
          break;
        case CID_RESET_PATCH:
          initDefaultPreset();
          applyPresetToSynth();
          showMainTmpl();
          showToast(STR_MSG_RESET);
          break;
        case CID_EXIT:
          exitToMenu();
          break;
        default:
          break;
      }
      break;
    }

    case VIEW_SETTINGS_MENU:
      adjustSetting(1, false);
      break;

    case VIEW_SEQUENCER:
      toggleSequencerNote(_seq_edit_note);
      break;

    case VIEW_DRUM_SEQ:
    {
      const uint8_t bit = static_cast<uint8_t>(1u << _drum_edit_track);
      const bool active = (_preset.drum_masks[_drum_cursor_step] & bit) == 0u;
      if (active)
      {
        _preset.drum_masks[_drum_cursor_step] |= bit;
        _synth.setDrumStep(_drum_cursor_step, static_cast<DrumType>(_drum_edit_track), true, false);
        _synth.triggerDrum(static_cast<DrumType>(_drum_edit_track), 1.0f);
      }
      else
      {
        _preset.drum_masks[_drum_cursor_step] = static_cast<uint8_t>(_preset.drum_masks[_drum_cursor_step] & ~bit);
        _preset.drum_accents[_drum_cursor_step] = static_cast<uint8_t>(_preset.drum_accents[_drum_cursor_step] & ~bit);
        _synth.setDrumStep(_drum_cursor_step, static_cast<DrumType>(_drum_edit_track), false, false);
      }
      refreshDrumSeqUi();
      break;
    }

    case VIEW_FILE_LIST:
    {
      if (!_file_menu || _file_menu->getSize() == 0u)
      {
        showContextMenu(true);
        return;
      }

      const String fname = _file_menu->getCurrItemText();
      if (_file_list_mode == FILES_LOAD_PRESET)
      {
        const bool ok = loadPreset(fname);
        showMainTmpl();
        showToast(ok ? STR_MSG_LOADED : STR_MSG_IO_FAIL);
      }
      else
      {
        String path = STR_SYNTH_DIR;
        path += "/";
        path += fname;
        const bool overlay = (_file_list_mode == FILES_IMPORT_WAV_OVERLAY);
        showMainTmpl();
        startWavIoTask(path, false, overlay);
      }
      break;
    }

    case VIEW_TEXT_INPUT:
      showToast("Утримуйте Enter для збереження");
      break;

    default:
      break;
  }
}

void SynthContext::handleEnterHold()
{
  switch (_view_mode)
  {
    case VIEW_MAIN:
      showContextMenu(true);
      break;

    case VIEW_SETTINGS_MENU:
      if (savePreset("default"))
        showToast("Збережено як default.syn");
      else
        showToast(STR_MSG_IO_FAIL);
      break;

    case VIEW_SEQUENCER:
      _synth.clearSeq();
      memset(_preset.seq_counts, 0, sizeof(_preset.seq_counts));
      memset(_preset.seq_accents, 0, sizeof(_preset.seq_accents));
      memset(_preset.seq_slides, 0, sizeof(_preset.seq_slides));
      refreshSequencerUi();
      showToast("Патерн очищено");
      break;

    case VIEW_DRUM_SEQ:
    {
      const uint8_t inv_bit = static_cast<uint8_t>(~(1u << _drum_edit_track));
      for (uint8_t s = 0u; s < SEQ_MAX_STEPS; ++s)
      {
        _preset.drum_masks[s] &= inv_bit;
        _preset.drum_accents[s] &= inv_bit;
      }
      _synth.clearDrumTrack(static_cast<DrumType>(_drum_edit_track));
      refreshDrumSeqUi();
      String msg = "Очищено: ";
      msg += DRUM_TRACK_NAMES[_drum_edit_track];
      showToast(msg.c_str());
      break;
    }

    case VIEW_TEXT_INPUT:
    {
      const String name = _name_tb ? _name_tb->getText() : String();
      if (name.isEmpty())
      {
        showToast(STR_ERR_EMPTY_NAME);
        return;
      }

      if (_text_input_mode == INPUT_SAVE_PRESET)
      {
        const bool ok = savePreset(name);
        showContextMenu(true);
        showToast(ok ? STR_MSG_SAVED : STR_MSG_IO_FAIL);
      }
      else
      {
        String path = STR_SYNTH_DIR;
        path += "/";
        path += name;
        if (!hasExtensionIgnoreCase(path, STR_EXT_WAV))
          path += STR_EXT_WAV;
        showMainTmpl();
        startWavIoTask(path, true, false);
      }
      break;
    }

    default:
      break;
  }
}

void SynthContext::handleBackspaceClick()
{
  switch (_view_mode)
  {
    case VIEW_MAIN:
      _synth.allNotesOff();
      break;

    case VIEW_CONTEXT_MENU:
      showMainTmpl();
      break;

    case VIEW_SETTINGS_MENU:
    case VIEW_FILE_LIST:
      showContextMenu(true);
      break;

    case VIEW_SEQUENCER:
      _preset.seq_counts[_seq_cursor_step] = 0u;
      _preset.seq_accents[_seq_cursor_step] = 0u;
      _preset.seq_slides[_seq_cursor_step] = 0u;
      _synth.clearSeqStep(_seq_cursor_step);
      refreshSequencerUi();
      break;

    case VIEW_DRUM_SEQ:
      _preset.drum_masks[_drum_cursor_step] = 0u;
      _preset.drum_accents[_drum_cursor_step] = 0u;
      for (uint8_t d = 0u; d < DRUM_TRACK_COUNT; ++d)
        _synth.setDrumStep(_drum_cursor_step, static_cast<DrumType>(d), false, false);
      refreshDrumSeqUi();
      break;

    case VIEW_TEXT_INPUT:
      if (_name_tb)
        _name_tb->removeLastChar();
      break;

    default:
      break;
  }
}

void SynthContext::handleBackspaceHold()
{
  switch (_view_mode)
  {
    case VIEW_MAIN:
      exitToMenu();
      break;

    case VIEW_CONTEXT_MENU:
    case VIEW_SETTINGS_MENU:
    case VIEW_FILE_LIST:
      showMainTmpl();
      break;

    case VIEW_TEXT_INPUT:
      showContextMenu(true);
      break;

    case VIEW_SEQUENCER:
    case VIEW_DRUM_SEQ:
      if (_return_to_menu)
        showContextMenu(true);
      else
        showMainTmpl();
      break;

    default:
      break;
  }
}

void SynthContext::handleKeyDownUi(uint8_t keycode, uint8_t modifiers, uint8_t ascii)
{
  const bool shift = (modifiers & MOD_SHIFT_MASK) != 0u;
  const bool ctrl = (modifiers & MOD_CTRL_MASK) != 0u;

  if (keycode == Input::KEY_ENTER || keycode == Input::KEY_ENTER_KP)
  {
    if (!_enter_down)
    {
      _enter_down = true;
      _enter_hold_handled = false;
      _enter_down_ts = millis();
    }
    return;
  }

  if (keycode == Input::KEY_BACKSPACE)
  {
    if (!_bs_down)
    {
      _bs_down = true;
      _bs_hold_handled = false;
      _bs_down_ts = millis();
    }
    return;
  }

  if (_view_mode == VIEW_TEXT_INPUT)
  {
    if (keycode == Input::KEY_ESCAPE)
    {
      showContextMenu(true);
      return;
    }

    const bool is_valid_char = (ascii >= 'a' && ascii <= 'z') ||
        (ascii >= 'A' && ascii <= 'Z') ||
        (ascii >= '0' && ascii <= '9') ||
        ascii == '_' || ascii == '-';
    if (is_valid_char && _name_tb && _name_tb->getLen() < 24u)
      _name_tb->addChar(static_cast<char>(ascii));

    return;
  }

  if (keycode == Input::KEY_ESCAPE)
  {
    if (_view_mode == VIEW_MAIN)
      _synth.stopAllSound();
    else if (_view_mode == VIEW_CONTEXT_MENU)
      showMainTmpl();
    else if (_view_mode == VIEW_SETTINGS_MENU || _view_mode == VIEW_FILE_LIST)
      showContextMenu(true);
    else if (_return_to_menu)
      showContextMenu(true);
    else
      showMainTmpl();
    return;
  }

  if (_view_mode == VIEW_CONTEXT_MENU && _context_menu)
  {
    if (keycode == Input::KEY_UP_ARROW)
      _context_menu->focusUp();
    else if (keycode == Input::KEY_DOWN_ARROW)
      _context_menu->focusDown();
    return;
  }

  if (_view_mode == VIEW_FILE_LIST && _file_menu)
  {
    if (keycode == Input::KEY_UP_ARROW)
      _file_menu->focusUp();
    else if (keycode == Input::KEY_DOWN_ARROW)
      _file_menu->focusDown();
    return;
  }

  if (_view_mode == VIEW_SETTINGS_MENU && _settings_menu)
  {
    if (keycode == Input::KEY_UP_ARROW)
    {
      _settings_menu->focusUp();
      return;
    }
    if (keycode == Input::KEY_DOWN_ARROW)
    {
      _settings_menu->focusDown();
      return;
    }
    if (keycode == Input::KEY_LEFT_ARROW)
    {
      adjustSetting(-1, shift);
      return;
    }
    if (keycode == Input::KEY_RIGHT_ARROW)
    {
      adjustSetting(1, shift);
      return;
    }
  }

  if (keycode == Input::KEY_TAB)
  {
    if (_view_mode == VIEW_MAIN)
    {
      if (shift)
        showDrumSeqTmpl(false);
      else
        showSequencerTmpl(false);
    }
    else if (_view_mode == VIEW_SEQUENCER)
    {
      if (shift)
        showDrumSeqTmpl(_return_to_menu);
      else if (_return_to_menu)
        showContextMenu(true);
      else
        showMainTmpl();
    }
    else if (_view_mode == VIEW_DRUM_SEQ)
    {
      if (shift)
        showSequencerTmpl(_return_to_menu);
      else if (_return_to_menu)
        showContextMenu(true);
      else
        showMainTmpl();
    }
    return;
  }

  switch (keycode)
  {
    case HID_KEY_F1:
      _preset.wave_type = wrapEnum(_preset.wave_type, WAVE_TYPE_COUNT, 1);
      _synth.setWaveType(static_cast<WaveType>(_preset.wave_type));
      return;

    case HID_KEY_F2:
      _preset.filter_type = wrapEnum(_preset.filter_type, FILTER_TYPE_COUNT, 1);
      _synth.setFilterType(static_cast<FilterType>(_preset.filter_type));
      return;

    case HID_KEY_F3:
      if (shift)
      {
        _preset.arp_latch = _preset.arp_latch ? 0u : 1u;
        _synth.setArpLatch(_preset.arp_latch != 0u);
        showToast(_preset.arp_latch ? "Arp Latch УВІМК" : "Arp Latch ВИМК");
      }
      else
      {
        _preset.arp_mode = wrapEnum(_preset.arp_mode, ARP_MODE_COUNT, 1);
        _synth.setArpMode(static_cast<ArpMode>(_preset.arp_mode));
      }
      return;

    case HID_KEY_F4:
      _preset.scale_type = wrapEnum(_preset.scale_type, SCALE_TYPE_COUNT, 1);
      _synth.setScale(static_cast<ScaleType>(_preset.scale_type), _preset.scale_root);
      return;

    case HID_KEY_F5:
    {
      cyclePotBank();
      String msg = "Банк: ";
      msg += POT_BANK_NAMES[_preset.pot_bank];
      showToast(msg.c_str());
      return;
    }

    case HID_KEY_F6:
      if (shift)
      {
        _drum_playing = !_drum_playing;
        _synth.setDrumEnabled(_drum_playing);
      }
      else
      {
        _seq_playing = !_seq_playing;
        _synth.setSeqEnabled(_seq_playing);
      }
      return;

    case HID_KEY_F7:
      if (shift)
      {
        _drum_recording = !_drum_recording;
        _synth.setDrumRecord(_drum_recording);
      }
      else
      {
        _seq_recording = !_seq_recording;
        _synth.setSeqRecord(_seq_recording);
      }
      return;

    case HID_KEY_F8:
      if (shift)
      {
        _synth.tapTempo();
        _preset.bpm = _synth.getBpm();
      }
      else
      {
        _preset.metronome_enabled = _preset.metronome_enabled ? 0u : 1u;
        _synth.setMetronome(_preset.metronome_enabled != 0u);
      }
      return;

    case HID_KEY_F9:
      triggerSmartLooper();
      return;

    case HID_KEY_F10:
      if (_synth.getLooperState() == LooperState::PLAYING)
        _synth.stopLoop();
      else
        _synth.playLoop();
      return;

    case HID_KEY_F11:
      _synth.clearLoop();
      showToast("Лупер очищено");
      return;

    case HID_KEY_F12:
      _preset.pots_enabled = _preset.pots_enabled ? 0u : 1u;
      _pots_inited = false;
      showToast(_preset.pots_enabled ? "Потенціометри УВІМК" : "Потенціометри ВИМК");
      return;

    case HID_KEY_BRACKET_LEFT:
      if (_preset.octave_shift > -3)
      {
        --_preset.octave_shift;
        _synth.setOctaveShift(_preset.octave_shift);
      }
      return;

    case HID_KEY_BRACKET_RIGHT:
      if (_preset.octave_shift < 3)
      {
        ++_preset.octave_shift;
        _synth.setOctaveShift(_preset.octave_shift);
      }
      return;

    case HID_KEY_MINUS:
      _preset.bpm -= shift ? 1.0f : 5.0f;
      if (_preset.bpm < MIN_BPM)
        _preset.bpm = MIN_BPM;
      _synth.setBpm(_preset.bpm);
      return;

    case HID_KEY_EQUAL:
      _preset.bpm += shift ? 1.0f : 5.0f;
      if (_preset.bpm > MAX_BPM)
        _preset.bpm = MAX_BPM;
      _synth.setBpm(_preset.bpm);
      return;

    case HID_KEY_COMMA:
      adjustLoopSpeed(-1, shift);
      return;

    case HID_KEY_PERIOD:
      adjustLoopSpeed(1, shift);
      return;

    case HID_KEY_SLASH:
      _preset.loop_reverse = _preset.loop_reverse ? 0u : 1u;
      _synth.setLoopReverse(_preset.loop_reverse != 0u);
      showToast(_preset.loop_reverse ? "Лупер: Реверс УВІМК" : "Лупер: Вперед");
      return;

    case HID_KEY_BACKSLASH:
      _synth.resetTransport();
      showToast("Такт скинуто");
      return;

    default:
      break;
  }

  if (_view_mode == VIEW_SEQUENCER)
  {
    if (keycode == Input::KEY_LEFT_ARROW)
    {
      _seq_cursor_step = (_seq_cursor_step == 0u) ? static_cast<uint8_t>(_preset.seq_length - 1u) : static_cast<uint8_t>(_seq_cursor_step - 1u);
      refreshSequencerUi();
      return;
    }
    if (keycode == Input::KEY_RIGHT_ARROW)
    {
      _seq_cursor_step = static_cast<uint8_t>((_seq_cursor_step + 1u) % _preset.seq_length);
      refreshSequencerUi();
      return;
    }
    if (keycode == Input::KEY_UP_ARROW)
    {
      const uint8_t step_val = shift ? 12u : 1u;
      _seq_edit_note = (_seq_edit_note + step_val <= MIDI_MAX) ? static_cast<uint8_t>(_seq_edit_note + step_val) : MIDI_MAX;
      refreshSequencerUi();
      return;
    }
    if (keycode == Input::KEY_DOWN_ARROW)
    {
      const uint8_t step_val = shift ? 12u : 1u;
      _seq_edit_note = (_seq_edit_note >= MIDI_MIN + step_val) ? static_cast<uint8_t>(_seq_edit_note - step_val) : MIDI_MIN;
      refreshSequencerUi();
      return;
    }
    if (keycode == HID_KEY_SPACE)
    {
      if (shift)
        _preset.seq_slides[_seq_cursor_step] = _preset.seq_slides[_seq_cursor_step] ? 0u : 1u;
      else
        _preset.seq_accents[_seq_cursor_step] = _preset.seq_accents[_seq_cursor_step] ? 0u : 1u;
      syncSequencerToSynth();
      refreshSequencerUi();
      return;
    }
  }

  if (_view_mode == VIEW_DRUM_SEQ)
  {
    if (keycode == Input::KEY_LEFT_ARROW)
    {
      _drum_cursor_step = (_drum_cursor_step == 0u) ? static_cast<uint8_t>(_preset.drum_length - 1u) : static_cast<uint8_t>(_drum_cursor_step - 1u);
      refreshDrumSeqUi();
      return;
    }
    if (keycode == Input::KEY_RIGHT_ARROW)
    {
      _drum_cursor_step = static_cast<uint8_t>((_drum_cursor_step + 1u) % _preset.drum_length);
      refreshDrumSeqUi();
      return;
    }
    if (keycode == Input::KEY_UP_ARROW)
    {
      _drum_edit_track = wrapEnum(_drum_edit_track, DRUM_TRACK_COUNT, -1);
      refreshDrumSeqUi();
      return;
    }
    if (keycode == Input::KEY_DOWN_ARROW)
    {
      _drum_edit_track = wrapEnum(_drum_edit_track, DRUM_TRACK_COUNT, 1);
      refreshDrumSeqUi();
      return;
    }
    if (keycode == HID_KEY_SPACE)
    {
      const uint8_t bit = static_cast<uint8_t>(1u << _drum_edit_track);
      const bool next_acc = (_preset.drum_accents[_drum_cursor_step] & bit) == 0u;
      if (next_acc)
      {
        _preset.drum_masks[_drum_cursor_step] |= bit;
        _preset.drum_accents[_drum_cursor_step] |= bit;
      }
      else
      {
        _preset.drum_accents[_drum_cursor_step] = static_cast<uint8_t>(_preset.drum_accents[_drum_cursor_step] & ~bit);
      }
      const bool active = (_preset.drum_masks[_drum_cursor_step] & bit) != 0u;
      _synth.setDrumStep(_drum_cursor_step, static_cast<DrumType>(_drum_edit_track), active, next_acc);
      refreshDrumSeqUi();
      return;
    }
  }

  if (_view_mode == VIEW_MAIN && keycode == HID_KEY_SPACE)
  {
    if (shift)
      _synth.stopAllSound();
    else
      _synth.allNotesOff();
    return;
  }

  for (uint8_t d = 0u; d < DRUM_TRACK_COUNT; ++d)
  {
    if (KEYPAD_DRUM_KEYCODES[d] == keycode)
    {
      _drum_edit_track = d;
      _synth.triggerDrum(static_cast<DrumType>(d), shift ? 1.3f : 1.0f);
      if (_view_mode == VIEW_DRUM_SEQ)
        refreshDrumSeqUi();
      else if (_view_mode == VIEW_SETTINGS_MENU && _settings_cat == CAT_DRUMS)
        refreshAllSettingLabels();
      return;
    }
  }

  const bool direct_drum_pads = (_view_mode == VIEW_DRUM_SEQ) ||
      (_view_mode == VIEW_SETTINGS_MENU && _settings_cat == CAT_DRUMS);
  if (direct_drum_pads || ctrl)
  {
    for (uint8_t d = 0u; d < DRUM_TRACK_COUNT; ++d)
    {
      if (DRUM_PAD_KEYCODES[d] == keycode)
      {
        _drum_edit_track = d;
        _synth.triggerDrum(static_cast<DrumType>(d), shift ? 1.3f : 1.0f);
        if (_view_mode == VIEW_DRUM_SEQ)
          refreshDrumSeqUi();
        else if (_view_mode == VIEW_SETTINGS_MENU && _settings_cat == CAT_DRUMS)
          refreshAllSettingLabels();
        return;
      }
    }
  }

  const int8_t piano_idx = keycodeToPianoIndex(keycode);
  if (piano_idx >= 0)
  {
    if (_held_piano_midi[piano_idx] >= 0)
      return;

    const uint8_t midi = static_cast<uint8_t>(BASE_C_MIDI + piano_idx);
    _held_piano_midi[piano_idx] = static_cast<int8_t>(midi);
    _synth.noteOnMidi(midi);

    if (_view_mode == VIEW_SEQUENCER)
    {
      _seq_edit_note = midi;
      toggleSequencerNote(midi);
    }
  }
}

void SynthContext::handleKeyUpUi(uint8_t keycode)
{
  if (keycode == Input::KEY_ENTER || keycode == Input::KEY_ENTER_KP)
  {
    if (_enter_down && !_enter_hold_handled)
      handleEnterClick();
    _enter_down = false;
    _enter_hold_handled = false;
    return;
  }

  if (keycode == Input::KEY_BACKSPACE)
  {
    if (_bs_down && !_bs_hold_handled)
      handleBackspaceClick();
    _bs_down = false;
    _bs_hold_handled = false;
    return;
  }

  const int8_t piano_idx = keycodeToPianoIndex(keycode);
  if (piano_idx >= 0 && _held_piano_midi[piano_idx] >= 0)
  {
    const uint8_t midi = static_cast<uint8_t>(_held_piano_midi[piano_idx]);
    _held_piano_midi[piano_idx] = -1;
    _synth.noteOffMidi(midi);
  }
}

int8_t SynthContext::keycodeToPianoIndex(uint8_t keycode) const
{
  for (uint8_t i = 0u; i < PIANO_KEY_COUNT; ++i)
    if (PIANO_KEYCODES[i] == keycode)
      return static_cast<int8_t>(i);
  return -1;
}

String SynthContext::midiToNoteName(uint8_t midi_note) const
{
  const int8_t octave = static_cast<int8_t>(midi_note / 12u) - 1;
  String name = NOTE_NAMES[midi_note % 12u];
  name += octave;
  return name;
}

void SynthContext::exitToMenu()
{
  if (_io_busy)
  {
    showToast(STR_ERR_IO_BUSY);
    return;
  }

  _is_exiting = true;
  _input.onKeyPressed(nullptr, nullptr);
  _input.onKeyReleased(nullptr, nullptr);
  _synth.stopAllSound();
  openContext(new MenuContext());
}

void SynthContext::__keyPressedHandler(const EspUsbHostKeyboardEvent& event, void* arg)
{
  SynthContext* self = static_cast<SynthContext*>(arg);
  if (self->_is_exiting)
    return;

  const uint8_t keycode = event.keycode;
  const uint8_t modifiers = event.modifiers;
  const uint8_t ascii = event.ascii;
  self->post([self, keycode, modifiers, ascii]()
             { self->handleKeyDownUi(keycode, modifiers, ascii); });
}

void SynthContext::__keyReleasedHandler(const EspUsbHostKeyboardEvent& event, void* arg)
{
  SynthContext* self = static_cast<SynthContext*>(arg);
  if (self->_is_exiting)
    return;

  const uint8_t keycode = event.keycode;
  self->post([self, keycode]()
             { self->handleKeyUpUi(keycode); });
}

#endif  // defined(KEYBOARD_SUPPORT) && !defined(CONFIG_IDF_TARGET_ESP32)
