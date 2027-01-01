#include "Mp3Context.h"

#include <driver/gpio.h>
#include <esp_sleep.h>

#include <algorithm>
#include <iterator>

#include "../WidgetCreator.h"
#include "./res/clock.h"
#include "./res/pause.h"
#include "./res/play.h"
#include "./res/speaker.h"
#include "context/menu/MenuContext.h"
#include "manager/UsbManager.h"
#include "manager/WiFiManager.h"
#include "widget/menu/item/ToggleItem.h"

static constexpr BaseType_t AUDIO_TASK_CORE = 1;
static constexpr BtnID WAKE_BUTTONS[] = {
    BtnID::BTN_OK, BtnID::BTN_BACK, BtnID::BTN_LEFT, BtnID::BTN_RIGHT, BtnID::BTN_UP, BtnID::BTN_DOWN};
static constexpr int32_t LABEL_HEIGHT = 20;
static constexpr int32_t CONTROL_ICON_SIZE = 16;
static constexpr int32_t PLAYER_GAP = 5;
static constexpr int32_t SPECTRUM_HEIGHT = std::min<int32_t>(55, UI_HEIGHT / 5);
static constexpr int32_t SPECTRUM_Y = UI_HEIGHT - 40 - SPECTRUM_HEIGHT;
static constexpr int32_t HEADER_HEIGHT = LABEL_HEIGHT * 2 + 2;
static constexpr int32_t COVER_SPACE = std::min<int32_t>(UI_WIDTH, SPECTRUM_Y - HEADER_HEIGHT);
static constexpr uint16_t COVER_RADIUS = std::max<int32_t>(0, COVER_SPACE / 2 - PLAYER_GAP);
static constexpr unsigned long UPD_TRACK_INF_INTERVAL = 1000UL;
static constexpr uint8_t TRACKS_ITEMS_NUM = 5;
static constexpr uint32_t MINUTE_MS = 60000UL;
static constexpr uint16_t STOP_TIMER_MIN = 5;
static constexpr uint16_t STOP_TIMER_MAX = 180;

static const char STR_PLAYLIST_PREF[] = "playlist";
static const char STR_TRACK_NAME_PREF[] = "trackname";
static const char STR_VOLUME_PREF[] = "volume";
static const char STR_TRACK_POS_PREF[] = "trackpos";
static const char STR_TRACK_TIME_PREF[] = "tracktime";
static const char STR_EQ_ENABLED_PREF[] = "eqenabled";
static const char STR_COVER_ENABLED_PREF[] = "coverenabled";
static const char STR_EQ_GAINS_PREF[] = "eqgains";
static const char STR_NEOPIXEL_PREF[] = "neopixel";
static constexpr int16_t NEOPIXEL_PINS[] = {48, 47, 21, 14, 13, 12};
static const char STR_VISUALIZER_PREF[] = "visualizer";
static const char STR_STOP_TIMER_ENABLED_PREF[] = "stoptimer";
static const char STR_STOP_TIMER_MINUTES_PREF[] = "stoptimemin";

static const char STR_ZERO_TRACK_TIME[] = "000:00";
static constexpr char TRACK_TIME_FORMAT[] = "%03lu:%02lu";
static const char STR_STOPPED[] = "Зупинено";
static constexpr char MP3_EQ_FORMAT[] = "%d,%d,%d";
static constexpr char MP3_VISUALIZER_FORMAT[] = "%d,%d,%d,%d,%d,%d,%d";
static constexpr char MP3_POSITION_SAVE_ERROR[] = "Не вдалося зберегти позицію";
static constexpr char MP3_EQUALIZER_LABEL[] = "Налаштування еквалайзера";
static constexpr char MP3_VISUALIZER_LABEL[] = "Візуалізатор";
static constexpr char MP3_SAVE_HINT[] = "Утримуйте OK для збереження";
static constexpr char MP3_STOP_TIMER_LABEL[] = "Таймер зупинки";
static constexpr char MP3_STOP_TIMER_TIME_LABEL[] = "Час до вимкнення:";
static constexpr char MP3_MINUTES_SUFFIX[] = " хв";
static constexpr char MP3_STOP_TIMER_FORMAT[] = "%lu хв";
static constexpr char MP3_AUDIO_ERROR[] = "Помилка аудіо";
static constexpr char MP3_TITLE[] = "Музика";
static constexpr char MP3_PLAYLIST_NOT_FOUND[] = "Плейлист не знайдено";
static constexpr char MP3_FILES_NOT_FOUND[] = "Аудіофайли не знайдено";
static constexpr char MP3_TRACK_NOT_FOUND[] = "Трек не знайдено";
static constexpr char MP3_DIRECTORY_OPEN_ERROR[] = "Не вдалося відкрити каталог аудіо";
static constexpr char MP3_RESUME_UNAVAILABLE[] = "Відновлення позиції недоступне";
static constexpr char MP3_SEEK_UNAVAILABLE[] = "Перемотування недоступне";
static constexpr char MP3_SAVED_TRACK_NOT_FOUND[] = "Збережений трек не знайдено";
static constexpr const char* MP3_SETTINGS_LABELS[] = {
    "Монозвук", "Увімкнути еквалайзер", "Обкладинки треків", MP3_STOP_TIMER_LABEL};
static constexpr const char* MP3_SETTINGS_KEYS[] = {
    STR_PREF_MONO_AUDIO, STR_EQ_ENABLED_PREF, STR_COVER_ENABLED_PREF, STR_STOP_TIMER_ENABLED_PREF};
static constexpr const char* MP3_VISUALIZER_SPIN_LABELS[] = {"Чутливість", "Спадання", "Різкість", "Високі", "Низькі", "Середні"};
static constexpr const char* MP3_EQUALIZER_LABELS[] = {"Низькі, дБ", "Середні, дБ", "Високі, дБ"};

bool Mp3Context::loop()
{
  return true;
}

void Mp3Context::updateCpuFrequency(bool radio_mode)
{
  setCpuFrequency(radio_mode || _fs.isUsbMounted() || _neo_enabled || (_gui_enabled && _visualizer_screen_enabled) ? FREQ_MAX : FREQ_BALANCED);
  if (_wifi.isEnabled())
    _wifi.setSleepType(radio_mode ? WIFI_PS_NONE : WIFI_PS_MIN_MODEM);
}

void Mp3Context::savePref()
{
  bool saved = SettingsManager::set(STR_VOLUME_PREF, String(_volume));
  if (!_track_name.isEmpty())
  {
    saved = SettingsManager::set(STR_TRACK_POS_PREF, String(_track_pos)) && saved;
    saved = SettingsManager::set(STR_TRACK_TIME_PREF, String(_track_time)) && saved;
    saved = SettingsManager::set(STR_PLAYLIST_PREF, _playlist_name) && saved;
    saved = SettingsManager::set(STR_TRACK_NAME_PREF, _track_name) && saved;
  }
  if (!saved)
    showToast(MP3_POSITION_SAVE_ERROR);
}

void Mp3Context::loadPlayerSettings()
{
  if (!_player_state_loaded)
  {
    _volume = atoi(SettingsManager::get(STR_VOLUME_PREF).c_str());
    if (_volume == 0)
      _volume = 5;
    _track_pos = atoi(SettingsManager::get(STR_TRACK_POS_PREF).c_str());
    _track_time = atoi(SettingsManager::get(STR_TRACK_TIME_PREF).c_str());
    _playlist_name = SettingsManager::get(STR_PLAYLIST_PREF);
    _track_name = SettingsManager::get(STR_TRACK_NAME_PREF);
    _cover_enabled = SettingsManager::get(STR_COVER_ENABLED_PREF).equals(STR_VALUE_ONE);
    _stop_timer_enabled = SettingsManager::get(STR_STOP_TIMER_ENABLED_PREF).equals(STR_VALUE_ONE);
    const int timer_minutes = atoi(SettingsManager::get(STR_STOP_TIMER_MINUTES_PREF).c_str());
    if (timer_minutes >= STOP_TIMER_MIN && timer_minutes <= STOP_TIMER_MAX)
      _stop_timer_minutes = timer_minutes;
    resetStopTimer();
    _stop_timer_tick = millis();
    _player_state_loaded = true;
  }

  _audio.setVolume(_volume);
  _audio.forceMono(SettingsManager::get(STR_PREF_MONO_AUDIO).equals(STR_VALUE_ONE));

  int low = 0, mid = 0, high = 0;
  const String gains = SettingsManager::get(STR_EQ_GAINS_PREF);
  if (sscanf(gains.c_str(), MP3_EQ_FORMAT, &low, &mid, &high) != 3 ||
      low < -12 || low > 12 || mid < -12 || mid > 12 || high < -12 || high > 12)
    low = mid = high = 0;
  _eq_gains[0] = low;
  _eq_gains[1] = mid;
  _eq_gains[2] = high;
  _audio.setEqualizer(low, mid, high);
  _audio.setEqualizerEnabled(SettingsManager::get(STR_EQ_ENABLED_PREF).equals(STR_VALUE_ONE));

  int screen = 1, sensitivity = 3, release = 180, sharpness = 190;
  int high_gain = 3, low_gain = 1, mid_gain = 1;
  const String settings = SettingsManager::get(STR_VISUALIZER_PREF);
  if (sscanf(settings.c_str(), MP3_VISUALIZER_FORMAT, &screen, &sensitivity, &release,
             &sharpness, &high_gain, &low_gain, &mid_gain) != 7 ||
      screen < 0 || screen > 1 ||
      sensitivity < 1 || sensitivity > 10 || release < 5 || release > 255 ||
      sharpness < 5 || sharpness > 255 || high_gain < 1 || high_gain > 10 ||
      low_gain < 1 || low_gain > 10 || mid_gain < 1 || mid_gain > 10)
  {
    screen = 1;
    sensitivity = 3;
    release = 180;
    sharpness = 190;
    high_gain = 3;
    low_gain = mid_gain = 1;
  }
  _visualizer_screen_enabled = screen;
  _visualizer_sensitivity = sensitivity;
  _visualizer_release = release;
  _visualizer_sharpness = sharpness;
  _visualizer_high = high_gain;
  _visualizer_low = low_gain;
  _visualizer_mid = mid_gain;
  _visualizer.setSensitivity(sensitivity);
  _visualizer.setResponse(255, release, sharpness);
  if (!_neo_loaded)
    loadNeoPixelSettings();
  updateCpuFrequency(_is_radio_mode && !_track_name.isEmpty());
}

void Mp3Context::addSettingsScrollbar(EmptyLayout* layout)
{
  _scrollbar = new ScrollBar(ID_SCROLL);
  _scrollbar->setSliderColor(THEME_SCROLLBAR_SLIDER);
  layout->addWidget(_scrollbar);
  _scrollbar->setWidth(SCROLLBAR_WIDTH);
  _scrollbar->setHeight(_settings_menu->getHeight());
  _scrollbar->setPos(UI_WIDTH - SCROLLBAR_WIDTH, _settings_menu->getYPosLoc());
  _scrollbar->setMax(_settings_menu->getSize());
}

void Mp3Context::showSettingsTmpl()
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  _settings_menu = new FixedMenu(ID_F_MENU);
  layout->addWidget(_settings_menu);
  _settings_menu->setBackColor(COLOR_MENU_ITEM);
  _settings_menu->setWidth(UI_WIDTH - SCROLLBAR_WIDTH - 2);
  _settings_menu->setHeight(UI_HEIGHT - DISPLAY_CUTOUT * 2);
  _settings_menu->setPos(0, DISPLAY_CUTOUT);
  _settings_menu->setItemHeight((_settings_menu->getHeight() - 2) / 5);

  for (uint8_t i = 0; i < std::size(MP3_SETTINGS_KEYS); ++i)
  {
    ToggleItem* item = new ToggleItem(ID_SETTINGS_MONO + i);
    item->setBackColor(COLOR_MENU_ITEM);
    item->getToggle()->setLeverColor(THEME_TOGGLE_LEVER);
    item->getToggle()->setOnColor(THEME_TOGGLE_ON);
    item->getToggle()->setOffColor(THEME_TOGGLE_OFF);
    _settings_menu->addItem(item);
    item->setFocusBorderColor(THEME_FOCUS_BORDER);
    item->setFocusBackColor(COLOR_FOCUS_BACK);
    item->setChangingBorder(true);
    item->setChangingBack(true);
    item->setLabel(WidgetCreator::getItemLabel(MP3_SETTINGS_LABELS[i], font_10x20));
    item->getToggle()->setWidth(40);
    item->getToggle()->setHeight(20);
    item->getToggle()->setCornerRadius(7);
    item->setOn(SettingsManager::get(MP3_SETTINGS_KEYS[i]).equals(STR_VALUE_ONE));
  }

  MenuItem* timer = WidgetCreator::getMenuItem(ID_SETTINGS_TIMER_TIME);
  timer->setLabel(WidgetCreator::getItemLabel(String(MP3_STOP_TIMER_TIME_LABEL) + ' ' + String(_stop_timer_minutes) + MP3_MINUTES_SUFFIX, font_9x15));
  _settings_menu->addItem(timer);
  MenuItem* equalizer = WidgetCreator::getMenuItem(ID_SETTINGS_EQ);
  equalizer->setLabel(WidgetCreator::getItemLabel(MP3_EQUALIZER_LABEL, font_10x20));
  _settings_menu->addItem(equalizer);
  MenuItem* visualizer = WidgetCreator::getMenuItem(ID_SETTINGS_VISUALIZER);
  visualizer->setLabel(WidgetCreator::getItemLabel(MP3_VISUALIZER_LABEL, font_10x20));
  _settings_menu->addItem(visualizer);
  MenuItem* neopixel = WidgetCreator::getMenuItem(ID_SETTINGS_NEOPIXEL);
  neopixel->setLabel(WidgetCreator::getItemLabel("NeoPixel", font_10x20));
  _settings_menu->addItem(neopixel);
  addSettingsScrollbar(layout);
  _state_handler = &Mp3Context::handleSettings;
  setLayout(layout);
}

void Mp3Context::showStopTimerTmpl()
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  _settings_menu = new FixedMenu(ID_F_MENU);
  layout->addWidget(_settings_menu);
  _settings_menu->setBackColor(COLOR_MENU_ITEM);
  _settings_menu->setWidth(UI_WIDTH - SCROLLBAR_WIDTH - 2);
  _settings_menu->setHeight(UI_HEIGHT - DISPLAY_CUTOUT * 2);
  _settings_menu->setPos(0, DISPLAY_CUTOUT);
  _settings_menu->setItemHeight((_settings_menu->getHeight() - 2) / 5);

  _stop_timer_item = new SpinItem(ID_SETTINGS_TIMER_TIME);
  _stop_timer_item->setBackColor(COLOR_MENU_ITEM);
  _settings_menu->addItem(_stop_timer_item);
  _stop_timer_item->setFocusBorderColor(THEME_FOCUS_BORDER);
  _stop_timer_item->setFocusBackColor(COLOR_FOCUS_BACK);
  _stop_timer_item->setChangingBorder(true);
  _stop_timer_item->setChangingBack(true);
  _stop_timer_item->setLabel(WidgetCreator::getItemLabel(MP3_STOP_TIMER_TIME_LABEL, font_9x15));
  _stop_timer_item->getSpin()->setFont(font_10x20);
  _stop_timer_item->getSpin()->setWidth(50);
  _stop_timer_item->getSpin()->setBackColor(COLOR_MENU_ITEM);
  _stop_timer_item->getSpin()->setTextColor(THEME_TEXT);
  _stop_timer_item->getSpin()->setStep(1.0f);
  _stop_timer_item->setMin(STOP_TIMER_MIN);
  _stop_timer_item->setMax(STOP_TIMER_MAX);
  _stop_timer_item->setValue(_stop_timer_minutes);
  addSettingsScrollbar(layout);
  _state_handler = &Mp3Context::handleStopTimer;
  setLayout(layout);
  showToast(MP3_SAVE_HINT);
}

void Mp3Context::resetStopTimer()
{
  _stop_timer_remaining = static_cast<uint32_t>(_stop_timer_minutes) * MINUTE_MS;
}

bool Mp3Context::applyNeoPixelSettings(const int8_t* bands, uint16_t length, bool enabled)
{
  for (uint8_t i = 0; i < 16; ++i)
    _visualizer.clearNeoPixelOutput(i);

  if (!enabled)
    return true;

  for (uint8_t i = 0; i < std::size(NEOPIXEL_PINS); ++i)
  {
    if (bands[i] < 0)
      continue;

    const uint32_t red = (31 * bands[i] / 15) * 255 / 31;
    const uint32_t green = (63 * (15 - bands[i]) / 15) * 255 / 63;
    if (!_visualizer.setNeoPixelOutput(i, bands[i], NEOPIXEL_PINS[i], length, (red << 16) | (green << 8) | 255))
    {
      for (uint8_t j = 0; j < 16; ++j)
        _visualizer.clearNeoPixelOutput(j);

      return false;
    }
  }
  _visualizer.clearNeoPixels();
  return true;
}

void Mp3Context::loadNeoPixelSettings()
{
  _neo_loaded = true;
  const String settings = SettingsManager::get(STR_NEOPIXEL_PREF);
  if (settings.isEmpty())
    return;

  long values[8];
  const char* cursor = settings.c_str();
  for (uint8_t i = 0; i < 8; ++i)
  {
    char* end = nullptr;
    values[i] = strtol(cursor, &end, 10);
    if (end == cursor || (i < 7 ? *end != ',' : (*end != '\0' && *end != ',')))
      return;

    cursor = *end == ',' ? end + 1 : end;
  }
  long brightness = 255;
  if (*cursor)
  {
    char* end = nullptr;
    brightness = strtol(cursor, &end, 10);
    if (end == cursor || *end != '\0' || brightness < 0 || brightness > 255)
      return;
  }
  else if (cursor > settings.c_str() && cursor[-1] == ',')
    return;

  if (values[0] < 0 || values[0] > 1 || values[1] < 1 || values[1] > 256)
    return;

  int8_t bands[std::size(NEOPIXEL_PINS)];
  for (uint8_t i = 0; i < std::size(NEOPIXEL_PINS); ++i)
  {
    const long band = values[i + 2];
    if (band < 0 || band > 16)
      return;

    bands[i] = band - 1;
  }
  if (!applyNeoPixelSettings(bands, values[1], values[0] != 0))
  {
    showToast("Помилка NeoPixel");
    return;
  }
  for (uint8_t i = 0; i < std::size(NEOPIXEL_PINS); ++i)
    _neo_bands[i] = bands[i];
  _neo_length = values[1];
  _neo_enabled = values[0] != 0;
  _neo_brightness = brightness;
  _visualizer.setNeoPixelBrightness(_neo_brightness);
}

EmptyLayout* Mp3Context::createVisualizerLayout(uint16_t id, const char* label, bool enabled)
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  _settings_menu = new FixedMenu(ID_F_MENU);
  layout->addWidget(_settings_menu);
  _settings_menu->setBackColor(COLOR_MENU_ITEM);
  _settings_menu->setWidth(UI_WIDTH - SCROLLBAR_WIDTH - 2);
  _settings_menu->setHeight(UI_HEIGHT - DISPLAY_CUTOUT * 2);
  _settings_menu->setPos(0, DISPLAY_CUTOUT);
  _settings_menu->setItemHeight((_settings_menu->getHeight() - 2) / 3);

  _visualizer_toggle = new ToggleItem(id);
  _visualizer_toggle->setBackColor(COLOR_MENU_ITEM);
  _visualizer_toggle->getToggle()->setLeverColor(THEME_TOGGLE_LEVER);
  _visualizer_toggle->getToggle()->setOnColor(THEME_TOGGLE_ON);
  _visualizer_toggle->getToggle()->setOffColor(THEME_TOGGLE_OFF);
  _settings_menu->addItem(_visualizer_toggle);
  _visualizer_toggle->setFocusBorderColor(THEME_FOCUS_BORDER);
  _visualizer_toggle->setFocusBackColor(COLOR_FOCUS_BACK);
  _visualizer_toggle->setChangingBorder(true);
  _visualizer_toggle->setChangingBack(true);
  _visualizer_toggle->setLabel(WidgetCreator::getItemLabel(label, font_10x20));
  _visualizer_toggle->getToggle()->setWidth(40);
  _visualizer_toggle->getToggle()->setHeight(20);
  _visualizer_toggle->getToggle()->setCornerRadius(7);
  _visualizer_toggle->setOn(enabled);

  return layout;
}

void Mp3Context::showNeoPixelSettings()
{
  EmptyLayout* layout = createVisualizerLayout(ID_NEOPIXEL_ENABLED, "Увімкнути", _neo_enabled);
  for (uint8_t i = 0; i < std::size(_visualizer_items); ++i)
  {
    SpinItem* item = new SpinItem(ID_NEOPIXEL_LENGTH + i);
    item->setBackColor(COLOR_MENU_ITEM);
    _visualizer_items[i] = item;
    _settings_menu->addItem(item);
    item->setFocusBorderColor(THEME_FOCUS_BORDER);
    item->setFocusBackColor(COLOR_FOCUS_BACK);
    item->setChangingBorder(true);
    item->setChangingBack(true);
    const String label = i == 0 ? String("Довжина") : i == 7 ? String("Яскравість LED") :
                                                               String("GPIO ") + String(NEOPIXEL_PINS[i - 1]);
    item->setLabel(WidgetCreator::getItemLabel(label, font_10x20));
    item->getSpin()->setFont(font_10x20);
    item->getSpin()->setWidth(50);
    item->getSpin()->setBackColor(COLOR_MENU_ITEM);
    item->getSpin()->setTextColor(THEME_TEXT);
    item->getSpin()->setStep(1.0f);
    item->setMin(i == 0 ? 1.0f : 0.0f);
    item->setMax(i == 0 ? 256.0f : i == 7 ? 255.0f :
                                            16.0f);
    item->setValue(i == 0 ? _neo_length : i == 7 ? _neo_brightness :
                                                   _neo_bands[i - 1] + 1);
  }
  _visualizer_editing = false;
  addSettingsScrollbar(layout);
  _state_handler = &Mp3Context::handleVisualizer;
  setLayout(layout);
  showToast("0 - вимкнено; утримуйте OK");
}

void Mp3Context::saveNeoPixelSettings()
{
  const bool enabled = _visualizer_toggle->isOn();
  const uint16_t length = _visualizer_items[0]->getValue();
  const uint8_t brightness = _visualizer_items[7]->getValue();
  int8_t bands[std::size(NEOPIXEL_PINS)];
  for (uint8_t i = 0; i < std::size(NEOPIXEL_PINS); ++i)
    bands[i] = _visualizer_items[i + 1]->getValue() - 1;

  char value[64];
  int written = snprintf(value, sizeof(value), "%d,%u", enabled ? 1 : 0, static_cast<unsigned>(length));
  for (uint8_t i = 0; i < std::size(NEOPIXEL_PINS); ++i)
  {
    if (written < 0 || static_cast<size_t>(written) >= sizeof(value))
    {
      showToast(STR_FAIL);
      return;
    }
    const int result = snprintf(value + written, sizeof(value) - written, ",%u", static_cast<unsigned>(bands[i] + 1));
    if (result < 0 || static_cast<size_t>(result) >= sizeof(value) - written)
    {
      showToast(STR_FAIL);
      return;
    }
    written += result;
  }
  const int result = snprintf(value + written, sizeof(value) - written, ",%u", static_cast<unsigned>(brightness));
  if (result < 0 || static_cast<size_t>(result) >= sizeof(value) - written)
  {
    showToast(STR_FAIL);
    return;
  }
  if (!applyNeoPixelSettings(bands, length, enabled))
  {
    if (!applyNeoPixelSettings(_neo_bands, _neo_length, _neo_enabled))
      _neo_enabled = false;
    _visualizer.setNeoPixelBrightness(_neo_brightness);
    showToast("Помилка NeoPixel");
    return;
  }
  if (!SettingsManager::set(STR_NEOPIXEL_PREF, value))
  {
    if (!applyNeoPixelSettings(_neo_bands, _neo_length, _neo_enabled))
      _neo_enabled = false;
    _visualizer.setNeoPixelBrightness(_neo_brightness);
    showToast(STR_FAIL);
    return;
  }
  for (uint8_t i = 0; i < std::size(NEOPIXEL_PINS); ++i)
    _neo_bands[i] = bands[i];
  _neo_length = length;
  _neo_enabled = enabled;
  _neo_brightness = brightness;
  _visualizer.setNeoPixelBrightness(_neo_brightness);
  _neo_output_active = false;
  updateCpuFrequency(_is_radio_mode && !_track_name.isEmpty());
  showToast(STR_SUCCESS);
}

void Mp3Context::showVisualizerSettings()
{
  EmptyLayout* layout = createVisualizerLayout(ID_VISUALIZER_SCREEN, "Екран", _visualizer_screen_enabled);
  const uint8_t spin_values[] = {_visualizer_sensitivity, _visualizer_release, _visualizer_sharpness,
                                 _visualizer_high, _visualizer_low, _visualizer_mid};
  for (uint8_t i = 0; i < std::size(spin_values); ++i)
  {
    SpinItem* item = new SpinItem(ID_VISUALIZER_SENSITIVITY + i);
    item->setBackColor(COLOR_MENU_ITEM);
    _visualizer_items[i] = item;
    _settings_menu->addItem(item);
    item->setFocusBorderColor(THEME_FOCUS_BORDER);
    item->setFocusBackColor(COLOR_FOCUS_BACK);
    item->setChangingBorder(true);
    item->setChangingBack(true);
    item->setLabel(WidgetCreator::getItemLabel(MP3_VISUALIZER_SPIN_LABELS[i], font_10x20));
    item->getSpin()->setFont(font_10x20);
    item->getSpin()->setWidth(50);
    item->getSpin()->setBackColor(COLOR_MENU_ITEM);
    item->getSpin()->setTextColor(THEME_TEXT);
    const bool gain_setting = i == 0 || i >= 3;
    item->getSpin()->setStep(gain_setting ? 1.0f : 5.0f);
    item->setMin(gain_setting ? 1.0f : 5.0f);
    item->setMax(gain_setting ? 10.0f : 255.0f);
    item->setValue(spin_values[i]);
  }
  _visualizer_editing = false;
  addSettingsScrollbar(layout);
  _state_handler = &Mp3Context::handleVisualizer;
  setLayout(layout);
  showToast(MP3_SAVE_HINT);
}

void Mp3Context::saveVisualizerSettings()
{
  const int screen = _visualizer_toggle->isOn();
  const int sensitivity = _visualizer_items[0]->getValue();
  const int release = _visualizer_items[1]->getValue();
  const int sharpness = _visualizer_items[2]->getValue();
  const int high = _visualizer_items[3]->getValue();
  const int low = _visualizer_items[4]->getValue();
  const int mid = _visualizer_items[5]->getValue();
  char value[40];
  snprintf(value, sizeof(value), MP3_VISUALIZER_FORMAT, screen, sensitivity, release, sharpness, high, low, mid);
  if (!SettingsManager::set(STR_VISUALIZER_PREF, value))
  {
    showToast(STR_FAIL);
    return;
  }
  _visualizer_screen_enabled = screen;
  _visualizer_sensitivity = sensitivity;
  _visualizer_release = release;
  _visualizer_sharpness = sharpness;
  _visualizer_high = high;
  _visualizer_low = low;
  _visualizer_mid = mid;
  _visualizer.setSensitivity(sensitivity);
  _visualizer.setResponse(255, release, sharpness);
  updateCpuFrequency(_is_radio_mode && !_track_name.isEmpty());
  showToast(STR_SUCCESS);
}

void Mp3Context::showEqualizerTmpl()
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  _settings_menu = new FixedMenu(ID_F_MENU);
  layout->addWidget(_settings_menu);
  _settings_menu->setBackColor(COLOR_MENU_ITEM);
  _settings_menu->setWidth(UI_WIDTH - SCROLLBAR_WIDTH - 2);
  _settings_menu->setHeight(UI_HEIGHT - DISPLAY_CUTOUT * 2);
  _settings_menu->setPos(0, DISPLAY_CUTOUT);
  _settings_menu->setItemHeight((_settings_menu->getHeight() - 2) / 3);

  for (uint8_t i = 0; i < 3; i++)
  {
    SpinItem* item = new SpinItem(ID_EQ_LOW + i);
    item->setBackColor(COLOR_MENU_ITEM);
    _eq_items[i] = item;
    _settings_menu->addItem(item);
    item->setFocusBorderColor(THEME_FOCUS_BORDER);
    item->setFocusBackColor(COLOR_FOCUS_BACK);
    item->setChangingBorder(true);
    item->setChangingBack(true);
    item->setLabel(WidgetCreator::getItemLabel(MP3_EQUALIZER_LABELS[i], font_10x20));
    item->getSpin()->setFont(font_10x20);
    item->getSpin()->setWidth(50);
    item->getSpin()->setBackColor(COLOR_MENU_ITEM);
    item->getSpin()->setTextColor(THEME_TEXT);
    item->getSpin()->setStep(1.0f);
    item->setMin(-12.0f);
    item->setMax(12.0f);
    item->setValue(_eq_gains[i]);
  }
  _eq_editing = false;
  addSettingsScrollbar(layout);
  _state_handler = &Mp3Context::handleEqualizer;
  setLayout(layout);
  showToast(MP3_SAVE_HINT);
}

void Mp3Context::applyEqualizerPreview()
{
  _audio.setEqualizer(_eq_items[0]->getValue(), _eq_items[1]->getValue(), _eq_items[2]->getValue());
}

void Mp3Context::saveEqualizer()
{
  const int low = _eq_items[0]->getValue();
  const int mid = _eq_items[1]->getValue();
  const int high = _eq_items[2]->getValue();
  char value[16];
  snprintf(value, sizeof(value), MP3_EQ_FORMAT, low, mid, high);
  if (!SettingsManager::set(STR_EQ_GAINS_PREF, value))
  {
    showToast(STR_FAIL);
    return;
  }
  _eq_gains[0] = low;
  _eq_gains[1] = mid;
  _eq_gains[2] = high;
  showToast(STR_SUCCESS);
}

//-------------------------------------------------------------------------------------------

Mp3Context::Mp3Context(const String& directory, const String& track)
    : _visualizer(&_display, 10, SPECTRUM_Y, UI_WIDTH - 20, SPECTRUM_HEIGHT)
{
  setCpuFrequency(FREQ_BALANCED);

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  if (!_fs.isMounted() && !_fs.isUsbMounted())
  {
    showSDErrTmpl();
    return;
  }

  _on_usb = !_fs.isMounted();
  initStorage(directory, track);
}

void Mp3Context::initStorage(const String& directory, const String& track)
{
  if (!_audio.begin(AUDIO_TASK_CORE))
  {
    showAudioErrTmpl();
    return;
  }
  _audio.setVolumeSteps(30);
  _visualizer.setEffect(SpectrumVisualizer::BARS);
  _visualizer.setColors(COLOR_MAIN_BACK, THEME_SPECTRUM_START, THEME_SPECTRUM_END);
  _visualizer.setResponse(255, 180, 190);
  _visualizer.setSensitivity(3.0f);
  _visualizer.setTransientMode(true);

  _explorer.setShowHidden(SettingsManager::get(STR_PREF_SHOW_HIDDEN, STR_FILE_SETTINGS_DIR) == STR_VALUE_ONE);
  _explorer.setExtensions({STR_MP3_EXT, STR_FLAC_EXT, STR_AAC_EXT, STR_FM_EXT});
  indexPlaylists();
  showPlaylistsTmpl();
  fillTracks(0);
  if (!directory.isEmpty())
  {
    if (_explorer.open(directory) != FileExplorer::OK)
    {
      showToast(MP3_PLAYLIST_NOT_FOUND);
      return;
    }
    _playlist_name = _explorer.getPath();
    indexTracks();
    showTracksTmpl();
    fillTracks(0);
    for (size_t i = 0; i < _tracks.size(); ++i)
    {
      if (track.isEmpty() || track == _tracks[i].getName())
      {
        _track_name = _tracks[i].getName();
        _track_pos = i;
        playTrack(false);
        return;
      }
    }
    showToast(track.isEmpty() ? MP3_FILES_NOT_FOUND : MP3_TRACK_NOT_FOUND);
  }
  else if (!_on_usb && !_playlist_name.isEmpty() && _playlist_name != STR_ROOT)
  {
    const FileExplorer::Result result = _explorer.open(_playlist_name);
    if (result == FileExplorer::OK)
    {
      showTracksTmpl();
      fillTracks(0);
    }
    else if (result != FileExplorer::NOT_FOUND)
    {
      showToast(MP3_DIRECTORY_OPEN_ERROR);
    }
  }
}

Mp3Context::~Mp3Context()
{
  if (_wifi.isEnabled())
    _wifi.setSleepType(WIFI_PS_MIN_MODEM);

  clearCover();
}

//-------------------------------------------------------------------------------------------

void Mp3Context::clearCover()
{
  if (!_cover_pixels)
    return;

  if (_state_handler == &Mp3Context::handlePlaying)
  {
    _cover_img->setVisibility(IWidget::INVISIBLE);
    _cover_img->setTransparent(false);
    _cover_img->setSrc(nullptr);
  }

  free(_cover_pixels);
  _cover_pixels = nullptr;
}

void Mp3Context::showPlaying(bool refresh)
{
  loadPlayerSettings();
  IWidgetContainer* container = getLayout();

  if (container)
    container->delWidgets();

  uint8_t paddings{10};

  IWidgetContainer* layout = WidgetCreator::getEmptyLayout();

  _track_name_lbl = new Label(ID_TRACK_NAME);
  layout->addWidget(_track_name_lbl);
  _track_name_lbl->setText(_track_name.isEmpty() ? String(STR_STOPPED) : _track_name);
  _track_name_lbl->setAlign(IWidget::ALIGN_CENTER);
  _track_name_lbl->setGravity(IWidget::GRAVITY_CENTER);
  _track_name_lbl->setBackColor(COLOR_MAIN_BACK);
  _track_name_lbl->setTextColor(THEME_TEXT_ACCENT);
  _track_name_lbl->setWidth(UI_WIDTH - DISPLAY_CUTOUT * 2);
  _track_name_lbl->setHeight(LABEL_HEIGHT);
  _track_name_lbl->setAutoscroll(true);
  _track_name_lbl->setPos(getCenterX(_track_name_lbl), 0);

  const bool show_cover = !_is_radio_mode && _cover_enabled && COVER_RADIUS > 0;
  const int32_t header_height = _stop_timer_enabled ? HEADER_HEIGHT : LABEL_HEIGHT;
  _cover_img = nullptr;
  if (show_cover)
  {
    _cover_img = new Image(ID_TRACK_COVER);
    layout->addWidget(_cover_img);
    _cover_img->setWidth(COVER_RADIUS * 2);
    _cover_img->setHeight(COVER_RADIUS * 2);
    _cover_img->setPos(getCenterX(_cover_img), (header_height + SPECTRUM_Y) / 2 - COVER_RADIUS);
    _cover_img->setTransparent(true);
    if (_cover_pixels)
      _cover_img->setSrc(_cover_pixels);
    else
      _cover_img->setVisibility(IWidget::INVISIBLE);
  }

  if (!_is_radio_mode)
  {
    _progress = new ProgressBar(ID_PROGRESS);
    layout->addWidget(_progress);
    _progress->setBackColor(THEME_PROGRESS_BACK);
    _progress->setProgressColor(THEME_PROGRESS_FILL);
    _progress->setBorderColor(THEME_PROGRESS_BORDER);
    _progress->setMax(9999);
    _progress->setWidth(UI_WIDTH - DISPLAY_CUTOUT * 2);
    _progress->setHeight(10);
    _progress->setProgress(1);
    _progress->setPos(DISPLAY_CUTOUT, UI_HEIGHT - _progress->getHeight());

    _cur_track_time_lbl = _track_name_lbl->clone(ID_CUR_TRACK_TIME);
    layout->addWidget(_cur_track_time_lbl);
    _cur_track_time_lbl->setText(STR_ZERO_TRACK_TIME);
    _cur_track_time_lbl->setAlign(IWidget::ALIGN_END);
    _cur_track_time_lbl->initWidthToFit();
    _cur_track_time_lbl->setBackColor(COLOR_MAIN_BACK);
    _cur_track_time_lbl->setPos(paddings, _progress->getYPos() - 25);
    _cur_track_time_lbl->setAutoscroll(false);

    _gen_track_time_lbl = _cur_track_time_lbl->clone(ID_GEN_TRACK_TIME);
    layout->addWidget(_gen_track_time_lbl);
    _gen_track_time_lbl->setText(STR_ZERO_TRACK_TIME);
    _gen_track_time_lbl->initWidthToFit();
    _gen_track_time_lbl->setPos(UI_WIDTH - _cur_track_time_lbl->getWidth() - paddings, _cur_track_time_lbl->getYPos());
  }
  else
  {
    _stream_title_lbl = new Label(ID_STREAM_TITLE);
    layout->addWidget(_stream_title_lbl);
    _stream_title_lbl->setAlign(IWidget::ALIGN_CENTER);
    _stream_title_lbl->setGravity(IWidget::GRAVITY_CENTER);
    _stream_title_lbl->setBackColor(COLOR_MAIN_BACK);
    _stream_title_lbl->setTextColor(THEME_TEXT);
    _stream_title_lbl->setWidth(UI_WIDTH);
    _stream_title_lbl->setFont(font_inr24);
    _stream_title_lbl->setPos(0, _track_name_lbl->getYPos() + _track_name_lbl->getHeight() + 5);
    _stream_title_lbl->setAutoscroll(true);
    _stream_title_lbl->setFullAutoscroll(false);

    if ((_is_woken_up || refresh) && !_track_name.isEmpty())
    {
      _is_woken_up = false;
      _stream_title_lbl->setText(_audio.getStreamTitle());
    }
  }
  //

  if (_stop_timer_enabled)
  {
    Image* timer_img = new Image(ID_STOP_TIMER_IMG);
    layout->addWidget(timer_img);
    timer_img->setWidth(16);
    timer_img->setHeight(16);
    timer_img->setSrc(CLOCK_IMG);
    timer_img->setTransparent(true);

    _stop_timer_lbl = new Label(ID_STOP_TIMER);
    layout->addWidget(_stop_timer_lbl);
    _stop_timer_lbl->setBackColor(COLOR_MAIN_BACK);
    _stop_timer_lbl->setTextColor(THEME_TEXT_ACCENT);
    _stop_timer_lbl->setHeight(LABEL_HEIGHT);
    _stop_timer_lbl->setGravity(IWidget::GRAVITY_CENTER);
    char text[16];
    snprintf(text, sizeof(text), MP3_STOP_TIMER_FORMAT, static_cast<unsigned long>((_stop_timer_remaining + MINUTE_MS - 1) / MINUTE_MS));
    _stop_timer_lbl->setText(text);
    _stop_timer_lbl->initWidthToFit();
    const int32_t timer_y = _is_radio_mode ? 70 : HEADER_HEIGHT - LABEL_HEIGHT;
    const int32_t timer_x = (UI_WIDTH - timer_img->getWidth() - 4 - _stop_timer_lbl->getWidth()) / 2;
    timer_img->setPos(timer_x, timer_y + (LABEL_HEIGHT - timer_img->getHeight()) / 2);
    _stop_timer_lbl->setPos(timer_x + timer_img->getWidth() + 4, timer_y);
    _stop_timer_display_time = millis();
  }

  _play_btn = new Image(ID_PLAY_BTN);
  layout->addWidget(_play_btn);
  _play_btn->setWidth(CONTROL_ICON_SIZE);
  _play_btn->setHeight(CONTROL_ICON_SIZE);
  _play_btn->setSrc(_is_playing ? PAUSE_IMG : PLAY_IMG);
  _play_btn->setBackColor(COLOR_MAIN_BACK);
  _play_btn->setTransparent(true);

  _volume_lbl = new Label(ID_VOLUME_LBL);
  layout->addWidget(_volume_lbl);
  _volume_lbl->setText(String(_volume));
  _volume_lbl->setAlign(IWidget::ALIGN_END);
  _volume_lbl->setGravity(IWidget::GRAVITY_CENTER);
  _volume_lbl->setHeight(CONTROL_ICON_SIZE);
  _volume_lbl->setWidth(20);
  _volume_lbl->setBackColor(COLOR_MAIN_BACK);
  _volume_lbl->setTextColor(THEME_TEXT_ACCENT);

  uint16_t y_pos;
  if (!_is_radio_mode)
    y_pos = _progress->getYPos() - _volume_lbl->getHeight() - 5;
  else
    y_pos = UI_HEIGHT - _volume_lbl->getHeight() - 5;

  const int32_t controls_x = (UI_WIDTH - 2 * CONTROL_ICON_SIZE - PLAYER_GAP - _volume_lbl->getWidth()) / 2;
  const int32_t speaker_x = controls_x + CONTROL_ICON_SIZE + PLAYER_GAP;
  _play_btn->setPos(controls_x, y_pos);
  _volume_lbl->setPos(speaker_x + CONTROL_ICON_SIZE, y_pos);

  Image* volume_img = new Image(ID_VOLUME_IMG);
  layout->addWidget(volume_img);
  volume_img->setWidth(CONTROL_ICON_SIZE);
  volume_img->setHeight(CONTROL_ICON_SIZE);
  volume_img->setSrc(SPEAKER_IMG);
  volume_img->setBackColor(COLOR_MAIN_BACK);
  volume_img->setTransparent(true);
  volume_img->setPos(speaker_x, y_pos);

  _state_handler = &Mp3Context::handlePlaying;

  setLayout(layout);

  // Необхідно для повторного оновлення довжини поточного треку
  // після увімкнення підсвітки
  if (!refresh)
  {
    _is_new_track = true;
  }
  else if (!_is_radio_mode && !_track_name.isEmpty())
  {
    if (!updateTrackDuration())
      _is_new_track = true;
    updateTrackTime();
  }

  layout->drawForced();
}

void Mp3Context::showTracksTmpl()
{
  IWidgetContainer* layout = WidgetCreator::getEmptyLayout();

  _tracks_list = WidgetCreator::getDynamicMenu(ID_D_MENU);
  layout->addWidget(_tracks_list);
  _tracks_list->setWidth(UI_WIDTH - SCROLLBAR_WIDTH);
  _tracks_list->setHeight(UI_HEIGHT - DISPLAY_CUTOUT * 2);
  _tracks_list->setPos(0, DISPLAY_CUTOUT);
  _tracks_list->setItemHeight((_tracks_list->getHeight() - 2) / TRACKS_ITEMS_NUM);

  _tracks_list->setOnNextItemsLoadHandler(onNextItemsLoad, this);
  _tracks_list->setOnPrevItemsLoadHandler(onPrevItemsLoad, this);

  _scrollbar = new ScrollBar(ID_SCROLL);
  _scrollbar->setSliderColor(THEME_SCROLLBAR_SLIDER);
  layout->addWidget(_scrollbar);
  _scrollbar->setWidth(SCROLLBAR_WIDTH);
  _scrollbar->setHeight(UI_HEIGHT - DISPLAY_CUTOUT * 2);
  _scrollbar->setPos(UI_WIDTH - SCROLLBAR_WIDTH, DISPLAY_CUTOUT);

  _state_handler = &Mp3Context::handleTracks;

  setLayout(layout);
}

void Mp3Context::showPlaylistsTmpl()
{
  loadPlayerSettings();
  _playlist_name = SettingsManager::get(STR_PLAYLIST_PREF);
  _track_name = SettingsManager::get(STR_TRACK_NAME_PREF);
  _track_pos = atoi(SettingsManager::get(STR_TRACK_POS_PREF).c_str());
  _track_time = atoi(SettingsManager::get(STR_TRACK_TIME_PREF).c_str());
  showTracksTmpl();
}

void Mp3Context::fillTracks(uint16_t track_pos)
{
  _tracks_list->delWidgets();
  const size_t entry_count = std::min<size_t>(_explorer.getEntries().size(), UINT16_MAX);

  if (track_pos >= entry_count)
    track_pos = entry_count ? entry_count - 1 : 0;

  std::vector<MenuItem*> items;
  makeMenuTracksItems(items, track_pos, _tracks_list->getItemsPerPage());

  for (MenuItem* item : items)
    _tracks_list->addItem(item);

  _scrollbar->setMax(entry_count);
  _scrollbar->setValue(track_pos);
}

void Mp3Context::makeMenuTracksItems(std::vector<MenuItem*>& items, uint16_t file_pos, uint8_t size)
{
  const std::vector<FileInfo>& entries = _explorer.getEntries();
  if (file_pos >= entries.size())
    return;

  uint32_t read_to = static_cast<uint32_t>(file_pos) + size;

  if (read_to > UINT16_MAX)
    read_to = UINT16_MAX;
  if (read_to > entries.size())
    read_to = entries.size();

  items.clear();
  items.reserve(read_to - file_pos);

  for (uint16_t i = file_pos; i < read_to; ++i)
  {
    MenuItem* item = WidgetCreator::getMenuItem(i + 1);
    items.push_back(item);

    Label* lbl = new Label(1);
    lbl->setTextColor(THEME_TEXT);
    item->setLabel(lbl);
    lbl->setAutoscrollInFocus(true);
    lbl->setFont(font_9x15);

    if (entries[i].isDir())
      item->setImage(WidgetCreator::getFolderIcon());
    lbl->setText(entries[i].getName());
  }
}

void Mp3Context::showPlMenu()
{
  _tracks_list->disable();

  _context_menu = WidgetCreator::getContextMenu(ID_PL_MENU);
  getLayout()->addWidget(_context_menu);

  if (!_playlist_name.isEmpty() && !_track_name.isEmpty() &&
      _fs.fileExistSilently(getTrackPath(_playlist_name.c_str(), _track_name.c_str()).c_str()))
  {
    MenuItem* item = WidgetCreator::getMenuItem(ID_CONT_ITEM);
    item->setLabel(WidgetCreator::getItemLabel(STR_CONTINUE, font_9x15));
    _context_menu->addItem(item);
  }
  MenuItem* settings_item = WidgetCreator::getMenuItem(ID_SETTINGS_ITEM);
  settings_item->setLabel(WidgetCreator::getItemLabel(STR_PREFERENCES, font_9x15));
  _context_menu->addItem(settings_item);

  const uint16_t selected = _tracks_list->getCurrItemID();
  if (selected && selected <= _explorer.getEntries().size() && !_explorer.getEntries()[selected - 1].isDir())
  {
    MenuItem* del_item = WidgetCreator::getMenuItem(ID_ITEM_DEL);
    _context_menu->addItem(del_item);

    Label* upd_lbl = WidgetCreator::getItemLabel(STR_DELETE, font_9x15);
    del_item->setLabel(upd_lbl);
  }

  _context_menu->setHeight(_context_menu->getSize() * _context_menu->getItemHeight() + 4);
  _context_menu->setPos(UI_WIDTH - _context_menu->getWidth(), UI_HEIGHT - _context_menu->getHeight() - DISPLAY_CUTOUT);

  _state_handler = &Mp3Context::handleMenu;
}

void Mp3Context::hidePlMenu()
{
  getLayout()->delWidgetByID(ID_PL_MENU);
  _state_handler = &Mp3Context::handleTracks;
  _tracks_list->enable();
}

const char* Mp3Context::storageRoot() const
{
  return _on_usb ? FileManager::USB_MOUNTPOINT : STR_ROOT;
}

void Mp3Context::showSDErrTmpl()
{
  WidgetCreator::StatusCardWidgets widgets{};
  EmptyLayout* layout = WidgetCreator::createNoSdCardLayout(MP3_TITLE, &widgets);
  _msg_lbl = widgets.status;
  _state_handler = &Mp3Context::handleStorageError;
  setLayout(layout);
}

void Mp3Context::showAudioErrTmpl()
{
  WidgetCreator::StatusCardWidgets widgets{};
  EmptyLayout* layout = WidgetCreator::createStatusCardLayout(MP3_TITLE, MP3_AUDIO_ERROR, "", "BACK - вихід", THEME_ERROR, &widgets);
  _msg_lbl = widgets.status;
  _state_handler = &Mp3Context::handleAudioError;
  setLayout(layout);
}

void Mp3Context::showUsbWaitTmpl()
{
  WidgetCreator::StatusCardWidgets widgets{};
  EmptyLayout* layout = WidgetCreator::createUsbWaitLayout(&widgets);
  _msg_lbl = widgets.status;
  _state_handler = &Mp3Context::handleUsbWait;
  setLayout(layout);
}

//-------------------------------------------------------------------------------------------

Mp3Context::Action Mp3Context::readAction()
{
  if (_state_handler != &Mp3Context::handlePlaying &&
      (_input.isPressed(BtnID::BTN_RIGHT) || _input.isPressed(BtnID::BTN_LEFT)))
    return Action::NONE;

  if (_input.isHolded(BtnID::BTN_UP))
    return Action::UP;
  if (_input.isHolded(BtnID::BTN_DOWN))
    return Action::DOWN;
  if (_input.isReleased(BtnID::BTN_OK))
    return Action::SELECT;
  if (_input.isPressed(BtnID::BTN_OK))
    return Action::CONFIRM;
  if (_input.isReleased(BtnID::BTN_R_DOWN))
    return Action::OPEN_MENU;
  if (_input.isReleased(BtnID::BTN_BACK))
    return Action::BACK;
  if (_input.isPressed(BtnID::BTN_BACK))
    return Action::EXIT;

  return Action::NONE;
}

void Mp3Context::selectTrack()
{
  const uint16_t id = _tracks_list->getCurrItemID();
  if (id && id <= _explorer.getEntries().size())
  {
    const FileInfo& entry = _explorer.getEntries()[id - 1];
    if (entry.isDir())
    {
      if (_explorer.openChild(entry.getName()) == FileExplorer::OK)
        fillTracks(0);
      else
        showToast(STR_FAIL);
      return;
    }
    _track_name = entry.getName();
    _playlist_name = _explorer.getPath();
    indexTracks();
    for (size_t i = 0; i < _tracks.size(); ++i)
      if (_track_name == _tracks[i].getName())
      {
        _track_pos = i;
        playTrack(false);
        break;
      }
  }
}

void Mp3Context::togglePlayback()
{
  if (!_track_name.isEmpty())
  {
    if (!_is_radio_mode)
      _audio.pauseResume();
    else if (_is_playing)
      _audio.stopSong();
    else
      playTrack();

    _is_playing = _audio.isRunning();
    _display.fillRect(_play_btn->getXPos(), _play_btn->getYPos(), CONTROL_ICON_SIZE, CONTROL_ICON_SIZE, COLOR_MAIN_BACK);
    _play_btn->setSrc(_is_playing ? PAUSE_IMG : PLAY_IMG);
    _stop_timer_tick = millis();
  }
}

void Mp3Context::selectMenuItem()
{
  const uint16_t id = _context_menu->getCurrItemID();

  if (id == ID_SETTINGS_ITEM)
  {
    _settings_from_playing = false;
    showSettingsTmpl();
  }
  else if (id == ID_CONT_ITEM)
  {
    if (!_fs.fileExistSilently(getTrackPath(_playlist_name.c_str(), _track_name.c_str()).c_str()) ||
        _explorer.open(_playlist_name) != FileExplorer::OK)
    {
      showToast(MP3_SAVED_TRACK_NOT_FOUND);
      return;
    }
    _tracks.clear();
    indexTracks();
    for (size_t i = 0; i < _tracks.size(); ++i)
      if (_track_name == _tracks[i].getName())
      {
        _track_pos = i;
        showTracksTmpl();
        fillTracks(0);
        playTrack(true);
        return;
      }
    showTracksTmpl();
    fillTracks(0);
    showToast(MP3_SAVED_TRACK_NOT_FOUND);
  }
  else if (id == ID_ITEM_DEL)
  {
    const String selected_name = _tracks_list->getCurrItemText();
    if (selected_name.isEmpty())
      return;

    if (_explorer.removeFile(selected_name))
    {
      const uint16_t selected = _tracks_list->getCurrItemID();
      const uint16_t previous = selected > 1 ? selected - 2 : 0;

      hidePlMenu();
      if (_explorer.refresh() != FileExplorer::OK)
        showToast(STR_FAIL);
      fillTracks(previous);
    }
    else
    {
      showToast(STR_FAIL);
    }
  }
}

void Mp3Context::selectSetting()
{
  const uint16_t id = _settings_menu->getCurrItemID();
  if (id == ID_SETTINGS_EQ)
  {
    showEqualizerTmpl();
    return;
  }
  if (id == ID_SETTINGS_NEOPIXEL)
  {
    showNeoPixelSettings();
    return;
  }
  if (id == ID_SETTINGS_VISUALIZER)
  {
    showVisualizerSettings();
    return;
  }
  if (id == ID_SETTINGS_TIMER_TIME)
  {
    showStopTimerTmpl();
    return;
  }
  ToggleItem* item = _settings_menu->getCurrItem()->castTo<ToggleItem>();
  const bool enabled = !item->isOn();
  if (SettingsManager::set(MP3_SETTINGS_KEYS[id - ID_SETTINGS_MONO], enabled ? STR_VALUE_ONE : STR_VALUE_ZERO))
  {
    item->setOn(enabled);
    if (id == ID_SETTINGS_COVER_ENABLED)
    {
      _cover_enabled = enabled;
      _audio.setCoverEnabled(enabled && COVER_RADIUS > 0);
      if (!enabled)
        clearCover();
    }
    else if (id == ID_SETTINGS_TIMER_ENABLED)
    {
      _stop_timer_enabled = enabled;
      resetStopTimer();
      _stop_timer_tick = millis();
    }
    loadPlayerSettings();
  }
  else
  {
    showToast(STR_FAIL);
  }
}

void Mp3Context::editVisualizerItem()
{
  const uint16_t id = _settings_menu->getCurrItemID();
  if (id == ID_VISUALIZER_SCREEN || id == ID_NEOPIXEL_ENABLED)
  {
    ToggleItem* item = _settings_menu->getCurrItem()->castTo<ToggleItem>();
    item->setOn(!item->isOn());
  }
  else
  {
    _visualizer_editing = !_visualizer_editing;
    SpinItem* item = _settings_menu->getCurrItem()->castTo<SpinItem>();
    item->getLabel()->setTextColor(_visualizer_editing ? THEME_TEXT_ACCENT : THEME_TEXT);
    item->getSpin()->setTextColor(_visualizer_editing ? THEME_TEXT_ACCENT : THEME_TEXT);
  }
}

void Mp3Context::openParent()
{
  const char* root = storageRoot();
  if (_explorer.getPath() == root)
  {
    openContext(new MenuContext());
  }
  else if (_explorer.openParent() != FileExplorer::OK)
  {
    showToast(STR_FAIL);
  }
  else if (_explorer.getPath() == root)
  {
    showPlaylistsTmpl();
    fillTracks(0);
  }
  else
  {
    fillTracks(0);
  }
}

void Mp3Context::leaveSettings()
{
  if (_settings_from_playing)
  {
    showPlaying(true);
  }
  else
  {
    showTracksTmpl();
    fillTracks(0);
  }
}

void Mp3Context::leavePlayback()
{
  clearCover();
  if (!_is_radio_mode)
    _track_time = _resume_time ? _resume_time : _audio.getAudioCurrentTime();
  else
    _track_time = 0;
  _audio.stopSong();
  _is_playing = false;
  resetStopTimer();
  _is_radio_mode = false;
  updateCpuFrequency(false);
  savePref();
  if (_explorer.open(_playlist_name) != FileExplorer::OK)
  {
    indexPlaylists();
    showPlaylistsTmpl();
    fillTracks(0);
    showToast(STR_FAIL);
    return;
  }
  showTracksTmpl();
  size_t selected = 0;
  for (size_t i = 0; i < _explorer.getEntries().size(); ++i)
    if (_track_name == _explorer.getEntries()[i].getName())
    {
      selected = i;
      break;
    }
  fillTracks(selected);
}

void Mp3Context::handleTracks()
{
  switch (readAction())
  {
    case Action::UP:
      _tracks_list->focusUp();
      _scrollbar->scrollUp();
      break;
    case Action::DOWN:
      _tracks_list->focusDown();
      _scrollbar->scrollDown();
      break;
    case Action::SELECT:
      selectTrack();
      break;
    case Action::OPEN_MENU:
      showPlMenu();
      break;
    case Action::BACK:
      openParent();
      break;
    default:
      break;
  }
}

void Mp3Context::handlePlaying()
{
  if (handleSeekInput())
    return;

  switch (readAction())
  {
    case Action::UP:
      volumeUp();
      break;
    case Action::DOWN:
      volumeDown();
      break;
    case Action::SELECT:
      togglePlayback();
      break;
    case Action::CONFIRM:
      changeBackLight();
      break;
    case Action::OPEN_MENU:
      _settings_from_playing = true;
      showSettingsTmpl();
      break;
    case Action::EXIT:
      leavePlayback();
      break;
    default:
      break;
  }
}

void Mp3Context::handleMenu()
{
  switch (readAction())
  {
    case Action::UP:
      _context_menu->focusUp();
      break;
    case Action::DOWN:
      _context_menu->focusDown();
      break;
    case Action::SELECT:
      selectMenuItem();
      break;
    case Action::BACK:
      hidePlMenu();
      break;
    default:
      break;
  }
}

void Mp3Context::moveSettingsFocus(bool up)
{
  if (up)
    _settings_menu->focusUp();
  else
    _settings_menu->focusDown();
  _scrollbar->setValue(_settings_menu->getCurrFocusPos());
}

void Mp3Context::handleSettings()
{
  switch (readAction())
  {
    case Action::UP:
      moveSettingsFocus(true);
      break;
    case Action::DOWN:
      moveSettingsFocus(false);
      break;
    case Action::SELECT:
      selectSetting();
      break;
    case Action::BACK:
      leaveSettings();
      break;
    default:
      break;
  }
}

void Mp3Context::handleEqualizer()
{
  const Action action = readAction();
  if (action == Action::UP || action == Action::DOWN)
  {
    const bool up = action == Action::UP;
    if (!_eq_editing)
    {
      moveSettingsFocus(up);
      return;
    }

    SpinItem* item = _settings_menu->getCurrItem()->castTo<SpinItem>();
    if (up && item->getValue() < 12.0f)
      item->up();
    else if (!up && item->getValue() > -12.0f)
      item->down();
    applyEqualizerPreview();
  }
  else if (action == Action::SELECT)
  {
    _eq_editing = !_eq_editing;
    SpinItem* item = _settings_menu->getCurrItem()->castTo<SpinItem>();
    item->getLabel()->setTextColor(_eq_editing ? THEME_TEXT_ACCENT : THEME_TEXT);
    item->getSpin()->setTextColor(_eq_editing ? THEME_TEXT_ACCENT : THEME_TEXT);
  }
  else if (action == Action::CONFIRM)
  {
    saveEqualizer();
  }
  else if (action == Action::BACK)
  {
    _audio.setEqualizer(_eq_gains[0], _eq_gains[1], _eq_gains[2]);
    showSettingsTmpl();
  }
}

void Mp3Context::handleVisualizer()
{
  const Action action = readAction();
  if (action == Action::UP || action == Action::DOWN)
  {
    const bool up = action == Action::UP;
    if (!_visualizer_editing)
    {
      moveSettingsFocus(up);
      return;
    }

    SpinItem* item = _settings_menu->getCurrItem()->castTo<SpinItem>();
    if (up && item->getValue() + item->getSpin()->getStep() <= item->getSpin()->getMax())
      item->up();
    else if (!up && item->getValue() - item->getSpin()->getStep() >= item->getSpin()->getMin())
      item->down();
  }
  else if (action == Action::SELECT)
  {
    editVisualizerItem();
  }
  else if (action == Action::CONFIRM)
  {
    if (_visualizer_toggle->getID() == ID_NEOPIXEL_ENABLED)
      saveNeoPixelSettings();
    else
      saveVisualizerSettings();
  }
  else if (action == Action::BACK)
  {
    showSettingsTmpl();
  }
}

void Mp3Context::handleStopTimer()
{
  const Action action = readAction();
  if (action == Action::UP && _stop_timer_item->getValue() < STOP_TIMER_MAX)
  {
    _stop_timer_item->up();
  }
  else if (action == Action::DOWN && _stop_timer_item->getValue() > STOP_TIMER_MIN)
  {
    _stop_timer_item->down();
  }
  else if (action == Action::CONFIRM)
  {
    const uint16_t minutes = _stop_timer_item->getValue();
    if (SettingsManager::set(STR_STOP_TIMER_MINUTES_PREF, String(minutes)))
    {
      _stop_timer_minutes = minutes;
      resetStopTimer();
      _stop_timer_tick = millis();
      showToast(STR_SUCCESS);
    }
    else
    {
      showToast(STR_FAIL);
    }
  }
  else if (action == Action::BACK)
  {
    showSettingsTmpl();
  }
}

void Mp3Context::handleStorageError()
{
  if (_input.isReleased(BtnID::BTN_OK))
  {
    if (_fs.isUsbMounted())
    {
      _on_usb = true;
      initStorage();
    }
    else if (_usb.enableMscHost())
    {
      if (_fs.isUsbMounted())
      {
        _on_usb = true;
        initStorage();
      }
      else
      {
        showUsbWaitTmpl();
      }
    }
    else
    {
      showToast(STR_FAIL);
    }
  }
  else if (_input.isReleased(BtnID::BTN_BACK))
  {
    openContext(new MenuContext());
  }
}

void Mp3Context::handleAudioError()
{
  if (_input.isReleased(BtnID::BTN_BACK))
    openContext(new MenuContext());
}

void Mp3Context::handleUsbWait()
{
  if (_fs.isUsbMounted() || (_usb.isMscDeviceConnected() && _usb.mountMsc()))
  {
    _on_usb = true;
    initStorage();
    return;
  }

  if (_input.isReleased(BtnID::BTN_BACK))
  {
    _usb.disableMscHost();
    showSDErrTmpl();
  }
}

void Mp3Context::sleepAfterTimer()
{
  _display.disableBackLight();
  _audio.setSpectrumEnabled(false);
  if (_neo_output_active)
  {
    _visualizer.clearNeoPixels();
    _neo_output_active = false;
  }

  // Ручне блокування переводить частину входів у режим без підтягування.
  if (_is_locked)
  {
    _input.enableBtn(BtnID::BTN_BACK);
    _input.enableBtn(BtnID::BTN_LEFT);
    _input.enableBtn(BtnID::BTN_RIGHT);
    _input.enableBtn(BtnID::BTN_R_UP);
    _input.enableBtn(BtnID::BTN_R_DOWN);
    _is_locked = false;
  }

  const bool wifi_enabled = _wifi.isEnabled();
  const String ssid = _wifi.getSSID();
  if (wifi_enabled)
    _wifi.disable();

  size_t configured = 0;
  esp_err_t result = ESP_OK;
  for (const BtnID button : WAKE_BUTTONS)
  {
    result = gpio_wakeup_enable(static_cast<gpio_num_t>(button), GPIO_INTR_LOW_LEVEL);
    if (result != ESP_OK)
      break;

    ++configured;
  }

  if (result == ESP_OK)
    result = esp_sleep_enable_gpio_wakeup();

  if (result == ESP_OK)
  {
    result = esp_light_sleep_start();
    if (esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_GPIO) != ESP_OK)
      log_e("Не вдалося вимкнути пробудження GPIO");
  }

  for (size_t i = 0; i < configured; ++i)
    if (gpio_wakeup_disable(static_cast<gpio_num_t>(WAKE_BUTTONS[i])) != ESP_OK)
      log_e("Не вдалося вимкнути пробудження GPIO %u", static_cast<unsigned>(WAKE_BUTTONS[i]));

  _gui_enabled = true;
  _seek_direction = 0;
  showPlaying(true);
  _display.enableBackLight();
  _state_handler = &Mp3Context::handleWakeRelease;

  if (result != ESP_OK)
    log_e("Light Sleep: %s", esp_err_to_name(result));

  if (wifi_enabled && (!_wifi.enable() || (!ssid.isEmpty() && !_wifi.tryConnectToKnown(ssid))))
    log_e("Не вдалося відновити Wi-Fi");
}

void Mp3Context::handleWakeRelease()
{
  for (const BtnID button : WAKE_BUTTONS)
    if (gpio_get_level(static_cast<gpio_num_t>(button)) == 0)
      return;

  _state_handler = &Mp3Context::handlePlaying;
}

void Mp3Context::update()
{
  const uint32_t now = millis();
  const uint32_t elapsed = now - _stop_timer_tick;
  _stop_timer_tick = now;
  if (_stop_timer_enabled && _is_playing)
  {
    if (elapsed >= _stop_timer_remaining)
    {
      setStopState();
      sleepAfterTimer();
      return;
    }

    _stop_timer_remaining -= elapsed;
  }

  if (_state_handler != &Mp3Context::handlePlaying)
    _seek_direction = 0;

  (this->*_state_handler)();
  if (_state_handler == &Mp3Context::handleStorageError)
    return;

  const bool spectrum_visible = _state_handler == &Mp3Context::handlePlaying && _gui_enabled && _visualizer_screen_enabled;
  const bool led_output = _neo_enabled && _is_playing && _audio.isRunning();
  if (_neo_output_active && !led_output)
    _visualizer.clearNeoPixels();
  _neo_output_active = led_output;
  const bool spectrum_output = spectrum_visible || led_output;
  const bool spectrum_active = spectrum_output && _is_playing && _audio.isRunning();
  _audio.setSpectrumEnabled(spectrum_active);
  if (spectrum_output && millis() - _spectrum_update_time >= 25)
  {
    _spectrum_update_time = millis();
    uint8_t bands[16]{};
    if (spectrum_active)
      _audio.getSpectrum(bands, 0.4f, _visualizer_high, _visualizer_low, _visualizer_mid);
    _visualizer.update(bands);
    if (spectrum_visible)
      _visualizer.draw();
    if (led_output)
      _visualizer.drawNeoPixels();
  }

  if (_state_handler != &Mp3Context::handlePlaying)
    return;

  if (_stop_timer_enabled && now - _stop_timer_display_time >= UPD_TRACK_INF_INTERVAL)
  {
    char text[16];
    snprintf(text, sizeof(text), MP3_STOP_TIMER_FORMAT, static_cast<unsigned long>((_stop_timer_remaining + MINUTE_MS - 1) / MINUTE_MS));
    _stop_timer_lbl->setText(text);
    _stop_timer_display_time = now;
  }

  if (!_audio.isRunning())
  {
    if (_is_playing && !playNext())
    {
      if (_try_next_counter == 3)
        setStopState();
      else
        ++_try_next_counter;
    }
    return;
  }

  if (_is_radio_mode)
  {
    if (_audio.hasNewStreamTitle())
    {
      _audio.resetStreamTitleState();
      _stream_title_lbl->setText(_audio.getStreamTitle());
    }
    return;
  }

  if (_cover_img && !_cover_pixels)
  {
    _cover_pixels = _audio.takeCircleCover(COVER_RADIUS);
    if (_cover_pixels)
    {
      _cover_img->setSrc(_cover_pixels);
      _cover_img->setVisibility(IWidget::VISIBLE);
    }
  }

  if (!_is_new_track)
  {
    if (millis() - _upd_msg_time > UPD_TRACK_INF_INTERVAL)
    {
      updateTrackTime();
      _upd_msg_time = millis();
    }
    return;
  }

  if (!updateTrackDuration())
    return;

  if (_resume_time > 0)
  {
    if (_resume_time < _audio.getAudioFileDuration() &&
        !_audio.setAudioPlayPosition(min(_resume_time, static_cast<uint32_t>(UINT16_MAX))))
      showToast(MP3_RESUME_UNAVAILABLE);
    _resume_time = 0;
  }

  _is_new_track = false;
}

bool Mp3Context::handleSeekInput()
{
  _input.setHoldLockTime(0);
  const bool right_held = _input.isHolded(BtnID::BTN_RIGHT);
  const bool left_held = _input.isHolded(BtnID::BTN_LEFT);
  _input.setHoldLockTime(HOLD_LOCK_TIME_MS);

  const int8_t direction = right_held ? 1 : left_held ? -1 :
                                                        0;
  if (direction != _seek_direction)
  {
    const int8_t previous_direction = _seek_direction;
    const bool short_press = previous_direction && !_seek_long;
    _seek_direction = direction;
    _seek_count = 0;
    _seek_long = false;
    _seek_time = millis();
    if (short_press && !direction)
    {
      resetStopTimer();
      if (previous_direction < 0)
        playPrev();
      else
        playNext();
      return true;
    }
  }
  else if (direction && millis() - _seek_time >= (_seek_long ? PRESS_DURATION_TIME_MS + PRESS_LOCK_TIME_MS : PRESS_DURATION_TIME_MS))
  {
    _seek_time = millis();
    _seek_long = true;
    seek(direction);
    return true;
  }
  return false;
}

void Mp3Context::seek(int8_t direction)
{
  if (_state_handler != &Mp3Context::handlePlaying)
    return;

  const int offset = _seek_count < 3 ? 10 : _seek_count < 6 ? 20 :
                                                              30;
  if (!_audio.setTimeOffset(direction * offset))
  {
    showToast(MP3_SEEK_UNAVAILABLE);
    return;
  }

  if (_seek_count < 6)
    ++_seek_count;
}

bool Mp3Context::playNext()
{
  if (_tracks.empty() || _track_pos >= _tracks.size() - 1)
    return false;

  _track_name = _tracks[_track_pos + 1].getName();

  if (!playTrack(false))
    return false;

  ++_track_pos;
  return true;
}

bool Mp3Context::playPrev()
{
  if (_track_pos == 0 || _track_pos >= _tracks.size())
    return false;

  _track_name = _tracks[_track_pos - 1].getName();

  if (!playTrack(false))
    return false;

  --_track_pos;
  return true;
}

//-------------------------------------------------------------------------------------------

bool Mp3Context::playTrack(bool contn)
{
  if (contn)
  {
    if ((_playlist_name.isEmpty() || _track_name.isEmpty()))
      return false;
    _resume_time = _track_time;
  }
  else
  {
    _track_time = 0;
    _resume_time = 0;
  }

  bool result{false};

  clearCover();
  String track_path = getTrackPath(_playlist_name.c_str(), _track_name.c_str());
  const bool radio_mode = _track_name.endsWith(STR_FM_EXT);
  updateCpuFrequency(radio_mode);
  if (radio_mode)
  {
    _resume_time = 0;
    _track_time = 0;
    String station_link = _fs.readFileToStr(track_path);
    station_link.trim();
    result = _audio.connecttohost(station_link.c_str());
  }
  else
  {
    result = _audio.connecttoFS(track_path.c_str(), _cover_enabled && COVER_RADIUS > 0);
  }

  if (!result)
  {
    // TODO: Узгодити автоматичний перехід із помилкою відкриття: setStopState скидає стан до повторної спроби.
    if (_state_handler == &Mp3Context::handlePlaying)
      setStopState();
    updateCpuFrequency(false);

    showToast(STR_FAIL);
    return false;
  }

  _is_radio_mode = radio_mode;
  _is_new_track = true;
  _is_playing = true;
  _stop_timer_tick = millis();
  _try_next_counter = 0;
  showPlaying();
  return true;
}

void Mp3Context::volumeUp()
{
  if (_volume <= _audio.maxVolume() - 2)
  {
    if (_volume < 10)
      _volume += 1;
    else
      _volume += 2;

    _audio.setVolume(_volume);
  }

  _volume_lbl->setText(String(_volume));
}

void Mp3Context::volumeDown()
{
  if (_volume > 1)
  {
    if (_volume > 10)
      _volume -= 2;
    else
      _volume -= 1;

    _audio.setVolume(_volume);
  }

  _volume_lbl->setText(String(_volume));
}

void Mp3Context::setStopState()
{
  clearCover();
  _audio.stopSong();

  _is_playing = false;
  resetStopTimer();
  _track_pos = 0;
  _track_name = emptyString;

  if (_state_handler != &Mp3Context::handlePlaying)
  {
    updateCpuFrequency(false);
    return;
  }

  _display.fillRect(_play_btn->getXPos(), _play_btn->getYPos(), CONTROL_ICON_SIZE, CONTROL_ICON_SIZE, COLOR_MAIN_BACK);
  _play_btn->setSrc(PLAY_IMG);
  _track_name_lbl->setText(STR_STOPPED);
  if (!_is_radio_mode)
  {
    _cur_track_time_lbl->setText(STR_ZERO_TRACK_TIME);
    _gen_track_time_lbl->setText(STR_ZERO_TRACK_TIME);
    _progress->reset();
  }
  else
  {
    _stream_title_lbl->setText(emptyString);
  }

  updateCpuFrequency(false);
}

void Mp3Context::setTimeLabel(Label& label, uint32_t seconds)
{
  char text[16];
  snprintf(text, sizeof(text), TRACK_TIME_FORMAT, static_cast<unsigned long>(seconds / 60),
           static_cast<unsigned long>(seconds % 60));
  label.setText(text);
}

bool Mp3Context::updateTrackDuration()
{
  const uint32_t duration = _audio.getAudioFileDuration();

  if (duration == 0)
    return false;

  setTimeLabel(*_gen_track_time_lbl, duration);

  _progress->setProgress(0);
  _progress->setMax(duration);

  return true;
}

void Mp3Context::updateTrackTime()
{
  _track_time = _audio.getAudioCurrentTime();
  setTimeLabel(*_cur_track_time_lbl, _track_time);

  _progress->setProgress(_track_time);
}

void Mp3Context::indexPlaylists()
{
  if (_explorer.setRoot(storageRoot()) != FileExplorer::OK)
    showToast(STR_FAIL);
}

void Mp3Context::indexTracks()
{
  if (_playlist_name.isEmpty())
    return;

  if (!_fs.indexFilesByExt(_playlist_name.c_str(), {STR_MP3_EXT, STR_FLAC_EXT, STR_AAC_EXT, STR_FM_EXT}, _tracks))
    showToast(STR_FAIL);
}

String Mp3Context::getTrackPath(const char* dirname, const char* track_name) const
{
  String track_path = dirname;
  if (track_path != STR_ROOT)
    track_path += STR_ROOT;
  track_path += track_name;
  return track_path;
}

void Mp3Context::handleNextItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id)
{
  if (!cur_id)
    return;

  makeMenuTracksItems(items, cur_id, size);
}

void Mp3Context::onNextItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id, void* arg)
{
  Mp3Context* self = static_cast<Mp3Context*>(arg);
  self->handleNextItemsLoad(items, size, cur_id);
}

void Mp3Context::handlePrevItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id)
{
  if (!cur_id)
    return;

  uint16_t item_pos = cur_id - 1;

  if (!item_pos)
    return;

  if (cur_id > size)
  {
    item_pos = cur_id - size - 1;
  }
  else
  {
    item_pos = 0;
    _scrollbar->setValue(cur_id);
  }

  makeMenuTracksItems(items, item_pos, size);
}

void Mp3Context::onPrevItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id, void* arg)
{
  Mp3Context* self = static_cast<Mp3Context*>(arg);
  self->handlePrevItemsLoad(items, size, cur_id);
}

void Mp3Context::changeBackLight()
{
  if (_is_locked)
  {
    _display.enableBackLight();
    _gui_enabled = true;
    _is_woken_up = true;

    _input.enableBtn(BtnID::BTN_BACK);
    _input.enableBtn(BtnID::BTN_LEFT);
    _input.enableBtn(BtnID::BTN_RIGHT);
    _input.enableBtn(BtnID::BTN_R_UP);
    _input.enableBtn(BtnID::BTN_R_DOWN);

    showPlaying(true);
  }
  else
  {
    _display.disableBackLight();

    _gui_enabled = false;
    _input.disableBtn(BtnID::BTN_BACK);
    _input.disableBtn(BtnID::BTN_LEFT);
    _input.disableBtn(BtnID::BTN_RIGHT);
    _input.disableBtn(BtnID::BTN_R_UP);
    _input.disableBtn(BtnID::BTN_R_DOWN);
  }

  _is_locked = !_is_locked;
  updateCpuFrequency(_is_radio_mode && !_track_name.isEmpty());
}
