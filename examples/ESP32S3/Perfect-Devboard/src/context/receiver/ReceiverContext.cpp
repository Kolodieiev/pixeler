#include "ReceiverContext.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>

#include "../WidgetCreator.h"
#include "bus/I2C_BusGuard.h"
#include "bus/I2S_Out_Bus.h"
#include "context/apps/AppsContext.h"
#include "manager/CoprocessorManager.h"
#include "manager/SettingsManager.h"
#include "widget/menu/item/SpinItem.h"
#include "widget/menu/item/ToggleItem.h"
#include "widget/toggle/ToggleSwitch.h"

using namespace pixeler;

struct BandSpec
{
  const char* name;
  const char* range_label;
  uint16_t min_freq;
  uint16_t max_freq;
  uint16_t def_freq;
  Si4732::Function function;
};

static constexpr uint8_t MAX_GPIO_PIN = SOC_GPIO_PIN_COUNT - 1;
static constexpr uint32_t I2C_FREQ = 100000;
static constexpr uint8_t SI4732_ADDR_LOW = 0x11;
static constexpr uint8_t SI4732_ADDR_HIGH = 0x63;
static constexpr uint16_t AM_SEEK_MAX_FREQ = 23000;
static constexpr uint8_t MAX_VOLUME = 63;
static constexpr uint8_t MAX_FM_AGC_GAIN = 26;
static constexpr uint8_t MAX_AM_AGC_GAIN = 37;
static constexpr uint16_t MAX_FM_ANT_CAP = 191;
static constexpr uint16_t MAX_AM_ANT_CAP = 6143;
static constexpr uint8_t MAX_RSSI_BAR = 75;
static constexpr size_t MAX_SCAN_RESULTS = 64;
static constexpr size_t MAX_BOOKMARKS = 32;
static constexpr BaseType_t I2S_TASK_CORE = 1;
static constexpr uint32_t I2S_TASK_STACK = 3072;
static constexpr UBaseType_t I2S_TASK_PRIO = 4;
static constexpr uint32_t I2S_DMA_DESC_NUM = 6;
static constexpr uint32_t I2S_DMA_FRAME_NUM = 256;
static constexpr size_t I2S_CHUNK_SAMPLES = 256;
static constexpr uint32_t I2S_READ_TIMEOUT_MS = 50;
static constexpr uint32_t I2S_STOP_TIMEOUT_MS = 500;

static constexpr unsigned long TELEMETRY_INTERVAL_MS = 350UL;
static constexpr unsigned long RDS_INTERVAL_MS = 100UL;
static constexpr unsigned long SEEK_POLL_INTERVAL_MS = 60UL;
static constexpr unsigned long SEEK_TIMEOUT_MS = 12000UL;

static constexpr uint16_t HEADER_H = DISPLAY_CUTOUT > 24 ? DISPLAY_CUTOUT : 26;
static constexpr uint16_t FOOTER_H = DISPLAY_CUTOUT > 18 ? DISPLAY_CUTOUT : 20;
static constexpr uint16_t SAFE_X = DISPLAY_CUTOUT > 0 ? DISPLAY_CUTOUT : DISPLAY_PADDING;
static constexpr uint8_t MENU_VISIBLE_ITEMS = UI_HEIGHT >= 300 ? 6 : (UI_HEIGHT >= 200 ? 5 : 4);
static constexpr uint8_t TOGGLE_W = 40;
static constexpr uint8_t TOGGLE_H = 20;
static constexpr uint8_t TOGGLE_RADIUS = 7;

static constexpr uint8_t FM_STEPS[] = {5, 10, 20};
static constexpr uint8_t AM_STEPS[] = {1, 5, 9, 10, 50, 100};
static constexpr uint16_t DIGITAL_RATES[] = {0, 32000, 44100, 48000};
static constexpr Si4732::Audio AUDIO_MODES[] = {
    Si4732::AUDIO_ANALOG,
    Si4732::AUDIO_DIGITAL,
    Si4732::AUDIO_DIGITAL_ALT,
    Si4732::AUDIO_ANALOG_DIGITAL};

static constexpr BandSpec BANDS[] = {
    {"FM", "87.5-108 МГц", 8750, 10800, 10000, Si4732::FUNCTION_FM},
    {"FM+", "64.0-108 МГц", 6400, 10800, 8750, Si4732::FUNCTION_FM},
    {"LW", "153-279 кГц", 153, 279, 198, Si4732::FUNCTION_AM},
    {"MW", "522-1710 кГц", 522, 1710, 999, Si4732::FUNCTION_AM},
    {"SW", "1711-30000 кГц", 1711, 30000, 7200, Si4732::FUNCTION_AM}};

static constexpr const char* FM_FILTER_NAMES[] = {"Авто", "110 кГц", "84 кГц", "60 кГц", "40 кГц"};
static constexpr const char* AM_FILTER_NAMES[] = {"6 кГц", "4 кГц", "3 кГц", "2 кГц", "1 кГц", "1.8 кГц", "2.5 кГц"};
static constexpr const char* AUDIO_MODE_NAMES[] = {"Аналог", "Цифр. I2S", "Цифр. alt", "Анал.+Цифр."};

static constexpr char STR_APP_TITLE[] = "Радіоприймач";
static constexpr char STR_SETTINGS_DIR[] = "si4732";
static constexpr char STR_HW_KEY[] = "si4732_hw";
static constexpr char STR_I2S_KEY[] = "si4732_i2s";
static constexpr char STR_CFG_KEY[] = "config";
static constexpr char STR_BM_KEY[] = "bookmarks";

static constexpr char STR_ERR_I2C[] = "Помилка шини I2C";
static constexpr char STR_ERR_NO_CHIP[] = "SI4732 не відповідає";
static constexpr char STR_ERR_POWER_UP[] = "Помилка запуску SI4732";
static constexpr char STR_ERR_HINT[] = "OK: налаштування   BACK: вихід";

static constexpr char STR_MAIN_HINT[] = "<> част. ^v гучн. R_UP:звук R_DN:меню";
static constexpr char STR_SEEK_HINT[] = "Пошук...  BACK/OK: зупинити";
static constexpr char STR_SETTINGS_HINT[] = "OK: ред.   BACK: назад";
static constexpr char STR_HW_HINT[] = "OK: ред.   BACK: застосувати";
static constexpr char STR_SELECT_HINT[] = "OK: обрати   BACK: назад";
static constexpr char STR_SPIN_HINT[] = "^ v: зміна  OK: ок  BACK: назад";

/**
 * @brief Переміщує вибір по колу серед елементів масиву.
 *
 * @param values Масив допустимих значень.
 * @param[in,out] value Поточне значення.
 * @param forward true для руху вперед, false назад.
 */
template <typename T, size_t N>
static void stepValue(const T (&values)[N], T& value, bool forward)
{
  size_t index = std::find(values, values + N, value) - values;
  if (index >= N)
    index = 0;

  index = (index + (forward ? 1 : N - 1)) % N;
  value = values[index];
}

/**
 * @brief Перевіряє, чи не збігається пін із заданим переліком зайнятих GPIO.
 *
 * @param pin Номер GPIO для перевірки.
 * @param busy Масив зайнятих пінів (-1 ігнорується).
 * @param count Кількість елементів у масиві.
 * @return true Якщо пін вільний і валідний, інакше false.
 */
static bool isPinAvailable(int32_t pin, const int8_t* busy, size_t count)
{
  if (!digitalPinIsValid(pin))
    return false;

  for (size_t i = 0; i < count; ++i)
    if (busy[i] >= 0 && pin == busy[i])
      return false;

  return true;
}

/**
 * @brief Знаходить наступний допустимий GPIO без колізій із зайнятими пінами.
 *
 * @param[in,out] pin Поточний номер піна.
 * @param forward Напрямок перебору.
 * @param busy Масив зайнятих пінів.
 * @param count Кількість елементів у масиві.
 */
static void stepAvailablePin(uint8_t& pin, bool forward, const int8_t* busy, size_t count)
{
  int32_t next = pin;
  for (int32_t i = 0; i <= MAX_GPIO_PIN; ++i)
  {
    next = forward ? (next >= MAX_GPIO_PIN ? 0 : next + 1) : (next <= 0 ? MAX_GPIO_PIN : next - 1);
    if (isPinAvailable(next, busy, count))
    {
      pin = static_cast<uint8_t>(next);
      return;
    }
  }
}

/**
 * @brief Перебирає пін RST включно зі станом -1 (вимкнено), уникаючи зайнятих пінів.
 *
 * @param[in,out] pin Поточний номер піна або -1.
 * @param forward Напрямок перебору.
 * @param busy Масив зайнятих пінів.
 * @param count Кількість елементів у масиві.
 */
static void stepResetPin(int8_t& pin, bool forward, const int8_t* busy, size_t count)
{
  int32_t next = pin;
  for (int32_t i = 0; i <= MAX_GPIO_PIN + 1; ++i)
  {
    next = forward ? (next >= MAX_GPIO_PIN ? -1 : next + 1) : (next <= -1 ? MAX_GPIO_PIN : next - 1);
    if (next == -1 || isPinAvailable(next, busy, count))
    {
      pin = static_cast<int8_t>(next);
      return;
    }
  }
}

/**
 * @brief Створює елемент меню SpinItem у стилі налаштувань.
 *
 * @param id Ідентифікатор елемента.
 * @param label Текст підпису.
 * @param min Мінімальне значення.
 * @param max Максимальне значення.
 * @param value Початкове значення.
 * @param step Крок зміни.
 * @param spin_width Ширина поля значення.
 * @return Новий SpinItem.
 */
static SpinItem* createSpinItem(uint16_t id, const char* label, float min, float max, float value, float step = 1.0f, uint16_t spin_width = 56)
{
  SpinItem* item = new SpinItem(id);
  item->setBackColor(COLOR_MENU_ITEM);
  item->setFocusBorderColor(THEME_FOCUS_BORDER);
  item->setFocusBackColor(COLOR_FOCUS_BACK);
  item->setChangingBorder(true);
  item->setChangingBack(true);
  item->setLabel(WidgetCreator::getItemLabel(label, font_9x15));
  item->getSpin()->setFont(font_9x15);
  item->getSpin()->setWidth(spin_width);
  item->getSpin()->setBackColor(COLOR_MENU_ITEM);
  item->getSpin()->setTextColor(THEME_TEXT);
  item->getSpin()->setStep(step);
  item->setMin(min);
  item->setMax(max);
  item->setValue(value);
  return item;
}

/**
 * @brief Створює елемент меню ToggleItem у стилі налаштувань.
 *
 * @param id Ідентифікатор елемента.
 * @param label Текст підпису.
 * @param state Початковий стан перемикача.
 * @return Новий ToggleItem.
 */
static ToggleItem* createToggleItem(uint16_t id, const char* label, bool state)
{
  ToggleItem* item = new ToggleItem(id);
  item->setBackColor(COLOR_MENU_ITEM);
  item->setFocusBorderColor(THEME_FOCUS_BORDER);
  item->setFocusBackColor(COLOR_FOCUS_BACK);
  item->setChangingBorder(true);
  item->setChangingBack(true);
  item->setLabel(WidgetCreator::getItemLabel(label, font_9x15));

  ToggleSwitch* toggle = new ToggleSwitch(1);
  toggle->setLeverColor(THEME_TOGGLE_LEVER);
  toggle->setOnColor(THEME_TOGGLE_ON);
  toggle->setOffColor(THEME_TOGGLE_OFF);
  toggle->setWidth(TOGGLE_W);
  toggle->setHeight(TOGGLE_H);
  toggle->setCornerRadius(TOGGLE_RADIUS);
  item->setToggle(toggle);
  item->setOn(state);
  return item;
}

/**
 * @brief Повертає назву режиму аудіовиходу для відображення.
 *
 * @param mode Режим аудіовиходу SI4732.
 * @return Текстова назва режиму.
 */
static const char* getAudioModeName(Si4732::Audio mode)
{
  for (size_t i = 0; i < std::size(AUDIO_MODES); ++i)
    if (AUDIO_MODES[i] == mode)
      return AUDIO_MODE_NAMES[i];

  return AUDIO_MODE_NAMES[0];
}

// -----------------------------------------------------------------------------------------------------------------------

ReceiverContext::ReceiverContext()
{
  setCpuFrequency(FREQ_MIN);
  loadHwConfig();
  loadRadioConfig();
  loadBookmarks();
  initHardware();
}

ReceiverContext::~ReceiverContext()
{
  if (_cfg_dirty)
    saveRadioConfig();

  releaseHardware();
}

bool ReceiverContext::loop()
{
  return true;
}

void ReceiverContext::update()
{
  (this->*_state_handler)();
}

// -----------------------------------------------------------------------------------------------------------------------
// Збереження та завантаження налаштувань
// -----------------------------------------------------------------------------------------------------------------------

void ReceiverContext::loadHwConfig()
{
  const String saved = SettingsManager::get(STR_HW_KEY);
  if (saved.isEmpty())
    return;

  unsigned port = 0, sda = 0, scl = 0, addr = 0, crystal = 1, audio = 0, rate = 0, gpo_out = 0, gpo_lvl = 0;
  int rst = -1;
  char tail;
  if (sscanf(saved.c_str(), "%1u,%2u,%2u,%3d,%3u,%1u,%3u,%5u,%1u,%1u%c",
             &port, &sda, &scl, &rst, &addr, &crystal, &audio, &rate, &gpo_out, &gpo_lvl, &tail) != 10)
    return;

  if (port > 1 || sda == scl || !digitalPinIsValid(sda) || !digitalPinIsValid(scl))
    return;

  if (rst != -1 && (rst < 0 || rst > MAX_GPIO_PIN || rst == static_cast<int>(sda) || rst == static_cast<int>(scl) || !digitalPinIsValid(rst)))
    return;

  if (addr != SI4732_ADDR_LOW && addr != SI4732_ADDR_HIGH)
    return;

  const Si4732::Audio audio_mode = static_cast<Si4732::Audio>(audio);
  if (std::find(std::begin(AUDIO_MODES), std::end(AUDIO_MODES), audio_mode) == std::end(AUDIO_MODES))
    return;

  if (std::find(std::begin(DIGITAL_RATES), std::end(DIGITAL_RATES), static_cast<uint16_t>(rate)) == std::end(DIGITAL_RATES))
    return;

  _hw.i2c_port = static_cast<uint8_t>(port);
  _hw.i2c_sda = static_cast<uint8_t>(sda);
  _hw.i2c_scl = static_cast<uint8_t>(scl);
  _hw.reset_pin = static_cast<int8_t>(rst);
  _hw.i2c_addr = static_cast<uint8_t>(addr);
  _hw.crystal = crystal != 0;
  _hw.audio = _hw.crystal ? Si4732::AUDIO_ANALOG : audio_mode;
  _hw.digital_rate = static_cast<uint16_t>(rate);
  _hw.gpo_outputs = static_cast<uint8_t>(gpo_out & 0x07u);
  _hw.gpo_levels = static_cast<uint8_t>(gpo_lvl & 0x07u);

  const String i2s_saved = SettingsManager::get(STR_I2S_KEY);
  if (i2s_saved.isEmpty())
    return;

  unsigned bridge = 0, sck = 0, ws = 0, sd = 0, dclk_ref = 1, amp = 0;
  if (sscanf(i2s_saved.c_str(), "%1u,%2u,%2u,%2u,%1u,%1u%c",
             &bridge, &sck, &ws, &sd, &dclk_ref, &amp, &tail) != 6)
    return;

  const int8_t reserved[] = {
      static_cast<int8_t>(_hw.i2c_sda),
      static_cast<int8_t>(_hw.i2c_scl),
      _hw.reset_pin,
      static_cast<int8_t>(PIN_I2S_OUT_BCLK),
      static_cast<int8_t>(PIN_I2S_OUT_LRC),
      static_cast<int8_t>(PIN_I2S_OUT_DOUT)};

  if (sck == ws || sck == sd || ws == sd ||
      !isPinAvailable(sck, reserved, std::size(reserved)) ||
      !isPinAvailable(ws, reserved, std::size(reserved)) ||
      !isPinAvailable(sd, reserved, std::size(reserved)))
    return;

  _hw.i2s_bridge = bridge != 0;
  _hw.i2s_sck = static_cast<uint8_t>(sck);
  _hw.i2s_ws = static_cast<uint8_t>(ws);
  _hw.i2s_sd = static_cast<uint8_t>(sd);
  _hw.i2s_dclk_ref = dclk_ref != 0;
  _hw.audio_amp = amp != 0;

  if (_hw.i2s_bridge)
  {
    _hw.crystal = false;
    if (_hw.audio == Si4732::AUDIO_ANALOG)
      _hw.audio = Si4732::AUDIO_DIGITAL;
    if (_hw.digital_rate == 0)
      _hw.digital_rate = 48000;
  }
}

void ReceiverContext::saveHwConfig()
{
  if (!_fs.isMounted())
    return;

  char buf[64];
  snprintf(buf, sizeof(buf), "%u,%u,%u,%d,%u,%u,%u,%u,%u,%u",
           _hw.i2c_port, _hw.i2c_sda, _hw.i2c_scl, static_cast<int>(_hw.reset_pin),
           _hw.i2c_addr, _hw.crystal ? 1u : 0u, static_cast<unsigned>(_hw.audio),
           _hw.digital_rate, _hw.gpo_outputs, _hw.gpo_levels);

  bool ok = SettingsManager::set(STR_HW_KEY, buf);

  snprintf(buf, sizeof(buf), "%u,%u,%u,%u,%u,%u",
           _hw.i2s_bridge ? 1u : 0u, _hw.i2s_sck, _hw.i2s_ws, _hw.i2s_sd,
           _hw.i2s_dclk_ref ? 1u : 0u, _hw.audio_amp ? 1u : 0u);

  ok = SettingsManager::set(STR_I2S_KEY, buf) && ok;
  if (!ok)
    showToast(STR_FAIL);
}

void ReceiverContext::loadRadioConfig()
{
  RadioConfig loaded;
  if (!SettingsManager::load(&loaded, sizeof(loaded), STR_CFG_KEY, STR_SETTINGS_DIR))
    return;

  if (loaded.band >= BAND_COUNT)
    loaded.band = BAND_FM;

  for (uint8_t i = 0; i < BAND_COUNT; ++i)
    if (loaded.band_freq[i] < BANDS[i].min_freq || loaded.band_freq[i] > BANDS[i].max_freq)
      loaded.band_freq[i] = BANDS[i].def_freq;

  if (std::find(std::begin(FM_STEPS), std::end(FM_STEPS), loaded.fm_step) == std::end(FM_STEPS))
    loaded.fm_step = 10;

  if (std::find(std::begin(AM_STEPS), std::end(AM_STEPS), loaded.am_step) == std::end(AM_STEPS))
    loaded.am_step = 9;

  loaded.volume = std::min<uint8_t>(loaded.volume, MAX_VOLUME);
  loaded.agc_gain = std::min<uint8_t>(loaded.agc_gain, MAX_AM_AGC_GAIN);
  loaded.fm_ant_cap = std::min<uint16_t>(loaded.fm_ant_cap, MAX_FM_ANT_CAP);
  loaded.am_ant_cap = std::min<uint16_t>(loaded.am_ant_cap, MAX_AM_ANT_CAP);
  loaded.am_avc_gain = std::clamp<uint16_t>(loaded.am_avc_gain, 121u, 903u);
  loaded.fm_soft_mute_att = std::min<uint8_t>(loaded.fm_soft_mute_att, 31u);
  loaded.fm_soft_mute_snr = std::min<uint8_t>(loaded.fm_soft_mute_snr, 15u);
  loaded.am_soft_mute_att = std::min<uint8_t>(loaded.am_soft_mute_att, 63u);
  loaded.am_soft_mute_snr = std::min<uint8_t>(loaded.am_soft_mute_snr, 63u);
  loaded.am_soft_mute_rate = std::max<uint8_t>(loaded.am_soft_mute_rate, 1u);
  loaded.am_soft_mute_slope = std::clamp<uint8_t>(loaded.am_soft_mute_slope, 1u, 5u);
  loaded.fm_filter = std::min<uint8_t>(loaded.fm_filter, Si4732::FM_FILTER_40_KHZ);
  loaded.am_filter = std::min<uint8_t>(loaded.am_filter, Si4732::AM_FILTER_2_5_KHZ);
  loaded.rds_max_err = std::min<uint8_t>(loaded.rds_max_err, 3u);
  loaded.fm_hicut_level = std::min<uint8_t>(loaded.fm_hicut_level, 7u);
  loaded.fm_seek_snr = std::min<uint8_t>(loaded.fm_seek_snr, 127u);
  loaded.fm_seek_rssi = std::min<uint8_t>(loaded.fm_seek_rssi, 127u);
  loaded.am_seek_snr = std::min<uint8_t>(loaded.am_seek_snr, 63u);
  loaded.am_seek_rssi = std::min<uint8_t>(loaded.am_seek_rssi, 63u);

  _cfg = loaded;
}

void ReceiverContext::saveRadioConfig()
{
  if (!_fs.isMounted())
    return;

  if (SettingsManager::save(&_cfg, sizeof(_cfg), STR_CFG_KEY, STR_SETTINGS_DIR))
    _cfg_dirty = false;
}

void ReceiverContext::loadBookmarks()
{
  _bookmarks.clear();
  const String raw = SettingsManager::get(STR_BM_KEY, STR_SETTINGS_DIR);
  if (raw.isEmpty())
    return;

  const char* ptr = raw.c_str();
  while (*ptr && _bookmarks.size() < MAX_BOOKMARKS)
  {
    unsigned band = 0, freq = 0;
    int consumed = 0;
    if (sscanf(ptr, "%1u:%5u%n", &band, &freq, &consumed) == 2 &&
        band < BAND_COUNT && freq >= BANDS[band].min_freq && freq <= BANDS[band].max_freq)
      _bookmarks.push_back({static_cast<uint16_t>(freq), static_cast<uint8_t>(band), 0, 0});

    const char* nl = strchr(ptr, '\n');
    if (!nl)
      break;

    ptr = nl + 1;
  }
}

void ReceiverContext::saveBookmarks()
{
  if (!_fs.isMounted())
    return;

  if (_bookmarks.empty())
  {
    SettingsManager::remove(STR_BM_KEY, STR_SETTINGS_DIR);
    return;
  }

  String data;
  data.reserve(_bookmarks.size() * 10);
  char line[16];
  for (const StationEntry& entry : _bookmarks)
  {
    snprintf(line, sizeof(line), "%u:%u\n", entry.band, entry.frequency);
    data += line;
  }

  if (!SettingsManager::set(STR_BM_KEY, data, STR_SETTINGS_DIR))
    showToast(STR_FAIL);
}

// -----------------------------------------------------------------------------------------------------------------------
// Керування апаратною частиною SI4732 та I2C
// -----------------------------------------------------------------------------------------------------------------------

void ReceiverContext::releaseHardware()
{
  if (_hw_ready)
  {
    _radio.powerDown();
    _hw_ready = false;
  }

  stopI2sBridge();

  _seeking = false;
  _scanning = false;

  if (!_i2c_started || !_i2c_bus)
    return;

  const I2C_BusGuard lock(*_i2c_bus, pdMS_TO_TICKS(I2C_AWAIT_TIME_MS));
  if (lock)
    _i2c_bus->end();
  else
    log_e("Шина I2C зайнята");

  _i2c_started = false;
  _i2c_bus = nullptr;
}

void ReceiverContext::initHardware()
{
  releaseHardware();

  _i2c_bus = I2C_Bus::getBus(_hw.i2c_port);
  if (!_i2c_bus || !_i2c_bus->begin(static_cast<int8_t>(_hw.i2c_sda), static_cast<int8_t>(_hw.i2c_scl), I2C_FREQ))
  {
    _i2c_bus = nullptr;
    showErrorScreen(STR_ERR_I2C);
    return;
  }

  _i2c_started = true;

  if (!_radio.begin(_hw.i2c_addr, _hw.reset_pin, _i2c_bus))
  {
    log_e("SI4732 не відповідає за адресою 0x%02X", _hw.i2c_addr);
    showErrorScreen(STR_ERR_NO_CHIP);
    return;
  }

  const bool bridge_failed = _hw.i2s_bridge && !startI2sBridge();

  _library_id = 0;
  _radio.readLibraryId(_hw.crystal, _library_id);

  if (!startActiveBand())
  {
    stopI2sBridge();
    showErrorScreen(STR_ERR_POWER_UP);
    return;
  }

  showMainScreen();
  if (bridge_failed)
    showToast("Помилка I2S мосту");
}

bool ReceiverContext::startActiveBand()
{
  if (_hw_ready)
  {
    _radio.powerDown();
    _hw_ready = false;
  }

  _seeking = false;
  _scanning = false;
  _rds_station = "";
  _rds_text = "";
  _quality = {};
  _agc_status = {};

  const BandSpec& spec = BANDS[_cfg.band];
  const Si4732::Audio audio = _hw.crystal ? Si4732::AUDIO_ANALOG : _hw.audio;

  if (!_radio.powerUp(spec.function, audio, _hw.crystal))
  {
    log_e("Не вдалося увімкнути SI4732 у режимі %s", spec.name);
    return false;
  }

  _hw_ready = true;
  applyAllSettings();
  return tuneFrequency(getCurrentFreq());
}

void ReceiverContext::applyAllSettings()
{
  applyHwOptions();
  applyAudioSettings();
  if (isFmBand())
    applyFmSettings();
  else
    applyAmSettings();

  applySeekSettings();
}

void ReceiverContext::applyHwOptions()
{
  if (!_hw.crystal && _hw.audio != Si4732::AUDIO_ANALOG)
  {
    if (_hw.i2s_dclk_ref && _hw.digital_rate > 0)
    {
      uint16_t ref_freq = 32000;
      uint16_t prescaler = 48;
      if (_hw.digital_rate == 32000)
      {
        ref_freq = 32000;
        prescaler = 32;
      }
      else if (_hw.digital_rate == 44100)
      {
        ref_freq = 32073;
        prescaler = 44;
      }

      _radio.configureReferenceClock(ref_freq, prescaler, true);
    }

    _radio.configureDigitalAudio(Si4732::DIGITAL_I2S, Si4732::DIGITAL_16_BITS, false, false);
    _radio.setDigitalSampleRate(_hw.digital_rate);
  }

  _radio.configureGpo(_hw.gpo_outputs);
  _radio.setGpo(_hw.gpo_levels);
}

// -----------------------------------------------------------------------------------------------------------------------
// Аудіовихід та міст I2S (I2S RX -> _i2s_out)
// -----------------------------------------------------------------------------------------------------------------------

bool ReceiverContext::enableSpeakerOutput()
{
  if (!_speaker_on)
  {
    uint8_t cmd[2]{CCPU_CMD_PIN_ON, CH_PIN_SPK_PWR};
    if (!_ccpu.sendCmd(cmd, sizeof(cmd), 2))
    {
      log_e("%s", MP3_SPEAKER_ON_ERROR);
      return false;
    }

    _speaker_on = true;
  }

  if (_hw.audio_amp && !_amp_on)
  {
    uint8_t cmd[2]{CCPU_CMD_PIN_ON, CH_PIN_LORA_PWR};
    if (_ccpu.sendCmd(cmd, sizeof(cmd), 2))
      _amp_on = true;
    else
      log_e("Не вдалося увімкнути підсилювач");
  }

  return true;
}

void ReceiverContext::disableSpeakerOutput()
{
  if (_amp_on)
  {
    uint8_t cmd[2]{CCPU_CMD_PIN_OFF, CH_PIN_LORA_PWR};
    if (!_ccpu.sendCmd(cmd, sizeof(cmd), 2))
      log_e("Не вдалося вимкнути підсилювач");

    _amp_on = false;
  }

  if (_speaker_on)
  {
    uint8_t cmd[2]{CCPU_CMD_PIN_OFF, CH_PIN_SPK_PWR};
    if (!_ccpu.sendCmd(cmd, sizeof(cmd), 2))
      log_e("%s", MP3_SPEAKER_OFF_ERROR);

    _speaker_on = false;
  }
}

bool ReceiverContext::initI2sInput(uint32_t sample_rate)
{
  if (_i2s_rx_handle)
    return true;

  i2s_chan_config_t chan_cfg{};
  chan_cfg.id = I2S_NUM_1;
  chan_cfg.role = I2S_ROLE_MASTER;
  chan_cfg.dma_desc_num = I2S_DMA_DESC_NUM;
  chan_cfg.dma_frame_num = I2S_DMA_FRAME_NUM;
  chan_cfg.auto_clear = true;

  esp_err_t err = i2s_new_channel(&chan_cfg, nullptr, &_i2s_rx_handle);
  if (err != ESP_OK)
  {
    _i2s_rx_handle = nullptr;
    log_e("Помилка створення каналу I2S RX: %i", err);
    return false;
  }

  i2s_std_config_t rx_cfg{};
  rx_cfg.clk_cfg.clk_src = I2S_CLK_SRC_DEFAULT;
  rx_cfg.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;
  rx_cfg.clk_cfg.sample_rate_hz = sample_rate;
  rx_cfg.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  rx_cfg.gpio_cfg.mclk = I2S_GPIO_UNUSED;
  rx_cfg.gpio_cfg.bclk = static_cast<gpio_num_t>(_hw.i2s_sck);
  rx_cfg.gpio_cfg.ws = static_cast<gpio_num_t>(_hw.i2s_ws);
  rx_cfg.gpio_cfg.din = static_cast<gpio_num_t>(_hw.i2s_sd);
  rx_cfg.gpio_cfg.dout = I2S_GPIO_UNUSED;

  err = i2s_channel_init_std_mode(_i2s_rx_handle, &rx_cfg);
  if (err != ESP_OK)
  {
    i2s_del_channel(_i2s_rx_handle);
    _i2s_rx_handle = nullptr;
    log_e("Помилка ініціалізації I2S RX: %i", err);
    return false;
  }

  err = i2s_channel_enable(_i2s_rx_handle);
  if (err != ESP_OK)
  {
    i2s_del_channel(_i2s_rx_handle);
    _i2s_rx_handle = nullptr;
    log_e("Помилка запуску I2S RX: %i", err);
    return false;
  }

  return true;
}

void ReceiverContext::deinitI2sInput()
{
  if (!_i2s_rx_handle)
    return;

  i2s_channel_disable(_i2s_rx_handle);
  i2s_del_channel(_i2s_rx_handle);
  _i2s_rx_handle = nullptr;
}

bool ReceiverContext::initI2sOutput(uint32_t sample_rate)
{
  if (_i2s_out_started)
    return true;

  if (!_i2s_out.init(sample_rate))
    return false;

  if (_i2s_out.enable() != ESP_OK)
  {
    _i2s_out.deinit();
    return false;
  }

  _i2s_out_started = true;
  return true;
}

void ReceiverContext::deinitI2sOutput()
{
  if (!_i2s_out_started)
    return;

  _i2s_out.disable();
  _i2s_out.deinit();
  _i2s_out_started = false;
}

bool ReceiverContext::startI2sBridge()
{
  stopI2sBridge();

  const uint32_t rate = _hw.digital_rate > 0 ? _hw.digital_rate : 48000u;
  if (!enableSpeakerOutput())
    return false;

  if (!initI2sOutput(rate))
  {
    disableSpeakerOutput();
    return false;
  }

  if (!initI2sInput(rate))
  {
    deinitI2sOutput();
    disableSpeakerOutput();
    return false;
  }

  _i2s_done_sem = xSemaphoreCreateBinary();
  if (!_i2s_done_sem)
  {
    deinitI2sInput();
    deinitI2sOutput();
    disableSpeakerOutput();
    return false;
  }

  setCpuFrequency(FREQ_BALANCED);
  _i2s_stop_requested = false;

  if (xTaskCreatePinnedToCore(i2sBridgeTask, "si4732_i2s", I2S_TASK_STACK, this,
                              I2S_TASK_PRIO, &_i2s_task_handle, I2S_TASK_CORE) != pdPASS)
  {
    _i2s_task_handle = nullptr;
    vSemaphoreDelete(_i2s_done_sem);
    _i2s_done_sem = nullptr;
    deinitI2sInput();
    deinitI2sOutput();
    disableSpeakerOutput();
    setCpuFrequency(FREQ_MIN);
    return false;
  }

  return true;
}

void ReceiverContext::stopI2sBridge()
{
  if (_i2s_task_handle)
  {
    _i2s_stop_requested = true;
    if (!_i2s_done_sem || xSemaphoreTake(_i2s_done_sem, pdMS_TO_TICKS(I2S_STOP_TIMEOUT_MS)) != pdTRUE)
      vTaskDelete(_i2s_task_handle);

    _i2s_task_handle = nullptr;
  }

  if (_i2s_done_sem)
  {
    vSemaphoreDelete(_i2s_done_sem);
    _i2s_done_sem = nullptr;
  }

  deinitI2sInput();
  deinitI2sOutput();
  disableSpeakerOutput();
  setCpuFrequency(FREQ_MIN);
}

void ReceiverContext::i2sBridgeTask(void* arg)
{
  ReceiverContext* self = static_cast<ReceiverContext*>(arg);
  int16_t buffer[I2S_CHUNK_SAMPLES];

  while (!self->_i2s_stop_requested)
  {
    size_t bytes_read = 0;
    const esp_err_t err = i2s_channel_read(
        self->_i2s_rx_handle, buffer, sizeof(buffer), &bytes_read, pdMS_TO_TICKS(I2S_READ_TIMEOUT_MS));

    if (err == ESP_OK && bytes_read >= sizeof(int16_t) * 2u)
      _i2s_out.write(buffer, bytes_read / sizeof(int16_t), false);
  }

  if (self->_i2s_done_sem)
    xSemaphoreGive(self->_i2s_done_sem);

  vTaskDelete(nullptr);
}

void ReceiverContext::applyAudioSettings()
{
  _radio.setVolume(_cfg.volume);
  _radio.setMute(_cfg.mute_left, _cfg.mute_right);

  const uint8_t max_gain = isFmBand() ? MAX_FM_AGC_GAIN : MAX_AM_AGC_GAIN;
  const uint8_t gain = std::min<uint8_t>(_cfg.agc_gain, max_gain);
  _radio.setAgc(_cfg.agc_enabled, gain);

  if (isFmBand())
    _radio.configureSoftMute(_cfg.fm_soft_mute_att, _cfg.fm_soft_mute_snr);
  else
    _radio.configureSoftMute(_cfg.am_soft_mute_att, _cfg.am_soft_mute_snr);
}

void ReceiverContext::applyFmSettings()
{
  _radio.setFmDeemphasis(_cfg.fm_deemph_50us);
  _radio.setFmFilter(static_cast<Si4732::FmFilter>(_cfg.fm_filter));
  _radio.setFmMaxTuneError(_cfg.fm_max_tune_err);
  _radio.configureRds(_cfg.fm_rds_enabled, _cfg.rds_max_err);

  if (_cfg.fm_force_mono)
    _radio.configureFmBlend(Si4732::SIGNAL_RSSI, 127, 127, 4000, 4000);
  else
    _radio.configureFmBlend(Si4732::SIGNAL_RSSI, 49, 30, 4000, 4000);

  _radio.configureFmHiCut(24, 15, 20, 60, 2000, 2000, _cfg.fm_hicut_level, 0);
}

void ReceiverContext::applyAmSettings()
{
  _radio.setAmFilter(static_cast<Si4732::AmFilter>(_cfg.am_filter), _cfg.am_pln_reject);
  _radio.setAmDeemphasis(_cfg.am_deemph);
  _radio.setAmAvcMaxGain(_cfg.am_avc_gain);
  _radio.configureAmSoftMuteDynamics(_cfg.am_soft_mute_rate, _cfg.am_soft_mute_slope);
}

void ReceiverContext::applySeekSettings()
{
  const BandSpec& spec = BANDS[_cfg.band];
  if (isFmBand())
  {
    _radio.configureSeek(spec.min_freq, spec.max_freq, _cfg.fm_step);
    _radio.setSeekThresholds(_cfg.fm_seek_snr, _cfg.fm_seek_rssi);
  }
  else
  {
    const uint16_t seek_top = std::min<uint16_t>(spec.max_freq, AM_SEEK_MAX_FREQ);
    const uint16_t spacing = _cfg.am_step <= 10 ? _cfg.am_step : 5;
    _radio.configureSeek(spec.min_freq, seek_top, spacing);
    _radio.setSeekThresholds(_cfg.am_seek_snr, _cfg.am_seek_rssi);
  }
}

bool ReceiverContext::switchBand(uint8_t new_band, uint16_t freq)
{
  if (new_band >= BAND_COUNT)
    return false;

  const bool mode_changed = BANDS[new_band].function != BANDS[_cfg.band].function;
  _cfg.band = new_band;
  _cfg.band_freq[new_band] = std::clamp<uint16_t>(freq, BANDS[new_band].min_freq, BANDS[new_band].max_freq);
  _cfg_dirty = true;

  if (mode_changed)
  {
    if (!startActiveBand())
    {
      stopI2sBridge();
      showErrorScreen(STR_ERR_POWER_UP);
      return false;
    }

    return true;
  }

  applySeekSettings();
  tuneFrequency(_cfg.band_freq[new_band]);
  return true;
}

bool ReceiverContext::isFmBand() const
{
  return BANDS[_cfg.band].function == Si4732::FUNCTION_FM;
}

uint16_t ReceiverContext::getCurrentFreq() const
{
  return _cfg.band_freq[_cfg.band];
}

bool ReceiverContext::tuneFrequency(uint16_t freq)
{
  const BandSpec& spec = BANDS[_cfg.band];
  freq = std::clamp<uint16_t>(freq, spec.min_freq, spec.max_freq);

  const uint16_t ant_cap = isFmBand() ? _cfg.fm_ant_cap : _cfg.am_ant_cap;
  if (!_radio.tune(freq, ant_cap))
  {
    showToast(STR_FAIL);
    return false;
  }

  _cfg.band_freq[_cfg.band] = freq;
  _cfg_dirty = true;
  _rds_station = "";
  _rds_text = "";
  _telemetry_ts = 0;
  return true;
}

void ReceiverContext::stepFrequency(bool upwards)
{
  const BandSpec& spec = BANDS[_cfg.band];
  const uint16_t step = isFmBand() ? _cfg.fm_step : _cfg.am_step;
  int32_t next = static_cast<int32_t>(getCurrentFreq()) + (upwards ? step : -static_cast<int32_t>(step));

  if (next > spec.max_freq)
    next = spec.min_freq;
  else if (next < spec.min_freq)
    next = spec.max_freq;

  if (tuneFrequency(static_cast<uint16_t>(next)))
    updateMainWidgets();
}

void ReceiverContext::changeVolume(int8_t delta)
{
  const int32_t next = std::clamp<int32_t>(static_cast<int32_t>(_cfg.volume) + delta, 0, MAX_VOLUME);
  if (next == _cfg.volume)
    return;

  if (_radio.setVolume(static_cast<uint8_t>(next)))
  {
    _cfg.volume = static_cast<uint8_t>(next);
    _cfg_dirty = true;
    updateMainWidgets();
  }
}

void ReceiverContext::toggleMute()
{
  const bool muted = !(_cfg.mute_left && _cfg.mute_right);
  if (_radio.setMute(muted, muted))
  {
    _cfg.mute_left = muted;
    _cfg.mute_right = muted;
    _cfg_dirty = true;
    updateMainWidgets();
  }
}

void ReceiverContext::startSeek(bool upwards)
{
  applySeekSettings();
  const uint16_t ant_cap = isFmBand() ? 0 : _cfg.am_ant_cap;
  if (!_radio.search(upwards, _cfg.seek_wrap, ant_cap))
  {
    showToast(STR_FAIL);
    return;
  }

  _seeking = true;
  _rds_station = "";
  _rds_text = "";
  _seek_start_ts = millis();
  _seek_poll_ts = _seek_start_ts;

  if (IWidget* hint = getLayout()->getWidgetByID(ID_HINT_LBL))
    hint->castTo<Label>()->setText(STR_SEEK_HINT);

  updateMainWidgets();
}

void ReceiverContext::cancelSeek()
{
  if (!_seeking && !_scanning)
    return;

  Si4732::TuneStatus status{};
  if (_radio.readTuneStatus(status, true, true) && status.frequency >= BANDS[_cfg.band].min_freq &&
      status.frequency <= BANDS[_cfg.band].max_freq)
  {
    _cfg.band_freq[_cfg.band] = status.frequency;
    _cfg_dirty = true;
  }

  _seeking = false;
  _scanning = false;
}

void ReceiverContext::pollSeek()
{
  const unsigned long now = millis();
  if (now - _seek_poll_ts < SEEK_POLL_INTERVAL_MS)
    return;

  _seek_poll_ts = now;

  if (now - _seek_start_ts >= SEEK_TIMEOUT_MS)
  {
    cancelSeek();
    showToast("Тайм-аут пошуку");
    if (_state_handler == &ReceiverContext::handleScanningState)
      showScanResultsScreen();
    else
      showMainScreen();

    return;
  }

  Si4732::TuneStatus status{};
  if (!_radio.readTuneStatus(status, true, false))
    return;

  if (status.frequency >= BANDS[_cfg.band].min_freq && status.frequency <= BANDS[_cfg.band].max_freq)
    _cfg.band_freq[_cfg.band] = status.frequency;

  if (_scanning)
  {
    if (_scan_sub_lbl)
    {
      char buf[64];
      snprintf(buf, sizeof(buf), "%s\nЗнайдено станцій: %u",
               formatFrequency(_cfg.band, status.frequency).c_str(),
               static_cast<unsigned>(_scan_results.size()));
      _scan_sub_lbl->setText(buf);
    }

    if (!status.complete)
      return;

    if (status.valid && status.frequency > _last_scan_freq && status.frequency <= _scan_top_freq &&
        _scan_results.size() < MAX_SCAN_RESULTS)
    {
      _scan_results.push_back({status.frequency, _cfg.band, status.rssi, status.snr});
      _last_scan_freq = status.frequency;
    }

    if (status.band_limit || status.frequency >= _scan_top_freq || _scan_results.size() >= MAX_SCAN_RESULTS)
    {
      _scanning = false;
      showScanResultsScreen();
      return;
    }

    const uint16_t ant_cap = isFmBand() ? 0 : _cfg.am_ant_cap;
    if (!_radio.search(true, false, ant_cap))
    {
      _scanning = false;
      showScanResultsScreen();
      return;
    }

    _seek_start_ts = now;
    return;
  }

  if (status.complete)
  {
    _seeking = false;
    _cfg_dirty = true;
    _telemetry_ts = 0;

    if (IWidget* hint = getLayout()->getWidgetByID(ID_HINT_LBL))
      hint->castTo<Label>()->setText(STR_MAIN_HINT);

    if (status.band_limit && !status.valid)
      showToast("Межа діапазону");
  }

  updateMainWidgets();
}

void ReceiverContext::startBandScan()
{
  const BandSpec& spec = BANDS[_cfg.band];
  _scan_results.clear();
  _last_scan_freq = 0;
  _scan_top_freq = isFmBand() ? spec.max_freq : std::min<uint16_t>(spec.max_freq, AM_SEEK_MAX_FREQ);

  applySeekSettings();
  if (!tuneFrequency(spec.min_freq))
    return;

  delay(40);
  Si4732::TuneStatus initial{};
  if (_radio.readTuneStatus(initial, true, false) && initial.valid &&
      initial.frequency >= spec.min_freq && initial.frequency <= _scan_top_freq)
  {
    _scan_results.push_back({initial.frequency, _cfg.band, initial.rssi, initial.snr});
    _last_scan_freq = initial.frequency;
  }

  const uint16_t ant_cap = isFmBand() ? 0 : _cfg.am_ant_cap;
  if (!_radio.search(true, false, ant_cap))
  {
    showToast(STR_FAIL);
    return;
  }

  _scanning = true;
  _seek_start_ts = millis();
  _seek_poll_ts = _seek_start_ts;
  showScanningScreen();
}

void ReceiverContext::pollTelemetry()
{
  const unsigned long now = millis();

  if (isFmBand() && _cfg.fm_rds_enabled && now - _rds_ts >= RDS_INTERVAL_MS)
  {
    _rds_ts = now;
    if (_radio.updateRds())
    {
      const char* ps = _radio.getStationName();
      const char* rt = _radio.getRadioText();
      bool changed = false;

      if (ps && _rds_station != ps)
      {
        _rds_station = ps;
        changed = true;
      }

      if (rt && _rds_text != rt)
      {
        _rds_text = rt;
        changed = true;
      }

      if (changed)
        updateMainWidgets();
    }
  }

  if (now - _telemetry_ts >= TELEMETRY_INTERVAL_MS)
  {
    _telemetry_ts = now;
    if (_radio.readSignalQuality(_quality))
    {
      _radio.readAgcStatus(_agc_status);
      updateMainWidgets();
    }
  }
}

// -----------------------------------------------------------------------------------------------------------------------
// Допоміжні методи UI
// -----------------------------------------------------------------------------------------------------------------------

String ReceiverContext::formatFrequency(uint8_t band, uint16_t freq)
{
  char buf[24];
  if (BANDS[band].function == Si4732::FUNCTION_FM)
    snprintf(buf, sizeof(buf), "%u.%02u МГц", freq / 100u, freq % 100u);
  else
    snprintf(buf, sizeof(buf), "%u кГц", freq);

  return String(buf);
}

void ReceiverContext::addFooterHint(const char* text)
{
  Label* hint = new Label(ID_HINT_LBL);
  getLayout()->addWidget(hint);
  hint->setText(text);
  hint->setFont(font_6x12);
  hint->setWidth(UI_WIDTH - SAFE_X * 2);
  hint->setHeight(FOOTER_H);
  hint->setAlign(IWidget::ALIGN_CENTER);
  hint->setGravity(IWidget::GRAVITY_CENTER);
  hint->setPos(SAFE_X, UI_HEIGHT - FOOTER_H);
  hint->setBackColor(COLOR_MAIN_BACK);
  hint->setTextColor(THEME_TEXT);
}

void ReceiverContext::clearWidgetPointers()
{
  _band_lbl = nullptr;
  _status_lbl = nullptr;
  _freq_lbl = nullptr;
  _rds_ps_lbl = nullptr;
  _rds_rt_lbl = nullptr;
  _signal_lbl = nullptr;
  _details_lbl = nullptr;
  _volume_lbl = nullptr;
  _rssi_bar = nullptr;
  _volume_bar = nullptr;
  _menu = nullptr;
  _scrollbar = nullptr;
  _context_menu = nullptr;
  _spinbox = nullptr;
  _scan_sub_lbl = nullptr;
}

void ReceiverContext::createMenuScreen(const char* title, const char* hint, bool looped)
{
  clearWidgetPointers();

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  Label* header = WidgetCreator::getWindowHeader(ID_HEADER_LBL, title);
  header->setFont(font_10x20);
  header->setPos(SAFE_X, 0);
  header->setWidth(UI_WIDTH - SAFE_X * 2);
  header->setHeight(HEADER_H);
  layout->addWidget(header);

  const uint16_t menu_h = UI_HEIGHT - HEADER_H - FOOTER_H;
  _menu = new FixedMenu(ID_MENU);
  layout->addWidget(_menu);
  _menu->setBackColor(COLOR_MAIN_BACK);
  _menu->setWidth(UI_WIDTH - SCROLLBAR_WIDTH - DISPLAY_PADDING * 2);
  _menu->setHeight(menu_h);
  _menu->setItemHeight((menu_h - 2) / MENU_VISIBLE_ITEMS);
  _menu->setPos(DISPLAY_PADDING, HEADER_H);
  _menu->setLooped(looped);

  _scrollbar = new ScrollBar(ID_SCROLLBAR);
  layout->addWidget(_scrollbar);
  _scrollbar->setSliderColor(THEME_SCROLLBAR_SLIDER);
  _scrollbar->setBackColor(COLOR_MAIN_BACK);
  _scrollbar->setWidth(SCROLLBAR_WIDTH);
  _scrollbar->setHeight(menu_h);
  _scrollbar->setPos(_menu->getXPos() + _menu->getWidth(), HEADER_H);

  addFooterHint(hint);
}

void ReceiverContext::finalizeMenuScrollbar()
{
  if (_scrollbar && _menu)
  {
    _scrollbar->setMax(_menu->getSize());
    _scrollbar->setValue(_menu->getCurrFocusPos());
  }
}

bool ReceiverContext::handleMenuNav()
{
  if (_input.isHolded(BTN_UP))
  {
    _menu->focusUp();
    _scrollbar->setValue(_menu->getCurrFocusPos());
    return true;
  }

  if (_input.isHolded(BTN_DOWN))
  {
    _menu->focusDown();
    _scrollbar->setValue(_menu->getCurrFocusPos());
    return true;
  }

  return false;
}

// -----------------------------------------------------------------------------------------------------------------------
// Екран помилки
// -----------------------------------------------------------------------------------------------------------------------

void ReceiverContext::showErrorScreen(const char* msg)
{
  clearWidgetPointers();
  _state_handler = &ReceiverContext::handleErrorState;
  setLayout(WidgetCreator::createStatusCardLayout(
      STR_APP_TITLE, STR_FAIL, msg, STR_ERR_HINT, THEME_ERROR));
}

void ReceiverContext::handleErrorState()
{
  if (_input.isReleased(BTN_BACK))
    openContext(new AppsContext());
  else if (_input.isReleased(BTN_OK))
    showSettingsScreen(SETTINGS_HW);
}

// -----------------------------------------------------------------------------------------------------------------------
// Головний екран приймача (адаптивний макет)
// -----------------------------------------------------------------------------------------------------------------------

void ReceiverContext::showMainScreen()
{
  clearWidgetPointers();
  _state_handler = &ReceiverContext::handleMainState;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  const uint16_t content_x = SAFE_X;
  const uint16_t content_w = UI_WIDTH - SAFE_X * 2;
  const uint16_t gap = UI_HEIGHT >= 260 ? 6 : 3;
  const uint16_t avail_h = UI_HEIGHT - HEADER_H - FOOTER_H - gap * 2;
  const bool compact = avail_h < 180;
  const bool wide = UI_WIDTH >= 220;

  // Верхня панель: діапазон + статус (стерео / mute / пошук)
  const uint16_t badge_w = content_w / 3;
  _band_lbl = new Label(ID_BAND_LBL);
  layout->addWidget(_band_lbl);
  _band_lbl->setFont(font_9x15);
  _band_lbl->setTextColor(THEME_TEXT_ACCENT);
  _band_lbl->setBackColor(THEME_NOTICE_BACK);
  _band_lbl->setBorderColor(THEME_CONTEXT_BORDER);
  _band_lbl->setBorder(true);
  _band_lbl->setAlign(IWidget::ALIGN_CENTER);
  _band_lbl->setGravity(IWidget::GRAVITY_CENTER);
  _band_lbl->setPos(content_x, 0);
  _band_lbl->setWidth(badge_w);
  _band_lbl->setHeight(HEADER_H);

  _status_lbl = new Label(ID_STATUS_LBL);
  layout->addWidget(_status_lbl);
  _status_lbl->setFont(font_6x12);
  _status_lbl->setTextColor(THEME_TEXT);
  _status_lbl->setBackColor(THEME_NOTICE_BACK);
  _status_lbl->setBorderColor(THEME_CONTEXT_BORDER);
  _status_lbl->setBorder(true);
  _status_lbl->setAlign(IWidget::ALIGN_CENTER);
  _status_lbl->setGravity(IWidget::GRAVITY_CENTER);
  _status_lbl->setPos(content_x + badge_w + 2, 0);
  _status_lbl->setWidth(content_w - badge_w - 2);
  _status_lbl->setHeight(HEADER_H);

  uint16_t y = HEADER_H + gap;

  // Картка частоти
  const uint16_t freq_h = compact ? 34 : std::clamp<uint16_t>(avail_h / 4, 44, 68);
  _freq_lbl = new Label(ID_FREQ_CARD_LBL);
  layout->addWidget(_freq_lbl);
  _freq_lbl->setFont(wide && !compact ? font_inr24 : font_10x20);
  _freq_lbl->setTextColor(THEME_TEXT_ACCENT);
  _freq_lbl->setBackColor(THEME_NOTICE_BACK);
  _freq_lbl->setBorderColor(THEME_FOCUS_BORDER);
  _freq_lbl->setBorder(true);
  _freq_lbl->setCornerRadius(10);
  _freq_lbl->setAlign(IWidget::ALIGN_CENTER);
  _freq_lbl->setGravity(IWidget::GRAVITY_CENTER);
  _freq_lbl->setPos(content_x, y);
  _freq_lbl->setWidth(content_w);
  _freq_lbl->setHeight(freq_h);
  y += freq_h + gap;

  // Блок RDS / Назва станції
  const uint16_t rds_ps_h = compact ? 16 : 20;
  _rds_ps_lbl = new Label(ID_RDS_PS_LBL);
  layout->addWidget(_rds_ps_lbl);
  _rds_ps_lbl->setFont(compact ? font_6x12 : font_9x15);
  _rds_ps_lbl->setTextColor(THEME_SUCCESS);
  _rds_ps_lbl->setBackColor(COLOR_MAIN_BACK);
  _rds_ps_lbl->setAlign(IWidget::ALIGN_CENTER);
  _rds_ps_lbl->setGravity(IWidget::GRAVITY_CENTER);
  _rds_ps_lbl->setPos(content_x, y);
  _rds_ps_lbl->setWidth(content_w);
  _rds_ps_lbl->setHeight(rds_ps_h);
  y += rds_ps_h + 2;

  const uint16_t rds_rt_h = 16;
  _rds_rt_lbl = new Label(ID_RDS_RT_LBL);
  layout->addWidget(_rds_rt_lbl);
  _rds_rt_lbl->setFont(font_6x12);
  _rds_rt_lbl->setTextColor(THEME_TEXT);
  _rds_rt_lbl->setBackColor(COLOR_MAIN_BACK);
  _rds_rt_lbl->setAlign(IWidget::ALIGN_CENTER);
  _rds_rt_lbl->setGravity(IWidget::GRAVITY_CENTER);
  _rds_rt_lbl->setAutoscroll(true);
  _rds_rt_lbl->setPos(content_x, y);
  _rds_rt_lbl->setWidth(content_w);
  _rds_rt_lbl->setHeight(rds_rt_h);
  y += rds_rt_h + gap;

  // Сигнал: RSSI / SNR + шкала
  const uint16_t row_h = 16;
  const uint16_t bar_h = compact ? 8 : 12;

  _signal_lbl = new Label(ID_SIGNAL_LBL);
  layout->addWidget(_signal_lbl);
  _signal_lbl->setFont(font_6x12);
  _signal_lbl->setTextColor(THEME_TEXT);
  _signal_lbl->setBackColor(COLOR_MAIN_BACK);
  _signal_lbl->setAlign(IWidget::ALIGN_START);
  _signal_lbl->setGravity(IWidget::GRAVITY_CENTER);
  _signal_lbl->setPos(content_x, y);
  _signal_lbl->setWidth(content_w);
  _signal_lbl->setHeight(row_h);
  y += row_h + 2;

  _rssi_bar = new ProgressBar(ID_RSSI_BAR);
  layout->addWidget(_rssi_bar);
  _rssi_bar->setBackColor(THEME_PROGRESS_BACK);
  _rssi_bar->setProgressColor(THEME_STATUS_ACTIVE);
  _rssi_bar->setBorderColor(THEME_PROGRESS_BORDER);
  _rssi_bar->setPos(content_x, y);
  _rssi_bar->setWidth(content_w);
  _rssi_bar->setHeight(bar_h);
  _rssi_bar->setMax(MAX_RSSI_BAR);
  _rssi_bar->setProgress(1);
  y += bar_h + gap;

  // Додаткові деталі сигналу (крок, фільтр, AFC/MP/AGC)
  const uint16_t bottom_reserved = row_h + bar_h + gap + FOOTER_H + 4;
  if (y + row_h + bottom_reserved <= UI_HEIGHT)
  {
    _details_lbl = new Label(ID_DETAILS_LBL);
    layout->addWidget(_details_lbl);
    _details_lbl->setFont(font_6x12);
    _details_lbl->setTextColor(THEME_TEXT_ACCENT);
    _details_lbl->setBackColor(COLOR_MAIN_BACK);
    _details_lbl->setAlign(IWidget::ALIGN_START);
    _details_lbl->setGravity(IWidget::GRAVITY_CENTER);
    _details_lbl->setPos(content_x, y);
    _details_lbl->setWidth(content_w);
    _details_lbl->setHeight(row_h);
    y += row_h + gap;
  }

  // Гучність (прив'язуємо до нижньої частини над підказкою)
  const uint16_t vol_bar_y = UI_HEIGHT - FOOTER_H - bar_h - 4;
  const uint16_t vol_lbl_y = vol_bar_y - row_h - 2;

  _volume_lbl = new Label(ID_VOLUME_LBL);
  layout->addWidget(_volume_lbl);
  _volume_lbl->setFont(font_6x12);
  _volume_lbl->setTextColor(THEME_TEXT);
  _volume_lbl->setBackColor(COLOR_MAIN_BACK);
  _volume_lbl->setAlign(IWidget::ALIGN_START);
  _volume_lbl->setGravity(IWidget::GRAVITY_CENTER);
  _volume_lbl->setPos(content_x, vol_lbl_y);
  _volume_lbl->setWidth(content_w);
  _volume_lbl->setHeight(row_h);

  _volume_bar = new ProgressBar(ID_VOLUME_BAR);
  layout->addWidget(_volume_bar);
  _volume_bar->setBackColor(THEME_PROGRESS_BACK);
  _volume_bar->setProgressColor(THEME_PROGRESS_FILL);
  _volume_bar->setBorderColor(THEME_PROGRESS_BORDER);
  _volume_bar->setPos(content_x, vol_bar_y);
  _volume_bar->setWidth(content_w);
  _volume_bar->setHeight(bar_h);
  _volume_bar->setMax(MAX_VOLUME);
  _volume_bar->setProgress(std::max<uint8_t>(_cfg.volume, 1u));

  addFooterHint(_seeking ? STR_SEEK_HINT : STR_MAIN_HINT);
  updateMainWidgets();
}

void ReceiverContext::updateMainWidgets()
{
  if (!_freq_lbl)
    return;

  const BandSpec& spec = BANDS[_cfg.band];
  _band_lbl->setText(spec.name);
  _freq_lbl->setText(formatFrequency(_cfg.band, getCurrentFreq()));

  char buf[64];
  if (_seeking)
  {
    _status_lbl->setText("ПОШУК...");
    _status_lbl->setTextColor(THEME_TEXT_ACCENT);
  }
  else if (_cfg.mute_left && _cfg.mute_right)
  {
    _status_lbl->setText("БЕЗ ЗВУКУ");
    _status_lbl->setTextColor(THEME_ERROR);
  }
  else if (isFmBand())
  {
    if (_quality.stereo_pilot)
      snprintf(buf, sizeof(buf), "STEREO %u%%", _quality.stereo_blend);
    else
      snprintf(buf, sizeof(buf), "%s", _cfg.fm_force_mono ? "MONO (прим.)" : "MONO");

    _status_lbl->setText(buf);
    _status_lbl->setTextColor(_quality.stereo_pilot ? THEME_SUCCESS : THEME_TEXT);
  }
  else
  {
    snprintf(buf, sizeof(buf), "%s | %s", spec.range_label, _quality.valid ? "OK" : "---");
    _status_lbl->setText(buf);
    _status_lbl->setTextColor(_quality.valid ? THEME_SUCCESS : THEME_TEXT);
  }

  if (isFmBand())
  {
    if (!_rds_station.isEmpty())
      _rds_ps_lbl->setText(_rds_station);
    else
      _rds_ps_lbl->setText(_cfg.fm_rds_enabled ? "RDS: очікування..." : "RDS вимкнено");

    _rds_rt_lbl->setText(_rds_text.isEmpty() ? spec.range_label : _rds_text);
  }
  else
  {
    snprintf(buf, sizeof(buf), "Фільтр: %s", AM_FILTER_NAMES[_cfg.am_filter]);
    _rds_ps_lbl->setText(buf);
    snprintf(buf, sizeof(buf), "AVC: %u.%u дБ  PLN: %s",
             _cfg.am_avc_gain / 10u, _cfg.am_avc_gain % 10u, _cfg.am_pln_reject ? "ON" : "OFF");
    _rds_rt_lbl->setText(buf);
  }

  snprintf(buf, sizeof(buf), "RSSI: %u дБмкВ   SNR: %u дБ", _quality.rssi, _quality.snr);
  _signal_lbl->setText(buf);
  _rssi_bar->setProgress(std::clamp<uint32_t>(_quality.rssi, 1u, MAX_RSSI_BAR));

  if (_details_lbl)
  {
    const uint16_t step_khz = isFmBand() ? static_cast<uint16_t>(_cfg.fm_step) * 10u : _cfg.am_step;
    if (isFmBand())
      snprintf(buf, sizeof(buf), "Крок:%uк  MP:%u%%  AFC:%+d  AGC:%s",
               step_khz, _quality.multipath, static_cast<int>(_quality.frequency_offset),
               _agc_status.enabled ? "A" : "M");
    else
      snprintf(buf, sizeof(buf), "Крок:%uк  SM:%s  AGC:%s(%u)",
               step_khz, _quality.soft_mute ? "ON" : "OFF",
               _agc_status.enabled ? "A" : "M", _agc_status.gain_index);

    _details_lbl->setText(buf);
  }

  snprintf(buf, sizeof(buf), "Гучність: %u / %u%s",
           _cfg.volume, MAX_VOLUME, (_cfg.mute_left || _cfg.mute_right) ? "  [MUTE]" : "");
  _volume_lbl->setText(buf);
  _volume_bar->setProgress(std::max<uint32_t>(_cfg.volume, 1u));
}

void ReceiverContext::handleMainState()
{
  if (_seeking)
  {
    if (_input.isReleased(BTN_BACK) || _input.isReleased(BTN_OK))
    {
      cancelSeek();
      if (IWidget* hint = getLayout()->getWidgetByID(ID_HINT_LBL))
        hint->castTo<Label>()->setText(STR_MAIN_HINT);

      updateMainWidgets();
      return;
    }

    pollSeek();
    return;
  }

  if (_input.isReleased(BTN_BACK))
  {
    openContext(new AppsContext());
    return;
  }

  if (_input.isReleased(BTN_R_UP))
  {
    toggleMute();
    return;
  }

  if (_input.isReleased(BTN_R_DOWN))
  {
    showContextMenu();
    return;
  }

  if (_input.isHolded(BTN_RIGHT))
    stepFrequency(true);
  else if (_input.isHolded(BTN_LEFT))
    stepFrequency(false);
  else if (_input.isHolded(BTN_UP))
    changeVolume(1);
  else if (_input.isHolded(BTN_DOWN))
    changeVolume(-1);

  pollTelemetry();
}

// -----------------------------------------------------------------------------------------------------------------------
// Контекстне меню
// -----------------------------------------------------------------------------------------------------------------------

void ReceiverContext::showContextMenu()
{
  _state_handler = &ReceiverContext::handleContextMenuState;

  _context_menu = WidgetCreator::getContextMenu(ID_CONTEXT_MENU);
  getLayout()->addWidget(_context_menu);

  const uint16_t menu_w = std::clamp<uint16_t>(UI_WIDTH * 3 / 4, 140, UI_WIDTH - DISPLAY_PADDING * 2);
  _context_menu->setWidth(menu_w);

  auto addCtxItem = [this](uint16_t id, const char* text)
  {
    MenuItem* item = WidgetCreator::getMenuItem(id);
    _context_menu->addItem(item);
    Label* lbl = WidgetCreator::getItemLabel(text, font_9x15);
    lbl->setHPadding(2);
    item->setLabel(lbl);
  };

  addCtxItem(ID_CTX_SEEK_UP, "Пошук вгору");
  addCtxItem(ID_CTX_SEEK_DOWN, "Пошук вниз");
  addCtxItem(ID_CTX_SCAN_BAND, "Скан діапазону");
  addCtxItem(ID_CTX_DIRECT_FREQ, "Ввести частоту");
  addCtxItem(ID_CTX_BAND, "Діапазон");
  addCtxItem(ID_CTX_STEP, "Крок частоти");
  addCtxItem(ID_CTX_MUTE, (_cfg.mute_left && _cfg.mute_right) ? "Увімкнути звук" : "Вимкнути звук");
  addCtxItem(ID_CTX_BOOKMARKS, "Закладки");
  addCtxItem(ID_CTX_SAVE_BOOKMARK, "Зберегти станцію");
  addCtxItem(ID_CTX_AUDIO_SETTINGS, "Звук та AGC");
  addCtxItem(ID_CTX_MODE_SETTINGS, isFmBand() ? "Налаштування FM" : "Налаштування AM");
  addCtxItem(ID_CTX_I2S_SETTINGS, "Налаштування I2S");
  addCtxItem(ID_CTX_HW_SETTINGS, "Налаштування I2C/HW");
  addCtxItem(ID_CTX_CHIP_INFO, "Інформація SI4732");

  const uint16_t max_h = UI_HEIGHT - HEADER_H - FOOTER_H - 4;
  const uint16_t full_h = _context_menu->getItemHeight() * _context_menu->getSize() + 4;
  const uint16_t menu_h = std::min<uint16_t>(full_h, max_h);
  _context_menu->setHeight(menu_h);
  _context_menu->setPos(UI_WIDTH - menu_w - DISPLAY_PADDING, UI_HEIGHT - FOOTER_H - menu_h);
}

void ReceiverContext::hideContextMenu()
{
  getLayout()->delWidgetByID(ID_CONTEXT_MENU);
  _context_menu = nullptr;
  _state_handler = &ReceiverContext::handleMainState;
}

void ReceiverContext::handleContextMenuState()
{
  if (_input.isHolded(BTN_UP))
  {
    _context_menu->focusUp();
    return;
  }

  if (_input.isHolded(BTN_DOWN))
  {
    _context_menu->focusDown();
    return;
  }

  if (_input.isReleased(BTN_BACK))
  {
    hideContextMenu();
    return;
  }

  if (!_input.isReleased(BTN_OK))
    return;

  const uint16_t id = _context_menu->getCurrItemID();
  hideContextMenu();

  switch (id)
  {
    case ID_CTX_SEEK_UP:
      startSeek(true);
      break;

    case ID_CTX_SEEK_DOWN:
      startSeek(false);
      break;

    case ID_CTX_SCAN_BAND:
      startBandScan();
      break;

    case ID_CTX_DIRECT_FREQ:
      showDirectFreqScreen();
      break;

    case ID_CTX_BAND:
      showBandScreen();
      break;

    case ID_CTX_STEP:
      showStepScreen();
      break;

    case ID_CTX_MUTE:
      toggleMute();
      break;

    case ID_CTX_BOOKMARKS:
      showBookmarksScreen();
      break;

    case ID_CTX_SAVE_BOOKMARK:
    {
      const uint16_t freq = getCurrentFreq();
      const auto it = std::find_if(_bookmarks.begin(), _bookmarks.end(),
                                   [this, freq](const StationEntry& e)
                                   { return e.band == _cfg.band && e.frequency == freq; });
      if (it != _bookmarks.end())
      {
        showToast("Вже збережено");
      }
      else if (_bookmarks.size() >= MAX_BOOKMARKS)
      {
        showToast("Ліміт закладок");
      }
      else
      {
        _bookmarks.push_back({freq, _cfg.band, _quality.rssi, _quality.snr});
        saveBookmarks();
        showToast(STR_SUCCESS);
      }
      break;
    }

    case ID_CTX_AUDIO_SETTINGS:
      showSettingsScreen(SETTINGS_AUDIO);
      break;

    case ID_CTX_MODE_SETTINGS:
      showSettingsScreen(isFmBand() ? SETTINGS_FM : SETTINGS_AM);
      break;

    case ID_CTX_I2S_SETTINGS:
      showSettingsScreen(SETTINGS_I2S);
      break;

    case ID_CTX_HW_SETTINGS:
      showSettingsScreen(SETTINGS_HW);
      break;

    case ID_CTX_CHIP_INFO:
      showChipInfoScreen();
      break;

    default:
      break;
  }
}

// -----------------------------------------------------------------------------------------------------------------------
// Вибір діапазону
// -----------------------------------------------------------------------------------------------------------------------

void ReceiverContext::showBandScreen()
{
  _state_handler = &ReceiverContext::handleBandState;
  createMenuScreen("Діапазон", STR_SELECT_HINT, true);

  char buf[40];
  for (uint8_t i = 0; i < BAND_COUNT; ++i)
  {
    snprintf(buf, sizeof(buf), "%s (%s)", BANDS[i].name, BANDS[i].range_label);
    MenuItem* item = WidgetCreator::getMenuItem(i + 1);
    item->setLabel(WidgetCreator::getItemLabel(buf, font_9x15));
    _menu->addItem(item);
  }

  _menu->setCurrFocusPos(_cfg.band);
  finalizeMenuScrollbar();
}

void ReceiverContext::handleBandState()
{
  if (handleMenuNav())
    return;

  if (_input.isReleased(BTN_BACK))
  {
    showMainScreen();
  }
  else if (_input.isReleased(BTN_OK))
  {
    const uint8_t new_band = static_cast<uint8_t>(_menu->getCurrFocusPos());
    if (new_band != _cfg.band && !switchBand(new_band, _cfg.band_freq[new_band]))
      return;

    showMainScreen();
  }
}

// -----------------------------------------------------------------------------------------------------------------------
// Вибір кроку частоти
// -----------------------------------------------------------------------------------------------------------------------

void ReceiverContext::showStepScreen()
{
  _state_handler = &ReceiverContext::handleStepState;
  createMenuScreen("Крок частоти", STR_SELECT_HINT, true);

  char buf[24];
  uint16_t focus = 0;

  if (isFmBand())
  {
    for (size_t i = 0; i < std::size(FM_STEPS); ++i)
    {
      snprintf(buf, sizeof(buf), "%u кГц", static_cast<unsigned>(FM_STEPS[i]) * 10u);
      MenuItem* item = WidgetCreator::getMenuItem(static_cast<uint16_t>(i + 1));
      item->setLabel(WidgetCreator::getItemLabel(buf, font_10x20));
      _menu->addItem(item);
      if (FM_STEPS[i] == _cfg.fm_step)
        focus = static_cast<uint16_t>(i);
    }
  }
  else
  {
    for (size_t i = 0; i < std::size(AM_STEPS); ++i)
    {
      snprintf(buf, sizeof(buf), "%u кГц", static_cast<unsigned>(AM_STEPS[i]));
      MenuItem* item = WidgetCreator::getMenuItem(static_cast<uint16_t>(i + 1));
      item->setLabel(WidgetCreator::getItemLabel(buf, font_10x20));
      _menu->addItem(item);
      if (AM_STEPS[i] == _cfg.am_step)
        focus = static_cast<uint16_t>(i);
    }
  }

  _menu->setCurrFocusPos(focus);
  finalizeMenuScrollbar();
}

void ReceiverContext::handleStepState()
{
  if (handleMenuNav())
    return;

  if (_input.isReleased(BTN_BACK))
  {
    showMainScreen();
  }
  else if (_input.isReleased(BTN_OK))
  {
    const uint16_t pos = _menu->getCurrFocusPos();
    if (isFmBand() && pos < std::size(FM_STEPS))
      _cfg.fm_step = FM_STEPS[pos];
    else if (!isFmBand() && pos < std::size(AM_STEPS))
      _cfg.am_step = AM_STEPS[pos];

    _cfg_dirty = true;
    applySeekSettings();
    showMainScreen();
  }
}

// -----------------------------------------------------------------------------------------------------------------------
// Пряме введення частоти
// -----------------------------------------------------------------------------------------------------------------------

void ReceiverContext::showDirectFreqScreen()
{
  clearWidgetPointers();
  _state_handler = &ReceiverContext::handleDirectFreqState;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  const BandSpec& spec = BANDS[_cfg.band];
  char title[32];
  snprintf(title, sizeof(title), "Частота (%s)", spec.name);

  Label* header = WidgetCreator::getWindowHeader(ID_HEADER_LBL, title);
  header->setFont(font_10x20);
  header->setPos(SAFE_X, 0);
  header->setWidth(UI_WIDTH - SAFE_X * 2);
  header->setHeight(HEADER_H);
  layout->addWidget(header);

  _spinbox = new SpinBox(ID_SPINBOX);
  layout->addWidget(_spinbox);
  _spinbox->setFont(UI_WIDTH >= 220 ? font_inr24 : font_10x20);
  _spinbox->setTextColor(THEME_TEXT_ACCENT);
  _spinbox->setBackColor(THEME_NOTICE_BACK);
  _spinbox->setBorderColor(THEME_FOCUS_BORDER);
  _spinbox->setBorder(true);
  _spinbox->setCornerRadius(10);
  _spinbox->setWidth(UI_WIDTH - SAFE_X * 4);
  _spinbox->setHeight(52);
  _spinbox->setPos(getCenterX(_spinbox), getCenterY(_spinbox));

  if (isFmBand())
  {
    _spinbox->setType(SpinBox::TYPE_FLOAT);
    _spinbox->setMin(spec.min_freq / 100.0f);
    _spinbox->setMax(spec.max_freq / 100.0f);
    _spinbox->setStep(_cfg.fm_step / 100.0f);
    _spinbox->setValue(getCurrentFreq() / 100.0f);
  }
  else
  {
    _spinbox->setType(SpinBox::TYPE_INT);
    _spinbox->setMin(static_cast<float>(spec.min_freq));
    _spinbox->setMax(static_cast<float>(spec.max_freq));
    _spinbox->setStep(static_cast<float>(_cfg.am_step));
    _spinbox->setValue(static_cast<float>(getCurrentFreq()));
  }

  addFooterHint(STR_SPIN_HINT);
}

void ReceiverContext::handleDirectFreqState()
{
  if (_input.isHolded(BTN_UP) || _input.isHolded(BTN_RIGHT))
  {
    _spinbox->up();
  }
  else if (_input.isHolded(BTN_DOWN) || _input.isHolded(BTN_LEFT))
  {
    _spinbox->down();
  }
  else if (_input.isReleased(BTN_BACK))
  {
    showMainScreen();
  }
  else if (_input.isReleased(BTN_OK))
  {
    const float val = _spinbox->getValue();
    const uint16_t freq = isFmBand()
                              ? static_cast<uint16_t>(val * 100.0f + 0.5f)
                              : static_cast<uint16_t>(val + 0.5f);
    tuneFrequency(freq);
    showMainScreen();
  }
}

// -----------------------------------------------------------------------------------------------------------------------
// Сканування діапазону та результати
// -----------------------------------------------------------------------------------------------------------------------

void ReceiverContext::showScanningScreen()
{
  clearWidgetPointers();
  _state_handler = &ReceiverContext::handleScanningState;

  WidgetCreator::StatusCardWidgets widgets;
  setLayout(WidgetCreator::createStatusCardLayout(
      "Сканування",
      BANDS[_cfg.band].name,
      "Пошук станцій...",
      "BACK: зупинити",
      THEME_FOCUS_BORDER,
      &widgets));

  _scan_sub_lbl = widgets.subtitle;
}

void ReceiverContext::handleScanningState()
{
  if (_input.isReleased(BTN_BACK) || _input.isReleased(BTN_OK))
  {
    cancelSeek();
    showScanResultsScreen();
    return;
  }

  pollSeek();
}

void ReceiverContext::showScanResultsScreen()
{
  _state_handler = &ReceiverContext::handleScanResultsState;

  if (_scan_results.empty())
  {
    clearWidgetPointers();
    setLayout(WidgetCreator::createStatusCardLayout(
        "Сканування", "Станцій не знайдено", BANDS[_cfg.band].range_label, "BACK / OK: назад", THEME_CONTEXT_BORDER));
    return;
  }

  char title[32];
  snprintf(title, sizeof(title), "Знайдено: %u", static_cast<unsigned>(_scan_results.size()));
  createMenuScreen(title, STR_SELECT_HINT, false);

  char buf[40];
  for (size_t i = 0; i < _scan_results.size(); ++i)
  {
    const StationEntry& st = _scan_results[i];
    snprintf(buf, sizeof(buf), "%s  R:%u S:%u",
             formatFrequency(st.band, st.frequency).c_str(), st.rssi, st.snr);
    MenuItem* item = WidgetCreator::getMenuItem(static_cast<uint16_t>(i + 1));
    item->setLabel(WidgetCreator::getItemLabel(buf, font_9x15));
    _menu->addItem(item);
  }

  finalizeMenuScrollbar();
}

void ReceiverContext::handleScanResultsState()
{
  if (!_menu)
  {
    if (_input.isReleased(BTN_BACK) || _input.isReleased(BTN_OK))
      showMainScreen();

    return;
  }

  if (handleMenuNav())
    return;

  if (_input.isReleased(BTN_BACK))
  {
    showMainScreen();
  }
  else if (_input.isReleased(BTN_OK))
  {
    const uint16_t pos = _menu->getCurrFocusPos();
    if (pos < _scan_results.size())
      tuneFrequency(_scan_results[pos].frequency);

    showMainScreen();
  }
}

// -----------------------------------------------------------------------------------------------------------------------
// Закладки станцій
// -----------------------------------------------------------------------------------------------------------------------

void ReceiverContext::showBookmarksScreen()
{
  _state_handler = &ReceiverContext::handleBookmarksState;

  if (_bookmarks.empty())
  {
    clearWidgetPointers();
    setLayout(WidgetCreator::createStatusCardLayout(
        "Закладки", "Список порожній", "Додайте станцію через меню", "BACK / OK: назад", THEME_CONTEXT_BORDER));
    return;
  }

  createMenuScreen("Закладки", STR_SELECT_HINT, false);

  char buf[32];
  for (size_t i = 0; i < _bookmarks.size(); ++i)
  {
    const StationEntry& bm = _bookmarks[i];
    snprintf(buf, sizeof(buf), "%s  %s", BANDS[bm.band].name, formatFrequency(bm.band, bm.frequency).c_str());
    MenuItem* item = WidgetCreator::getMenuItem(static_cast<uint16_t>(i + 1));
    item->setLabel(WidgetCreator::getItemLabel(buf, font_9x15));
    _menu->addItem(item);
  }

  finalizeMenuScrollbar();
}

void ReceiverContext::handleBookmarksState()
{
  if (!_menu)
  {
    if (_input.isReleased(BTN_BACK) || _input.isReleased(BTN_OK))
      showMainScreen();

    return;
  }

  if (handleMenuNav())
    return;

  if (_input.isReleased(BTN_BACK))
    showMainScreen();
  else if (_input.isReleased(BTN_OK))
    showBookmarkContextMenu();
}

void ReceiverContext::showBookmarkContextMenu()
{
  _state_handler = &ReceiverContext::handleBookmarkContextMenuState;

  _context_menu = WidgetCreator::getContextMenu(ID_CONTEXT_MENU);
  getLayout()->addWidget(_context_menu);

  MenuItem* tune_item = WidgetCreator::getMenuItem(ID_BM_TUNE);
  tune_item->setLabel(WidgetCreator::getItemLabel("Увімкнути", font_9x15));
  _context_menu->addItem(tune_item);

  MenuItem* del_item = WidgetCreator::getMenuItem(ID_BM_DELETE);
  del_item->setLabel(WidgetCreator::getItemLabel(STR_DELETE, font_9x15));
  _context_menu->addItem(del_item);

  const uint16_t menu_h = _context_menu->getItemHeight() * _context_menu->getSize() + 4;
  _context_menu->setHeight(menu_h);
  _context_menu->setPos(UI_WIDTH - _context_menu->getWidth() - DISPLAY_PADDING, UI_HEIGHT - FOOTER_H - menu_h);
}

void ReceiverContext::handleBookmarkContextMenuState()
{
  if (_input.isHolded(BTN_UP))
  {
    _context_menu->focusUp();
  }
  else if (_input.isHolded(BTN_DOWN))
  {
    _context_menu->focusDown();
  }
  else if (_input.isReleased(BTN_BACK))
  {
    getLayout()->delWidgetByID(ID_CONTEXT_MENU);
    _context_menu = nullptr;
    _state_handler = &ReceiverContext::handleBookmarksState;
  }
  else if (_input.isReleased(BTN_OK))
  {
    const uint16_t action = _context_menu->getCurrItemID();
    const uint16_t idx = _menu->getCurrFocusPos();

    if (action == ID_BM_TUNE && idx < _bookmarks.size())
    {
      const StationEntry bm = _bookmarks[idx];
      if (switchBand(bm.band, bm.frequency))
        showMainScreen();

      return;
    }

    if (action == ID_BM_DELETE && idx < _bookmarks.size())
    {
      _bookmarks.erase(_bookmarks.begin() + idx);
      saveBookmarks();
      showBookmarksScreen();
      showToast(STR_SUCCESS);
    }
  }
}

// -----------------------------------------------------------------------------------------------------------------------
// Екрани налаштувань (Звук/AGC, FM, AM, Обладнання/I2C)
// -----------------------------------------------------------------------------------------------------------------------

void ReceiverContext::showSettingsScreen(SettingsGroup group)
{
  _settings_group = group;
  _state_handler = &ReceiverContext::handleSettingsState;
  _editing_item = false;

  const char* title = STR_PREFERENCES;
  const char* hint = STR_SETTINGS_HINT;

  if (group == SETTINGS_AUDIO)
  {
    title = "Звук та AGC";
  }
  else if (group == SETTINGS_FM)
  {
    title = "Налаштування FM";
  }
  else if (group == SETTINGS_AM)
  {
    title = "Налаштування AM";
  }
  else if (group == SETTINGS_I2S)
  {
    title = "Налаштування I2S";
    hint = STR_HW_HINT;
  }
  else
  {
    title = "Налаштування I2C/HW";
    hint = STR_HW_HINT;
  }

  createMenuScreen(title, hint, true);

  if (group == SETTINGS_AUDIO)
  {
    const uint8_t max_gain = isFmBand() ? MAX_FM_AGC_GAIN : MAX_AM_AGC_GAIN;
    const uint8_t max_att = isFmBand() ? 31 : 63;
    const uint8_t max_snr = isFmBand() ? 15 : 63;
    const uint16_t max_cap = isFmBand() ? MAX_FM_ANT_CAP : MAX_AM_ANT_CAP;

    _menu->addItem(createSpinItem(ID_SET_VOLUME, "Гучність", 0.0f, MAX_VOLUME, _cfg.volume));
    _menu->addItem(createToggleItem(ID_SET_MUTE_LEFT, "Mute лівий", _cfg.mute_left));
    _menu->addItem(createToggleItem(ID_SET_MUTE_RIGHT, "Mute правий", _cfg.mute_right));
    _menu->addItem(createToggleItem(ID_SET_AGC_AUTO, "Авто AGC", _cfg.agc_enabled));
    _menu->addItem(createSpinItem(ID_SET_AGC_GAIN, "Індекс AGC", 0.0f, max_gain, std::min<uint8_t>(_cfg.agc_gain, max_gain)));
    _menu->addItem(createSpinItem(ID_SET_SOFT_MUTE_ATT, "SoftMute дБ", 0.0f, max_att,
                                  isFmBand() ? _cfg.fm_soft_mute_att : _cfg.am_soft_mute_att));
    _menu->addItem(createSpinItem(ID_SET_SOFT_MUTE_SNR, "SoftMute SNR", 0.0f, max_snr,
                                  isFmBand() ? _cfg.fm_soft_mute_snr : _cfg.am_soft_mute_snr));
    _menu->addItem(createSpinItem(ID_SET_ANT_CAP, "Антена (0=А)", 0.0f, max_cap,
                                  isFmBand() ? _cfg.fm_ant_cap : _cfg.am_ant_cap, isFmBand() ? 1.0f : 10.0f, 64));
  }
  else if (group == SETTINGS_FM)
  {
    _menu->addItem(createToggleItem(ID_SET_FM_DEEMPH, "Деемф. 50мкс", _cfg.fm_deemph_50us));

    MenuItem* flt = WidgetCreator::getMenuItem(ID_SET_FM_FILTER);
    flt->setLabel(WidgetCreator::getItemLabel("", font_9x15));
    _menu->addItem(flt);
    refreshOptionItemLabel(ID_SET_FM_FILTER);

    _menu->addItem(createToggleItem(ID_SET_FM_RDS, "RDS декодер", _cfg.fm_rds_enabled));
    _menu->addItem(createSpinItem(ID_SET_FM_RDS_ERR, "RDS помилки", 0.0f, 3.0f, _cfg.rds_max_err));
    _menu->addItem(createToggleItem(ID_SET_FM_FORCE_MONO, "Примус. моно", _cfg.fm_force_mono));
    _menu->addItem(createSpinItem(ID_SET_FM_HICUT, "Hi-Cut (0-7)", 0.0f, 7.0f, _cfg.fm_hicut_level));
    _menu->addItem(createSpinItem(ID_SET_FM_MAX_ERR, "AFC похибка", 0.0f, 255.0f, _cfg.fm_max_tune_err));
    _menu->addItem(createSpinItem(ID_SET_FM_SEEK_SNR, "Пошук SNR", 0.0f, 127.0f, _cfg.fm_seek_snr));
    _menu->addItem(createSpinItem(ID_SET_FM_SEEK_RSSI, "Пошук RSSI", 0.0f, 127.0f, _cfg.fm_seek_rssi));
    _menu->addItem(createToggleItem(ID_SET_SEEK_WRAP, "Пошук по колу", _cfg.seek_wrap));
  }
  else if (group == SETTINGS_AM)
  {
    MenuItem* flt = WidgetCreator::getMenuItem(ID_SET_AM_FILTER);
    flt->setLabel(WidgetCreator::getItemLabel("", font_9x15));
    _menu->addItem(flt);
    refreshOptionItemLabel(ID_SET_AM_FILTER);

    _menu->addItem(createToggleItem(ID_SET_AM_PLN_REJECT, "Фільтр 50/60Гц", _cfg.am_pln_reject));
    _menu->addItem(createToggleItem(ID_SET_AM_DEEMPH, "Деемф. 50мкс", _cfg.am_deemph));
    _menu->addItem(createSpinItem(ID_SET_AM_AVC_GAIN, "AVC дБ", 12.0f, 90.0f, _cfg.am_avc_gain / 10.0f));
    _menu->addItem(createSpinItem(ID_SET_AM_SM_RATE, "SM швидк.", 1.0f, 255.0f, _cfg.am_soft_mute_rate, 5.0f));
    _menu->addItem(createSpinItem(ID_SET_AM_SM_SLOPE, "SM нахил", 1.0f, 5.0f, _cfg.am_soft_mute_slope));
    _menu->addItem(createSpinItem(ID_SET_AM_SEEK_SNR, "Пошук SNR", 0.0f, 63.0f, _cfg.am_seek_snr));
    _menu->addItem(createSpinItem(ID_SET_AM_SEEK_RSSI, "Пошук RSSI", 0.0f, 63.0f, _cfg.am_seek_rssi));
    _menu->addItem(createToggleItem(ID_SET_SEEK_WRAP, "Пошук по колу", _cfg.seek_wrap));
  }
  else if (group == SETTINGS_I2S)
  {
    _menu->addItem(createToggleItem(ID_SET_I2S_BRIDGE, "Міст I2S->OUT", _hw.i2s_bridge));
    _menu->addItem(createSpinItem(ID_SET_I2S_SCK, "I2S SCK GPIO", 0.0f, MAX_GPIO_PIN, _hw.i2s_sck));
    _menu->addItem(createSpinItem(ID_SET_I2S_WS, "I2S WS GPIO", 0.0f, MAX_GPIO_PIN, _hw.i2s_ws));
    _menu->addItem(createSpinItem(ID_SET_I2S_SD, "I2S SD GPIO", 0.0f, MAX_GPIO_PIN, _hw.i2s_sd));
    _menu->addItem(createSpinItem(ID_SET_I2S_RATE, "Частота Гц", 0.0f, 48000.0f, _hw.digital_rate, 1.0f, 66));
    _menu->addItem(createToggleItem(ID_SET_I2S_DCLK_REF, "Такт від DCLK", _hw.i2s_dclk_ref));
    _menu->addItem(createToggleItem(ID_SET_AUDIO_AMP, "Підсилювач", _hw.audio_amp));
  }
  else
  {
    _menu->addItem(createSpinItem(ID_SET_I2C_PORT, "Порт I2C", 0.0f, 1.0f, _hw.i2c_port));
    _menu->addItem(createSpinItem(ID_SET_I2C_SDA, "SDA GPIO", 0.0f, MAX_GPIO_PIN, _hw.i2c_sda));
    _menu->addItem(createSpinItem(ID_SET_I2C_SCL, "SCL GPIO", 0.0f, MAX_GPIO_PIN, _hw.i2c_scl));
    _menu->addItem(createSpinItem(ID_SET_RST_PIN, "RST (-1=вимк)", -1.0f, MAX_GPIO_PIN, _hw.reset_pin));

    MenuItem* addr_item = WidgetCreator::getMenuItem(ID_SET_I2C_ADDR);
    addr_item->setLabel(WidgetCreator::getItemLabel("", font_9x15));
    _menu->addItem(addr_item);
    refreshOptionItemLabel(ID_SET_I2C_ADDR);

    _menu->addItem(createToggleItem(ID_SET_CRYSTAL, "Кварц 32.768к", _hw.crystal));

    MenuItem* audio_item = WidgetCreator::getMenuItem(ID_SET_AUDIO_MODE);
    audio_item->setLabel(WidgetCreator::getItemLabel("", font_9x15));
    _menu->addItem(audio_item);
    refreshOptionItemLabel(ID_SET_AUDIO_MODE);

    _menu->addItem(createSpinItem(ID_SET_GPO_OUT, "GPO вих.(0-7)", 0.0f, 7.0f, _hw.gpo_outputs));
    _menu->addItem(createSpinItem(ID_SET_GPO_LVL, "GPO рівн.(0-7)", 0.0f, 7.0f, _hw.gpo_levels));
  }

  finalizeMenuScrollbar();
}

void ReceiverContext::refreshOptionItemLabel(uint16_t item_id)
{
  IWidget* widget = _menu->getWidgetByID(item_id);
  if (!widget)
    return;

  MenuItem* item = widget->castTo<MenuItem>();
  char buf[40];

  if (item_id == ID_SET_FM_FILTER)
    snprintf(buf, sizeof(buf), "Фільтр: %s", FM_FILTER_NAMES[_cfg.fm_filter]);
  else if (item_id == ID_SET_AM_FILTER)
    snprintf(buf, sizeof(buf), "Фільтр: %s", AM_FILTER_NAMES[_cfg.am_filter]);
  else if (item_id == ID_SET_I2C_ADDR)
    snprintf(buf, sizeof(buf), "Адреса I2C: 0x%02X", _hw.i2c_addr);
  else if (item_id == ID_SET_AUDIO_MODE)
    snprintf(buf, sizeof(buf), "Аудіо: %s", getAudioModeName(_hw.audio));
  else
    return;

  item->getLabel()->setText(buf);
}

void ReceiverContext::toggleSettingEdit()
{
  IWidget* curr = _menu->getCurrItem();
  if (!curr)
    return;

  if (curr->getTypeID() == IWidget::TYPE_TOGGLE_ITEM)
  {
    ToggleItem* toggle = curr->castTo<ToggleItem>();
    toggle->toggle();
    const bool state = toggle->isOn();
    const uint16_t id = toggle->getID();

    switch (id)
    {
      case ID_SET_MUTE_LEFT:
        _cfg.mute_left = state;
        _cfg_dirty = true;
        applyAudioSettings();
        break;

      case ID_SET_MUTE_RIGHT:
        _cfg.mute_right = state;
        _cfg_dirty = true;
        applyAudioSettings();
        break;

      case ID_SET_AGC_AUTO:
        _cfg.agc_enabled = state;
        _cfg_dirty = true;
        applyAudioSettings();
        break;

      case ID_SET_FM_DEEMPH:
        _cfg.fm_deemph_50us = state;
        _cfg_dirty = true;
        applyFmSettings();
        break;

      case ID_SET_FM_RDS:
        _cfg.fm_rds_enabled = state;
        _cfg_dirty = true;
        applyFmSettings();
        break;

      case ID_SET_FM_FORCE_MONO:
        _cfg.fm_force_mono = state;
        _cfg_dirty = true;
        applyFmSettings();
        break;

      case ID_SET_AM_PLN_REJECT:
        _cfg.am_pln_reject = state;
        _cfg_dirty = true;
        applyAmSettings();
        break;

      case ID_SET_AM_DEEMPH:
        _cfg.am_deemph = state;
        _cfg_dirty = true;
        applyAmSettings();
        break;

      case ID_SET_SEEK_WRAP:
        _cfg.seek_wrap = state;
        _cfg_dirty = true;
        break;

      case ID_SET_CRYSTAL:
        _hw.crystal = state;
        if (_hw.crystal)
        {
          _hw.i2s_bridge = false;
          if (_hw.audio != Si4732::AUDIO_ANALOG)
          {
            _hw.audio = Si4732::AUDIO_ANALOG;
            refreshOptionItemLabel(ID_SET_AUDIO_MODE);
          }
        }
        _hw_changed = true;
        break;

      case ID_SET_I2S_BRIDGE:
        _hw.i2s_bridge = state;
        if (_hw.i2s_bridge)
        {
          _hw.crystal = false;
          if (_hw.audio == Si4732::AUDIO_ANALOG)
            _hw.audio = Si4732::AUDIO_DIGITAL;
          if (_hw.digital_rate == 0)
          {
            _hw.digital_rate = 48000;
            if (IWidget* rate_item = _menu->getWidgetByID(ID_SET_I2S_RATE))
              rate_item->castTo<SpinItem>()->setValue(_hw.digital_rate);
          }
        }
        _hw_changed = true;
        break;

      case ID_SET_I2S_DCLK_REF:
        _hw.i2s_dclk_ref = state;
        _hw_changed = true;
        break;

      case ID_SET_AUDIO_AMP:
        _hw.audio_amp = state;
        _hw_changed = true;
        break;

      default:
        break;
    }

    return;
  }

  _editing_item = !_editing_item;
  const uint16_t color = _editing_item ? THEME_TEXT_ACCENT : THEME_TEXT;

  if (curr->getTypeID() == IWidget::TYPE_SPIN_ITEM)
  {
    SpinItem* spin = curr->castTo<SpinItem>();
    spin->getLabel()->setTextColor(color);
    spin->getSpin()->setTextColor(color);
  }
  else
  {
    curr->castTo<MenuItem>()->getLabel()->setTextColor(color);
  }
}

void ReceiverContext::stepSettingValue(bool forward)
{
  IWidget* curr = _menu->getCurrItem();
  if (!curr)
    return;

  const uint16_t id = curr->getID();

  if (curr->getTypeID() == IWidget::TYPE_SPIN_ITEM)
  {
    SpinItem* item = curr->castTo<SpinItem>();

    if (id == ID_SET_I2C_PORT)
    {
      _hw.i2c_port = _hw.i2c_port == 0 ? 1 : 0;
      item->setValue(_hw.i2c_port);
      _hw_changed = true;
      return;
    }

    if (id == ID_SET_I2C_SDA || id == ID_SET_I2C_SCL || id == ID_SET_RST_PIN ||
        id == ID_SET_I2S_SCK || id == ID_SET_I2S_WS || id == ID_SET_I2S_SD)
    {
      const int8_t busy[] = {
          id == ID_SET_I2C_SDA ? static_cast<int8_t>(-1) : static_cast<int8_t>(_hw.i2c_sda),
          id == ID_SET_I2C_SCL ? static_cast<int8_t>(-1) : static_cast<int8_t>(_hw.i2c_scl),
          id == ID_SET_RST_PIN ? static_cast<int8_t>(-1) : _hw.reset_pin,
          static_cast<int8_t>(PIN_I2S_OUT_BCLK),
          static_cast<int8_t>(PIN_I2S_OUT_LRC),
          static_cast<int8_t>(PIN_I2S_OUT_DOUT),
          id == ID_SET_I2S_SCK ? static_cast<int8_t>(-1) : static_cast<int8_t>(_hw.i2s_sck),
          id == ID_SET_I2S_WS ? static_cast<int8_t>(-1) : static_cast<int8_t>(_hw.i2s_ws),
          id == ID_SET_I2S_SD ? static_cast<int8_t>(-1) : static_cast<int8_t>(_hw.i2s_sd)};

      if (id == ID_SET_RST_PIN)
      {
        stepResetPin(_hw.reset_pin, forward, busy, std::size(busy));
        item->setValue(_hw.reset_pin);
      }
      else
      {
        uint8_t& target = id == ID_SET_I2C_SDA   ? _hw.i2c_sda
                          : id == ID_SET_I2C_SCL ? _hw.i2c_scl
                          : id == ID_SET_I2S_SCK ? _hw.i2s_sck
                          : id == ID_SET_I2S_WS  ? _hw.i2s_ws
                                                 : _hw.i2s_sd;
        stepAvailablePin(target, forward, busy, std::size(busy));
        item->setValue(target);
      }

      _hw_changed = true;
      return;
    }

    if (id == ID_SET_I2S_RATE)
    {
      stepValue(DIGITAL_RATES, _hw.digital_rate, forward);
      if (_hw.i2s_bridge && _hw.digital_rate == 0)
        stepValue(DIGITAL_RATES, _hw.digital_rate, forward);
      item->setValue(_hw.digital_rate);
      _hw_changed = true;
      return;
    }

    if (forward)
      item->up();
    else
      item->down();

    const int32_t val = static_cast<int32_t>(item->getValue() + 0.5f);

    switch (id)
    {
      case ID_SET_VOLUME:
        _cfg.volume = static_cast<uint8_t>(val);
        _cfg_dirty = true;
        applyAudioSettings();
        break;

      case ID_SET_AGC_GAIN:
        _cfg.agc_gain = static_cast<uint8_t>(val);
        _cfg_dirty = true;
        applyAudioSettings();
        break;

      case ID_SET_SOFT_MUTE_ATT:
        if (isFmBand())
          _cfg.fm_soft_mute_att = static_cast<uint8_t>(val);
        else
          _cfg.am_soft_mute_att = static_cast<uint8_t>(val);
        _cfg_dirty = true;
        applyAudioSettings();
        break;

      case ID_SET_SOFT_MUTE_SNR:
        if (isFmBand())
          _cfg.fm_soft_mute_snr = static_cast<uint8_t>(val);
        else
          _cfg.am_soft_mute_snr = static_cast<uint8_t>(val);
        _cfg_dirty = true;
        applyAudioSettings();
        break;

      case ID_SET_ANT_CAP:
        if (isFmBand())
          _cfg.fm_ant_cap = static_cast<uint16_t>(val);
        else
          _cfg.am_ant_cap = static_cast<uint16_t>(val);
        _cfg_dirty = true;
        tuneFrequency(getCurrentFreq());
        break;

      case ID_SET_FM_RDS_ERR:
        _cfg.rds_max_err = static_cast<uint8_t>(val);
        _cfg_dirty = true;
        applyFmSettings();
        break;

      case ID_SET_FM_HICUT:
        _cfg.fm_hicut_level = static_cast<uint8_t>(val);
        _cfg_dirty = true;
        applyFmSettings();
        break;

      case ID_SET_FM_MAX_ERR:
        _cfg.fm_max_tune_err = static_cast<uint8_t>(val);
        _cfg_dirty = true;
        applyFmSettings();
        break;

      case ID_SET_FM_SEEK_SNR:
        _cfg.fm_seek_snr = static_cast<uint8_t>(val);
        _cfg_dirty = true;
        applySeekSettings();
        break;

      case ID_SET_FM_SEEK_RSSI:
        _cfg.fm_seek_rssi = static_cast<uint8_t>(val);
        _cfg_dirty = true;
        applySeekSettings();
        break;

      case ID_SET_AM_AVC_GAIN:
        _cfg.am_avc_gain = std::clamp<uint16_t>(static_cast<uint16_t>(val) * 10u, 121u, 903u);
        _cfg_dirty = true;
        applyAmSettings();
        break;

      case ID_SET_AM_SM_RATE:
        _cfg.am_soft_mute_rate = static_cast<uint8_t>(val);
        _cfg_dirty = true;
        applyAmSettings();
        break;

      case ID_SET_AM_SM_SLOPE:
        _cfg.am_soft_mute_slope = static_cast<uint8_t>(val);
        _cfg_dirty = true;
        applyAmSettings();
        break;

      case ID_SET_AM_SEEK_SNR:
        _cfg.am_seek_snr = static_cast<uint8_t>(val);
        _cfg_dirty = true;
        applySeekSettings();
        break;

      case ID_SET_AM_SEEK_RSSI:
        _cfg.am_seek_rssi = static_cast<uint8_t>(val);
        _cfg_dirty = true;
        applySeekSettings();
        break;

      case ID_SET_GPO_OUT:
        _hw.gpo_outputs = static_cast<uint8_t>(val);
        _hw_changed = true;
        break;

      case ID_SET_GPO_LVL:
        _hw.gpo_levels = static_cast<uint8_t>(val);
        _hw_changed = true;
        break;

      default:
        break;
    }

    return;
  }

  // Текстові перемикачі опцій
  if (id == ID_SET_FM_FILTER)
  {
    const uint8_t count = static_cast<uint8_t>(std::size(FM_FILTER_NAMES));
    _cfg.fm_filter = static_cast<uint8_t>((_cfg.fm_filter + (forward ? 1 : count - 1)) % count);
    _cfg_dirty = true;
    applyFmSettings();
  }
  else if (id == ID_SET_AM_FILTER)
  {
    const uint8_t count = static_cast<uint8_t>(std::size(AM_FILTER_NAMES));
    _cfg.am_filter = static_cast<uint8_t>((_cfg.am_filter + (forward ? 1 : count - 1)) % count);
    _cfg_dirty = true;
    applyAmSettings();
  }
  else if (id == ID_SET_I2C_ADDR)
  {
    _hw.i2c_addr = _hw.i2c_addr == SI4732_ADDR_LOW ? SI4732_ADDR_HIGH : SI4732_ADDR_LOW;
    _hw_changed = true;
  }
  else if (id == ID_SET_AUDIO_MODE)
  {
    stepValue(AUDIO_MODES, _hw.audio, forward);
    if (_hw.audio == Si4732::AUDIO_ANALOG)
    {
      _hw.i2s_bridge = false;
    }
    else if (_hw.crystal)
    {
      _hw.crystal = false;
      if (IWidget* cr = _menu->getWidgetByID(ID_SET_CRYSTAL))
        cr->castTo<ToggleItem>()->setOn(false);
    }
    _hw_changed = true;
  }

  refreshOptionItemLabel(id);
}

void ReceiverContext::handleSettingsState()
{
  if (_input.isReleased(BTN_BACK))
  {
    if (_editing_item)
    {
      toggleSettingEdit();
      return;
    }

    if (_settings_group == SETTINGS_HW || _settings_group == SETTINGS_I2S)
    {
      if (_hw_changed)
      {
        saveHwConfig();
        _hw_changed = false;
        initHardware();
        return;
      }

      if (_hw_ready)
        showMainScreen();
      else
        initHardware();

      return;
    }

    if (_cfg_dirty)
      saveRadioConfig();

    showMainScreen();
    return;
  }

  if (_input.isReleased(BTN_OK))
  {
    toggleSettingEdit();
    return;
  }

  if (!_editing_item)
  {
    handleMenuNav();
    return;
  }

  const bool forward = _input.isHolded(BTN_UP) || _input.isHolded(BTN_RIGHT);
  const bool backward = !forward && (_input.isHolded(BTN_DOWN) || _input.isHolded(BTN_LEFT));
  if (forward || backward)
    stepSettingValue(forward);
}

// -----------------------------------------------------------------------------------------------------------------------
// Екран інформації про мікросхему SI4732
// -----------------------------------------------------------------------------------------------------------------------

void ReceiverContext::showChipInfoScreen()
{
  clearWidgetPointers();
  _state_handler = &ReceiverContext::handleChipInfoState;

  Si4732::TuneStatus tune{};
  _radio.readTuneStatus(tune, false, false);
  _radio.readSignalQuality(_quality);
  _radio.readAgcStatus(_agc_status);

  char status[40];
  snprintf(status, sizeof(status), "SI4732  Lib: 0x%02X", _library_id);

  char details[224];
  snprintf(details, sizeof(details),
           "I2C%u SDA:%u SCL:%u 0x%02X RST:%d\n"
           "I2S:%s SCK:%u WS:%u SD:%u\n"
           "Аудіо:%s %uГц  Антена:%u\n"
           "AGC:%s(%u)  Valid:%s",
           _hw.i2c_port, _hw.i2c_sda, _hw.i2c_scl, _hw.i2c_addr, static_cast<int>(_hw.reset_pin),
           _hw.i2s_bridge ? "ON" : "OFF", _hw.i2s_sck, _hw.i2s_ws, _hw.i2s_sd,
           getAudioModeName(_hw.audio), _hw.digital_rate, tune.antenna_capacitor,
           _agc_status.enabled ? "Авто" : "Руч.", _agc_status.gain_index,
           _quality.valid ? "так" : "ні");

  setLayout(WidgetCreator::createStatusCardLayout(
      "Інформація SI4732", status, details, "BACK / OK: назад", THEME_FOCUS_BORDER));
}

void ReceiverContext::handleChipInfoState()
{
  if (_input.isReleased(BTN_BACK) || _input.isReleased(BTN_OK))
    showMainScreen();
}
