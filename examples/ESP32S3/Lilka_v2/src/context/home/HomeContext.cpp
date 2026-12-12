#include "HomeContext.h"

#include "../WidgetCreator.h"
#include "../resources/ico/battery.h"
#include "context/menu/MenuContext.h"
#include "lib/synth/SynthGenerator.h"
#include "manager/SettingsManager.h"
#include "manager/res/JpegLoader.h"
#include "res/def_wpp.h"
#include "util/volt_util.h"

#define UPD_DISPLAY_INTERVAL_MS 5000UL

#define PIN_VOLT 4
#define R_DIV_K 0.7268f
#define SAMPLES_NUM 128

struct DemoNote
{
  uint8_t midi;
  uint32_t hold_ms;
};

static constexpr uint8_t DEMO_REST{0xFFu};
static constexpr uint8_t DEMO_CHORD_COUNT{4u};
static constexpr uint8_t DEMO_CHORD_NOTES{3u};
static constexpr uint8_t DEMO_CHORDS[DEMO_CHORD_COUNT][DEMO_CHORD_NOTES]{
    {57u, 60u, 64u},  // Am (A3, C4, E4)
    {53u, 57u, 60u},  // F  (F3, A3, C4)
    {55u, 60u, 64u},  // C  (G3, C4, E4)
    {55u, 59u, 62u}   // G  (G3, B3, D4)
};

static constexpr DemoNote DEMO_LEAD_MELODY[]{
    {69u, 320u},  // A4
    {72u, 320u},  // C5
    {76u, 480u},  // E5
    {74u, 240u},  // D5
    {72u, 240u},  // C5
    {71u, 400u},  // B4
    {69u, 240u},  // A4
    {67u, 240u},  // G4
    {69u, 900u}   // A4 (утримання з вібрато)
};

static constexpr uint8_t DEMO_SEQ_BASS[16]{
    45u, 45u, 57u, 45u,
    45u, DEMO_REST, 55u, 43u,
    41u, 41u, 53u, 41u,
    43u, 43u, 55u, 40u};

static constexpr DemoNote DEMO_OVERDUB_MELODY[]{
    {76u, 420u},  // E5
    {74u, 420u},  // D5
    {72u, 420u},  // C5
    {71u, 420u}   // B4
};

/**
 * @brief Програє демо-мелодію з поетапною перевіркою поліфонії, фільтра, LFO,
 *        ефектів, арпеджіатора, крокового секвенсора та лупера (без метронома).
 *
 * @param synth Ініціалізований екземпляр SynthGenerator.
 */
void playSynthDemo(pixeler::SynthGenerator& synth)
{
  if (!synth.isInited())
  {
    log_e("playSynthDemo: синтезатор не ініціалізовано");
    return;
  }

  // Базове скидання стану перед стартом демо
  synth.stopAllSound();
  synth.stopLoop();
  synth.clearLoop();
  synth.clearSeq();
  synth.setSeqEnabled(false);
  synth.setSeqRecord(false);
  synth.setArpMode(pixeler::ArpMode::OFF);
  synth.setMetronome(false);
  synth.setBpm(120.0f);
  synth.setSwing(0.0f);
  synth.setOctaveShift(0);
  synth.setDetune(0.5f);
  synth.setScale(pixeler::ScaleType::CHROMATIC, 0u);
  synth.setNoteQuantize(pixeler::QuantizeGrid::OFF);
  synth.setLoopQuantize(pixeler::QuantizeGrid::OFF);
  synth.setMasterVolume(0.5f);

  // ---------------------------------------------------------------------------
  // Етап 1: Поліфонія (акорди Am-F-C-G) + ADSR + Filter Sweep + Chorus + Reverb
  // ---------------------------------------------------------------------------
  log_i("SynthDemo [1/4]: Поліфонія, ADSR, Low-Pass Sweep, Chorus, Reverb");

  synth.setWaveType(pixeler::WaveType::SAW);
  synth.setMonoMode(false);
  synth.setGlide(0.0f);
  synth.setAttack(0.18f);
  synth.setDecay(0.35f);
  synth.setSustain(0.65f);
  synth.setRelease(0.32f);

  synth.setFilterType(pixeler::FilterType::LOW_PASS);
  synth.setFilterCutoff(0.22f);
  synth.setFilterResonance(0.35f);
  synth.setFilterEnvAmount(0.65f);

  synth.setLfoTarget(pixeler::LfoTarget::OFF);
  synth.setDrive(0.0f);
  synth.setBitcrush(0.0f);
  synth.setDelayMix(0.0f);
  synth.setChorusMix(0.45f);
  synth.setReverbRoomSize(0.65f);
  synth.setReverbDamping(0.40f);
  synth.setReverbMix(0.35f);

  float cutoff{0.22f};
  for (uint8_t c{0u}; c < DEMO_CHORD_COUNT; ++c)
  {
    for (uint8_t n{0u}; n < DEMO_CHORD_NOTES; ++n)
      synth.noteOnMidi(DEMO_CHORDS[c][n]);

    // Плавно відкриваємо зріз фільтра протягом звучання акорду
    for (uint8_t step{0u}; step < 10u; ++step)
    {
      cutoff += 0.015f;
      synth.setFilterCutoff(cutoff);
      delay(100u);
    }

    for (uint8_t n{0u}; n < DEMO_CHORD_NOTES; ++n)
      synth.noteOffMidi(DEMO_CHORDS[c][n]);

    delay(150u);
  }

  // ---------------------------------------------------------------------------
  // Етап 2: Моно-лід + Легато Glide + Pulse PWM LFO + Вібрато + Drive + Delay
  // ---------------------------------------------------------------------------
  log_i("SynthDemo [2/4]: Mono Legato + Glide, Pulse PWM/Pitch LFO, Drive, Delay");

  synth.setWaveType(pixeler::WaveType::PULSE);
  synth.setPulseWidth(0.35f);
  synth.setMonoMode(true);
  synth.setGlide(0.42f);
  synth.setAttack(0.04f);
  synth.setDecay(0.25f);
  synth.setSustain(0.75f);
  synth.setRelease(0.28f);

  synth.setFilterType(pixeler::FilterType::LOW_PASS);
  synth.setFilterCutoff(0.68f);
  synth.setFilterResonance(0.25f);
  synth.setFilterEnvAmount(0.62f);

  synth.setLfoTarget(pixeler::LfoTarget::PULSE_WIDTH);
  synth.setLfoWave(pixeler::LfoWave::SINE);
  synth.setLfoRate(0.30f);
  synth.setLfoDepth(0.60f);

  synth.setDrive(0.32f);
  synth.setChorusMix(0.20f);
  synth.setDelayTime(0.38f);
  synth.setDelayFeedback(0.45f);
  synth.setDelayMix(0.35f);
  synth.setReverbMix(0.20f);

  const uint32_t lead_count = sizeof(DEMO_LEAD_MELODY) / sizeof(DEMO_LEAD_MELODY[0]);
  uint8_t prev_note{DEMO_REST};

  for (uint32_t i{0u}; i < lead_count; ++i)
  {
    const DemoNote& note = DEMO_LEAD_MELODY[i];
    const bool is_last = (i + 1u == lead_count);

    // На останній довгій ноті перемикаємо LFO на вібрато висоти (PITCH)
    if (is_last)
    {
      synth.setLfoTarget(pixeler::LfoTarget::PITCH);
      synth.setLfoRate(0.55f);
      synth.setLfoDepth(0.25f);
    }

    // Перекриття noteOn перед noteOff попередньої ноти активує легато-портаменто
    synth.noteOnMidi(note.midi);
    if (prev_note != DEMO_REST)
    {
      delay(20u);
      synth.noteOffMidi(prev_note);
      delay(note.hold_ms - 20u);
    }
    else
    {
      delay(note.hold_ms);
    }

    prev_note = note.midi;
  }

  if (prev_note != DEMO_REST)
    synth.noteOffMidi(prev_note);

  // Даємо дозвучати повторам ділею та реверберації
  delay(800u);

  // ---------------------------------------------------------------------------
  // Етап 3: Арпеджіатор (UP_DOWN, 2 октави) + LFO на Cutoff + Bitcrusher
  // ---------------------------------------------------------------------------
  log_i("SynthDemo [3/4]: Арпеджіатор UP_DOWN (2 окт.), LFO Cutoff, Bitcrusher");

  synth.setWaveType(pixeler::WaveType::SQUARE);
  synth.setMonoMode(false);
  synth.setGlide(0.0f);
  synth.setDrive(0.0f);
  synth.setDelayMix(0.22f);
  synth.setChorusMix(0.25f);
  synth.setReverbMix(0.18f);

  synth.setAttack(0.02f);
  synth.setDecay(0.20f);
  synth.setSustain(0.45f);
  synth.setRelease(0.15f);
  synth.setSeqGate(0.55f);

  synth.setFilterType(pixeler::FilterType::LOW_PASS);
  synth.setFilterCutoff(0.52f);
  synth.setFilterResonance(0.48f);
  synth.setFilterEnvAmount(0.65f);

  synth.setLfoTarget(pixeler::LfoTarget::CUTOFF);
  synth.setLfoWave(pixeler::LfoWave::TRIANGLE);
  synth.setLfoRate(0.25f);
  synth.setLfoDepth(0.55f);

  synth.setArpMode(pixeler::ArpMode::UP_DOWN);
  synth.setArpRate(pixeler::QuantizeGrid::STEP_16TH);
  synth.setArpOctaves(2u);

  // Чистий арпеджіатор на акорді Am
  for (uint8_t n{0u}; n < DEMO_CHORD_NOTES; ++n)
    synth.noteOnMidi(DEMO_CHORDS[0][n]);

  delay(1600u);

  for (uint8_t n{0u}; n < DEMO_CHORD_NOTES; ++n)
    synth.noteOffMidi(DEMO_CHORDS[0][n]);

  // Додаємо Bitcrusher на акорді F
  synth.setBitcrush(0.38f);
  for (uint8_t n{0u}; n < DEMO_CHORD_NOTES; ++n)
    synth.noteOnMidi(DEMO_CHORDS[1][n]);

  delay(1600u);

  synth.allNotesOff();
  synth.setArpMode(pixeler::ArpMode::OFF);
  synth.setBitcrush(0.0f);
  synth.setLfoTarget(pixeler::LfoTarget::OFF);
  delay(350u);

  // ---------------------------------------------------------------------------
  // Етап 4: 16-кроковий секвенсор (свінг + акценти) + Лупер (запис і овердаб)
  // ---------------------------------------------------------------------------
  log_i("SynthDemo [4/4]: Секвенсор (свінг + акценти) та Лупер (запис + овердаб)");

  synth.setWaveType(pixeler::WaveType::SAW);
  synth.setAttack(0.01f);
  synth.setDecay(0.18f);
  synth.setSustain(0.25f);
  synth.setRelease(0.10f);
  synth.setFilterType(pixeler::FilterType::LOW_PASS);
  synth.setFilterCutoff(0.42f);
  synth.setFilterResonance(0.45f);
  synth.setFilterEnvAmount(0.85f);
  synth.setDrive(0.22f);
  synth.setChorusMix(0.15f);
  synth.setDelayMix(0.0f);
  synth.setReverbMix(0.12f);

  synth.setSwing(0.25f);
  synth.setSeqLength(16u);
  synth.setSeqGate(0.45f);
  synth.clearSeq();

  for (uint8_t step{0u}; step < 16u; ++step)
  {
    const uint8_t note = DEMO_SEQ_BASS[step];
    if (note != DEMO_REST)
      synth.setSeqStep(step, note, (step & 3u) == 0u);
  }

  // Прослуховуємо 1 такт секвенсора (2000 мс при 120 BPM)
  synth.setSeqEnabled(true);
  delay(2000u);

  // Якщо лупер виділений (max_loop_sec > 0), записуємо бас і накладаємо овердаб
  if (synth.startLoopRecord())
  {
    log_i("SynthDemo: запис базової доріжки лупера...");
    delay(2000u);
    synth.stopLoopRecord();
    synth.setSeqEnabled(false);
    delay(30u);

    // Міняємо тембр на Band-Pass лід для накладання поверх записаного басу
    synth.setFilterType(pixeler::FilterType::BAND_PASS);
    synth.setFilterCutoff(0.62f);
    synth.setFilterResonance(0.42f);
    synth.setFilterEnvAmount(0.55f);
    synth.setAttack(0.03f);
    synth.setDecay(0.22f);
    synth.setSustain(0.55f);
    synth.setRelease(0.20f);
    synth.setDrive(0.0f);
    synth.setChorusMix(0.40f);
    synth.setDelayMix(0.25f);
    synth.setLoopVolume(0.85f);
    synth.setOverdubFeedback(0.95f);

    if (synth.startOverdub())
    {
      log_i("SynthDemo: овердаб Band-Pass мелодії поверх басу...");
      const uint32_t od_count = sizeof(DEMO_OVERDUB_MELODY) / sizeof(DEMO_OVERDUB_MELODY[0]);
      for (uint32_t i{0u}; i < od_count; ++i)
      {
        synth.noteOnMidi(DEMO_OVERDUB_MELODY[i].midi);
        delay(DEMO_OVERDUB_MELODY[i].hold_ms);
        synth.noteOffMidi(DEMO_OVERDUB_MELODY[i].midi);
        delay(80u);
      }
      synth.stopOverdub();
    }

    // Прослуховуємо два повні цикли записаного двошарового лупу
    log_i("SynthDemo: відтворення двошарового лупу...");
    delay(4000u);

    synth.stopLoop();
    synth.clearLoop();
  }
  else
  {
    delay(2000u);
    synth.setSeqEnabled(false);
  }

  // Повертаємо чистий пресет, щоб одразу можна було грати кнопками вручну
  synth.allNotesOff();
  synth.setSwing(0.0f);
  synth.setWaveType(pixeler::WaveType::SAW);
  synth.setFilterType(pixeler::FilterType::LOW_PASS);
  synth.setFilterCutoff(0.75f);
  synth.setFilterResonance(0.20f);
  synth.setFilterEnvAmount(0.75f);
  synth.setChorusMix(0.30f);
  synth.setDelayMix(0.0f);
  synth.setReverbMix(0.20f);

  log_i("SynthDemo завершено");
}

HomeContext::HomeContext()
{
  setCpuFrequency(FREQ_MIN);
  // setCpuFrequency(FREQ_MAX);
  // SynthGenerator _synth;
  // if (_synth.init(44100u, 10u))
  //   playSynthDemo(_synth);

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  Image* wallpp_img = new Image(ID_WALLPAPER);
  layout->addWidget(wallpp_img);

  bool is_loaded_wpp = false;

  String walpp_path = SettingsManager::get(STR_WALLPP_FILENAME);
  if (!walpp_path.isEmpty())
  {
    const int32_t dot = walpp_path.lastIndexOf('.');
    String extension = dot >= 0 ? walpp_path.substring(dot) : String();
    extension.toLowerCase();
    if (extension == ".jpg" || extension == ".jpeg")
    {
      JpegLoader loader;
      _wall_res = loader.load(walpp_path.c_str());
    }
    else
    {
      BmpLoader loader;
      _wall_res = loader.load(walpp_path.c_str());
    }

    if (_wall_res)
    {
      is_loaded_wpp = true;
      wallpp_img->setWidth(_wall_res->getWidth());
      wallpp_img->setHeight(_wall_res->getHeight());
      wallpp_img->setSrc(static_cast<const uint16_t*>(_wall_res->getData()));
    }
  }

  if (!is_loaded_wpp)
  {
    wallpp_img->setWidth(UI_WIDTH);
    wallpp_img->setHeight(UI_HEIGHT);
    wallpp_img->setSrc(DEF_WPP_IMG);
  }

  _batt_volt_lbl = new Label(ID_BAT_LVL);
  _batt_volt_lbl->setTextColor(THEME_TEXT);
  layout->addWidget(_batt_volt_lbl);
  _batt_volt_lbl->setText(STR_EMPTY_BAT);
  _batt_volt_lbl->setWidth(ICO_BATTERY_WIDTH);
  _batt_volt_lbl->setHeight(ICO_BATTERY_HEIGHT);
  _batt_volt_lbl->setFont(font_5x7);
  _batt_volt_lbl->setAlign(Label::ALIGN_CENTER);
  _batt_volt_lbl->setGravity(Label::GRAVITY_CENTER);
  _batt_volt_lbl->setPos(UI_WIDTH - DISPLAY_PADDING - _batt_volt_lbl->getWidth() - DISPLAY_CUTOUT, DISPLAY_PADDING);
  _batt_volt_lbl->setTransparent(true);

  _batt_ico = new Image(1);
  _batt_volt_lbl->setBackImg(_batt_ico);
  _batt_ico->setWidth(_batt_volt_lbl->getWidth());
  _batt_ico->setHeight(_batt_volt_lbl->getHeight());
  _batt_ico->setSrc(ICO_BATTERY);
  _batt_ico->setTransparent(true);

  updateBattVoltage();
}

HomeContext::~HomeContext()
{
  delete _batt_ico;
  delete _wall_res;
}

bool HomeContext::loop()
{
  return true;
}

void HomeContext::update()
{
  if (_input.isReleased(BtnID::BTN_OK))
  {
    openContext(new MenuContext());
  }

  if (millis() - _upd_timer > UPD_DISPLAY_INTERVAL_MS)
  {
    _upd_timer = millis();
    updateBattVoltage();
  }
}

void HomeContext::updateBattVoltage()
{
  float bat_voltage = readPinVoltage(PIN_VOLT, SAMPLES_NUM, R_DIV_K);
  String volt_str = String(bat_voltage);
  _batt_volt_lbl->setText(volt_str);

  getLayout()->drawForced();
}
