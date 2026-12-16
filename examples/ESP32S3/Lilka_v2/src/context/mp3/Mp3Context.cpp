#include "Mp3Context.h"

#include "../WidgetCreator.h"
#include "./res/clock.h"
#include "./res/forward.h"
#include "./res/pause.h"
#include "./res/play.h"
#include "./res/rewind.h"
#include "./res/speaker.h"
#include "context/menu/MenuContext.h"
#include "widget/menu/item/ToggleItem.h"

static constexpr BaseType_t AUDIO_TASK_CORE = 0;

#define UPD_TRACK_INF_INTERVAL 1000UL
#define UPD_TIME_INTERVAL 10000UL

#define PLAYLIST_ITEMS_NUM 5
#define TRACKS_ITEMS_NUM 5

static const char STR_PLAYLIST_PREF[] = "playlist";
static const char STR_TRACK_NAME_PREF[] = "trackname";
static const char STR_VOLUME_PREF[] = "volume";
static const char STR_TRACK_POS_PREF[] = "trackpos";
static const char STR_TRACK_TIME_PREF[] = "tracktime";
static const char STR_EQ_ENABLED_PREF[] = "eqenabled";
static const char STR_EQ_GAINS_PREF[] = "eqgains";
static const char STR_VISUALIZER_PREF[] = "visualizer";
static const char STR_NEOPIXEL_PREF[] = "neopixel";
static constexpr int16_t NEOPIXEL_PINS[] = {48, 47, 21, 14, 13, 12};

static const char ROOT_PATH[] = "/";
static const char AUDIO_MP3_EXT[] = ".mp3";
static const char AUDIO_FLAC_EXT[] = ".flac";
static const char AUDIO_AAC_EXT[] = ".aac";
static const char AUDIO_RADIO_EXT[] = ".fm";
static const char STR_ZERO_TRACK_TIME[] = "000:00";
static const char STR_STOPPED[] = "Зупинено";

bool Mp3Context::loop()
{
  return true;
}

void Mp3Context::updateCpuFrequency(bool radio_mode)
{
  setCpuFrequency(radio_mode || _visualizer_enabled ? FREQ_MAX : FREQ_BALANCED);
}

void Mp3Context::savePref()
{
  bool saved = SettingsManager::set(STR_VOLUME_PREF, String(_volume));
  saved = SettingsManager::set(STR_TRACK_POS_PREF, String(_track_pos)) && saved;
  saved = SettingsManager::set(STR_TRACK_TIME_PREF, String(_track_time)) && saved;
  saved = SettingsManager::set(STR_PLAYLIST_PREF, _playlist_name) && saved;
  saved = SettingsManager::set(STR_TRACK_NAME_PREF, _track_name) && saved;
  if (!saved)
    showToast("Не вдалося зберегти позицію");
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
    _player_state_loaded = true;
  }

  _audio.setVolume(_volume);
  _audio.forceMono(SettingsManager::get(STR_PREF_MONO_AUDIO).equals("1"));

  int low = 0, mid = 0, high = 0;
  const String gains = SettingsManager::get(STR_EQ_GAINS_PREF);
  if (sscanf(gains.c_str(), "%d,%d,%d", &low, &mid, &high) != 3 ||
      low < -12 || low > 12 || mid < -12 || mid > 12 || high < -12 || high > 12)
    low = mid = high = 0;
  _eq_gains[0] = low;
  _eq_gains[1] = mid;
  _eq_gains[2] = high;
  _audio.setEqualizer(low, mid, high);
  _audio.setEqualizerEnabled(SettingsManager::get(STR_EQ_ENABLED_PREF).equals("1"));

  int enabled = 1, sensitivity = 3, release = 180, sharpness = 190;
  int visualizer_high = 3, visualizer_low = 1, visualizer_mid = 1;
  const String settings = SettingsManager::get(STR_VISUALIZER_PREF);
  if (sscanf(settings.c_str(), "%d,%d,%d,%d,%d,%d,%d", &enabled, &sensitivity, &release,
             &sharpness, &visualizer_high, &visualizer_low, &visualizer_mid) < 4 ||
      enabled < 0 || enabled > 1 || sensitivity < 1 || sensitivity > 10 ||
      release < 5 || release > 255 || sharpness < 5 || sharpness > 255 ||
      visualizer_high < 1 || visualizer_high > 10 || visualizer_low < 1 || visualizer_low > 10 ||
      visualizer_mid < 1 || visualizer_mid > 10)
  {
    enabled = 1;
    sensitivity = 3;
    release = 180;
    sharpness = 190;
    visualizer_high = 3;
    visualizer_low = visualizer_mid = 1;
  }
  _visualizer_enabled = enabled;
  _visualizer_sensitivity = sensitivity;
  _visualizer_release = release;
  _visualizer_sharpness = sharpness;
  _visualizer_high = visualizer_high;
  _visualizer_low = visualizer_low;
  _visualizer_mid = visualizer_mid;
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
  _settings_menu->setItemHeight((_settings_menu->getHeight() - 2) / 3);

  const char* labels[] = {"Монозвук", "Увімкнути еквалайзер"};
  const char* keys[] = {STR_PREF_MONO_AUDIO, STR_EQ_ENABLED_PREF};
  for (uint8_t i = 0; i < 2; i++)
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
    item->setLabel(WidgetCreator::getItemLabel(labels[i], font_10x20));
    item->getToggle()->setWidth(40);
    item->getToggle()->setHeight(22);
    item->getToggle()->setCornerRadius(7);
    item->setOn(SettingsManager::get(keys[i]).equals("1"));
  }

  MenuItem* equalizer = WidgetCreator::getMenuItem(ID_SETTINGS_EQ);
  equalizer->setLabel(WidgetCreator::getItemLabel("Налаштування еквалайзера", font_10x20));
  _settings_menu->addItem(equalizer);
  MenuItem* visualizer = WidgetCreator::getMenuItem(ID_SETTINGS_VISUALIZER);
  visualizer->setLabel(WidgetCreator::getItemLabel("Візуалізатор", font_10x20));
  _settings_menu->addItem(visualizer);
  MenuItem* neopixel = WidgetCreator::getMenuItem(ID_SETTINGS_NEOPIXEL);
  neopixel->setLabel(WidgetCreator::getItemLabel("NeoPixel", font_10x20));
  _settings_menu->addItem(neopixel);
  addSettingsScrollbar(layout);
  _mode = MODE_SETTINGS;
  setLayout(layout);
}

void Mp3Context::showVisualizerSettings()
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  _settings_menu = new FixedMenu(ID_F_MENU);
  layout->addWidget(_settings_menu);
  _settings_menu->setBackColor(COLOR_MENU_ITEM);
  _settings_menu->setWidth(UI_WIDTH - SCROLLBAR_WIDTH - 2);
  _settings_menu->setHeight(UI_HEIGHT - DISPLAY_CUTOUT * 2);
  _settings_menu->setPos(0, DISPLAY_CUTOUT);
  _settings_menu->setItemHeight((_settings_menu->getHeight() - 2) / 3);

  _visualizer_toggle = new ToggleItem(ID_VISUALIZER_SCREEN);
  _visualizer_toggle->setBackColor(COLOR_MENU_ITEM);
  _visualizer_toggle->getToggle()->setLeverColor(THEME_TOGGLE_LEVER);
  _visualizer_toggle->getToggle()->setOnColor(THEME_TOGGLE_ON);
  _visualizer_toggle->getToggle()->setOffColor(THEME_TOGGLE_OFF);
  _settings_menu->addItem(_visualizer_toggle);
  _visualizer_toggle->setFocusBorderColor(THEME_FOCUS_BORDER);
  _visualizer_toggle->setFocusBackColor(COLOR_FOCUS_BACK);
  _visualizer_toggle->setChangingBorder(true);
  _visualizer_toggle->setChangingBack(true);
  _visualizer_toggle->setLabel(WidgetCreator::getItemLabel("Екран", font_10x20));
  _visualizer_toggle->getToggle()->setWidth(40);
  _visualizer_toggle->getToggle()->setHeight(22);
  _visualizer_toggle->getToggle()->setCornerRadius(7);
  _visualizer_toggle->setOn(_visualizer_enabled);

  const char* labels[] = {"Чутливість", "Спадання", "Різкість", "Високі", "Низькі", "Середні"};
  const uint8_t values[] = {_visualizer_sensitivity, _visualizer_release, _visualizer_sharpness,
                            _visualizer_high, _visualizer_low, _visualizer_mid};
  for (uint8_t i = 0; i < 6; ++i)
  {
    SpinItem* item = new SpinItem(ID_VISUALIZER_SENSITIVITY + i);
    item->setBackColor(COLOR_MENU_ITEM);
    _visualizer_items[i] = item;
    _settings_menu->addItem(item);
    item->setFocusBorderColor(THEME_FOCUS_BORDER);
    item->setFocusBackColor(COLOR_FOCUS_BACK);
    item->setChangingBorder(true);
    item->setChangingBack(true);
    item->setLabel(WidgetCreator::getItemLabel(labels[i], font_10x20));
    item->getSpin()->setFont(font_10x20);
    item->getSpin()->setWidth(50);
    item->getSpin()->setBackColor(COLOR_MENU_ITEM);
    item->getSpin()->setTextColor(THEME_TEXT);
    const bool gain_setting = i == 0 || i >= 3;
    item->getSpin()->setStep(gain_setting ? 1.0f : 5.0f);
    item->setMin(gain_setting ? 1.0f : 5.0f);
    item->setMax(gain_setting ? 10.0f : 255.0f);
    item->setValue(values[i]);
  }
  _visualizer_editing = false;
  addSettingsScrollbar(layout);
  _mode = MODE_VISUALIZER;
  setLayout(layout);
  showToast("Утримуйте OK для збереження");
}

void Mp3Context::saveVisualizerSettings()
{
  const int enabled = _visualizer_toggle->isOn();
  const int sensitivity = _visualizer_items[0]->getValue();
  const int release = _visualizer_items[1]->getValue();
  const int sharpness = _visualizer_items[2]->getValue();
  const int high = _visualizer_items[3]->getValue();
  const int low = _visualizer_items[4]->getValue();
  const int mid = _visualizer_items[5]->getValue();
  char value[32];
  snprintf(value, sizeof(value), "%d,%d,%d,%d,%d,%d,%d", enabled, sensitivity, release, sharpness, high, low, mid);
  if (!SettingsManager::set(STR_VISUALIZER_PREF, value))
  {
    showToast(STR_FAIL);
    return;
  }
  _visualizer_enabled = enabled;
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

bool Mp3Context::applyNeoPixelSettings(const int8_t* bands, uint16_t length, bool enabled)
{
  for (uint8_t i = 0; i < 16; ++i)
    _visualizer.clearNeoPixelOutput(i);

  if (!enabled)
    return true;

  for (uint8_t i = 0; i < 6; ++i)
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

  int8_t bands[6];
  for (uint8_t i = 0; i < 6; ++i)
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
  for (uint8_t i = 0; i < 6; ++i)
    _neo_bands[i] = bands[i];
  _neo_length = values[1];
  _neo_enabled = values[0] != 0;
  _neo_brightness = brightness;
  _visualizer.setNeoPixelBrightness(_neo_brightness);
}

void Mp3Context::showNeoPixelSettings()
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  _settings_menu = new FixedMenu(ID_F_MENU);
  layout->addWidget(_settings_menu);
  _settings_menu->setBackColor(COLOR_MENU_ITEM);
  _settings_menu->setWidth(UI_WIDTH - SCROLLBAR_WIDTH - 2);
  _settings_menu->setHeight(UI_HEIGHT - DISPLAY_CUTOUT * 2);
  _settings_menu->setPos(0, DISPLAY_CUTOUT);
  _settings_menu->setItemHeight((_settings_menu->getHeight() - 2) / 3);

  _neo_toggle = new ToggleItem(ID_NEOPIXEL_ENABLED);
  _neo_toggle->setBackColor(COLOR_MENU_ITEM);
  _neo_toggle->getToggle()->setLeverColor(THEME_TOGGLE_LEVER);
  _neo_toggle->getToggle()->setOnColor(THEME_TOGGLE_ON);
  _neo_toggle->getToggle()->setOffColor(THEME_TOGGLE_OFF);
  _settings_menu->addItem(_neo_toggle);
  _neo_toggle->setFocusBorderColor(THEME_FOCUS_BORDER);
  _neo_toggle->setFocusBackColor(COLOR_FOCUS_BACK);
  _neo_toggle->setChangingBorder(true);
  _neo_toggle->setChangingBack(true);
  _neo_toggle->setLabel(WidgetCreator::getItemLabel("Увімкнути", font_10x20));
  _neo_toggle->getToggle()->setWidth(40);
  _neo_toggle->getToggle()->setHeight(22);
  _neo_toggle->getToggle()->setCornerRadius(7);
  _neo_toggle->setOn(_neo_enabled);

  for (uint8_t i = 0; i < 8; ++i)
  {
    const uint16_t id = i == 0 ? ID_NEOPIXEL_LENGTH : i == 7 ? ID_NEOPIXEL_BRIGHTNESS : ID_NEOPIXEL_BAND_FIRST + i - 1;
    SpinItem* item = new SpinItem(id);
    item->setBackColor(COLOR_MENU_ITEM);
    _neo_items[i] = item;
    _settings_menu->addItem(item);
    item->setFocusBorderColor(THEME_FOCUS_BORDER);
    item->setFocusBackColor(COLOR_FOCUS_BACK);
    item->setChangingBorder(true);
    item->setChangingBack(true);
    const String label = i == 0 ? String("Довжина") : i == 7 ? String("Яскравість LED") : String("GPIO ") + String(NEOPIXEL_PINS[i - 1]);
    item->setLabel(WidgetCreator::getItemLabel(label, font_10x20));
    item->getSpin()->setFont(font_10x20);
    item->getSpin()->setWidth(50);
    item->getSpin()->setBackColor(COLOR_MENU_ITEM);
    item->getSpin()->setTextColor(THEME_TEXT);
    item->getSpin()->setStep(1.0f);
    item->setMin(i == 0 ? 1.0f : 0.0f);
    item->setMax(i == 0 ? 256.0f : i == 7 ? 255.0f : 16.0f);
    item->setValue(i == 0 ? _neo_length : i == 7 ? _neo_brightness : _neo_bands[i - 1] + 1);
  }
  _neo_editing = false;
  addSettingsScrollbar(layout);
  _mode = MODE_NEOPIXEL;
  setLayout(layout);
  showToast("0 - вимкнено; утримуйте OK");
}

void Mp3Context::saveNeoPixelSettings()
{
  const bool enabled = _neo_toggle->isOn();
  const uint16_t length = _neo_items[0]->getValue();
  const uint8_t brightness = _neo_items[7]->getValue();
  int8_t bands[6];
  for (uint8_t i = 0; i < 6; ++i)
    bands[i] = _neo_items[i + 1]->getValue() - 1;

  char value[64];
  int written = snprintf(value, sizeof(value), "%d,%u", enabled ? 1 : 0, static_cast<unsigned>(length));
  for (uint8_t i = 0; i < 6; ++i)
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
  for (uint8_t i = 0; i < 6; ++i)
    _neo_bands[i] = bands[i];
  _neo_length = length;
  _neo_enabled = enabled;
  _neo_brightness = brightness;
  _visualizer.setNeoPixelBrightness(_neo_brightness);
  _neo_output_active = false;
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

  const char* labels[] = {"Низькі, дБ", "Середні, дБ", "Високі, дБ"};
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
    item->setLabel(WidgetCreator::getItemLabel(labels[i], font_10x20));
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
  _mode = MODE_EQUALIZER;
  setLayout(layout);
  showToast("Утримуйте OK для збереження");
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
  snprintf(value, sizeof(value), "%d,%d,%d", low, mid, high);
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
{
  setCpuFrequency(FREQ_BALANCED);

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  if (!_fs.isMounted())
  {
    showSDErrTmpl();
    return;
  }

  if (!_audio.begin(AUDIO_TASK_CORE))
  {
    showSDErrTmpl();
    _msg_lbl->setText("Помилка аудіо");
    return;
  }
  _audio.setVolumeSteps(30);
  _visualizer.setEffect(SpectrumVisualizer::BARS);
  _visualizer.setColors(COLOR_MAIN_BACK, THEME_SPECTRUM_START, THEME_SPECTRUM_END);
  _visualizer.setResponse(255, 180, 190);
  _visualizer.setSensitivity(3.0f);
  _visualizer.setTransientMode(true);

  _explorer.setShowHidden(SettingsManager::get("show_hidden", "files") == "1");
  _explorer.setExtensions({AUDIO_MP3_EXT, AUDIO_FLAC_EXT, AUDIO_AAC_EXT, AUDIO_RADIO_EXT});
  indexPlaylists();
  showPlaylistsTmpl();
  fillPlaylists();
  if (!directory.isEmpty())
  {
    if (_explorer.open(directory) != FileExplorer::OK)
    {
      showToast("Плейлист не знайдено");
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
    showToast(track.isEmpty() ? "Аудіофайли не знайдено" : "Трек не знайдено");
  }
  else if (!_playlist_name.isEmpty() && _playlist_name != ROOT_PATH)
  {
    const FileExplorer::Result result = _explorer.open(_playlist_name);
    if (result == FileExplorer::OK)
    {
      showTracksTmpl();
      fillTracks(0);
    }
    else if (result != FileExplorer::NOT_FOUND)
    {
      showToast("Не вдалося відкрити каталог аудіо");
    }
  }
}

Mp3Context::~Mp3Context()
{

}

//-------------------------------------------------------------------------------------------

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
  _track_name_lbl->setText(_track_name);
  _track_name_lbl->setAlign(IWidget::ALIGN_CENTER);
  _track_name_lbl->setGravity(IWidget::GRAVITY_CENTER);
  _track_name_lbl->setBackColor(COLOR_MAIN_BACK);
  _track_name_lbl->setTextColor(THEME_TEXT_ACCENT);
  _track_name_lbl->setWidth(UI_WIDTH - DISPLAY_CUTOUT * 2);
  _track_name_lbl->setHeight(20);
  _track_name_lbl->setPos(DISPLAY_CUTOUT, 0);
  _track_name_lbl->setAutoscroll(true);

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
    if (refresh)
      _stream_title_lbl->setText(_audio.getStreamTitle());
  }
  //

  _play_btn = new Image(ID_PLAY_BTN);
  layout->addWidget(_play_btn);
  _play_btn->setWidth(32);
  _play_btn->setHeight(32);
  _play_btn->setSrc(_is_playing ? PAUSE_IMG : PLAY_IMG);
  _play_btn->setBackColor(COLOR_MAIN_BACK);
  _play_btn->setTransparent(true);
  _play_btn->setPos(getCenterX(_play_btn), getCenterY(_play_btn));

  Image* forward_img = new Image(ID_FORWARD_IMG);
  layout->addWidget(forward_img);
  forward_img->setWidth(24);
  forward_img->setHeight(24);
  forward_img->setSrc(FORWARD_IMG);
  forward_img->setBackColor(COLOR_MAIN_BACK);
  forward_img->setTransparent(true);
  forward_img->setPos(_play_btn->getXPos() + 32 * 2, _play_btn->getYPos() + 4);

  Image* rewind_img = new Image(ID_REWIND_IMG);
  layout->addWidget(rewind_img);
  rewind_img->setWidth(24);
  rewind_img->setHeight(24);
  rewind_img->setSrc(REWIND_IMG);
  rewind_img->setBackColor(COLOR_MAIN_BACK);
  rewind_img->setTransparent(true);
  rewind_img->setPos(_play_btn->getXPos() - 32 - 24, _play_btn->getYPos() + 4);

  //

  _volume_lbl = new Label(ID_VOLUME_LBL);
  layout->addWidget(_volume_lbl);
  _volume_lbl->setText(String(_volume));
  _volume_lbl->setAlign(IWidget::ALIGN_END);
  _volume_lbl->setGravity(IWidget::GRAVITY_CENTER);
  _volume_lbl->setHeight(15);
  _volume_lbl->setWidth(20);
  _volume_lbl->setBackColor(COLOR_MAIN_BACK);
  _volume_lbl->setTextColor(THEME_TEXT_ACCENT);

  uint16_t y_pos;
  if (!_is_radio_mode)
    y_pos = _progress->getYPos() - _volume_lbl->getHeight() - 5;
  else
    y_pos = UI_HEIGHT - _volume_lbl->getHeight() - 5;

  _volume_lbl->setPos(getCenterX(_volume_lbl) + _volume_lbl->getWidth() / 2, y_pos);

  Image* volume_img = new Image(ID_VOLUME_IMG);
  layout->addWidget(volume_img);
  volume_img->setWidth(16);
  volume_img->setHeight(16);
  volume_img->setSrc(SPEAKER_IMG);
  volume_img->setBackColor(COLOR_MAIN_BACK);
  volume_img->setTransparent(true);
  volume_img->setPos(getCenterX(volume_img) - volume_img->getWidth() / 2, _volume_lbl->getYPos());

  _mode = MODE_AUDIO_PLAY;

  setLayout(layout);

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

  _mode = MODE_TRACK_SEL;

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

void Mp3Context::fillPlaylists()
{
  fillTracks(0);
}

void Mp3Context::fillTracks(uint16_t track_pos)
{
  _tracks_list->delWidgets();
  size_t pl_sz = _explorer.getEntries().size();

  if (pl_sz > 0 && track_pos >= pl_sz)
    track_pos = pl_sz - 1;

  std::vector<MenuItem*> items;
  makeMenuTracksItems(items, track_pos, _tracks_list->getItemsPerPage());

  size_t items_size = items.size();

  for (size_t i = 0; i < items_size; ++i)
    _tracks_list->addItem(items[i]);

  _scrollbar->setMax(pl_sz);
  _scrollbar->setValue(track_pos);
}

void Mp3Context::makeMenuTracksItems(std::vector<MenuItem*>& items, uint16_t file_pos, uint8_t size)
{
  const std::vector<FileInfo>& entries = _explorer.getEntries();
  if (file_pos >= entries.size())
    return;

  uint16_t read_to = file_pos + size;

  if (read_to > entries.size())
    read_to = entries.size();

  items.clear();
  items.reserve(read_to - file_pos);

  for (uint16_t i = file_pos; i < read_to; ++i)
  {
    ++file_pos;

    MenuItem* item = WidgetCreator::getMenuItem(file_pos);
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

  _context_menu = new FixedMenu(ID_PL_MENU);
  getLayout()->addWidget(_context_menu);
  _context_menu->setBackColor(COLOR_MENU_ITEM);
  _context_menu->setBorderColor(THEME_CONTEXT_BORDER);
  _context_menu->setBorder(true);
  _context_menu->setItemHeight(20);
  _context_menu->setWidth(120);
  _context_menu->setHeight(44);
  _context_menu->setPos(UI_WIDTH - _context_menu->getWidth(), UI_HEIGHT - _context_menu->getHeight() - DISPLAY_CUTOUT);

  if (!_playlist_name.isEmpty() && !_track_name.isEmpty() &&
      _fs.fileExistSilently(getTrackPath(_playlist_name.c_str(), _track_name.c_str()).c_str()))
  {
    MenuItem* item = WidgetCreator::getMenuItem(ID_CONT_ITEM);
    item->setLabel(WidgetCreator::getItemLabel(STR_CONTINUE, font_9x15));
    _context_menu->addItem(item);
  }
  MenuItem* settings_item = WidgetCreator::getMenuItem(ID_SETTINGS_ITEM);
  settings_item->setLabel(WidgetCreator::getItemLabel("Налаштування", font_9x15));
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
  _mode = MODE_PLST_MENU;
}

void Mp3Context::hidePlMenu()
{
  getLayout()->delWidgetByID(ID_PL_MENU);
  _mode = MODE_TRACK_SEL;
  _tracks_list->enable();
}

void Mp3Context::showSDErrTmpl()
{
  IWidgetContainer* layout = WidgetCreator::getEmptyLayout();

  _msg_lbl = WidgetCreator::getStatusMsgLable(ID_MSG_LBL, STR_SD_ERR);
  layout->addWidget(_msg_lbl);

  _mode = MODE_SD_UNCONN;
  setLayout(layout);
}

void Mp3Context::updateTrackPos()
{
  if (_tracks.empty())
    _track_pos = 0;
  else if (_track_pos >= _tracks.size())
    _track_pos = _tracks.size() - 1;
}

//-------------------------------------------------------------------------------------------

void Mp3Context::update()
{
  if (_mode == MODE_SD_UNCONN)
  {
    if (_input.isReleased(BtnID::BTN_BACK))
      openContext(new MenuContext());

    return;
  }

  const bool seek_handled = _mode == MODE_AUDIO_PLAY && handleSeekInput();
  if (_mode != MODE_AUDIO_PLAY)
    _seek_direction = 0;

  if (!seek_handled)
  {
    if (_mode != MODE_AUDIO_PLAY && _input.isPressed(BtnID::BTN_RIGHT))
      rightPressed();
    else if (_mode != MODE_AUDIO_PLAY && _input.isPressed(BtnID::BTN_LEFT))
      leftPressed();
    else if (_input.isHolded(BtnID::BTN_UP))
      up();
    else if (_input.isHolded(BtnID::BTN_DOWN))
      down();
    else if (_input.isReleased(BtnID::BTN_OK))
      ok();
    else if (_input.isPressed(BtnID::BTN_OK))
      okPressed();
    else if (_input.isReleased(BtnID::BTN_BACK))
      back();
    else if (_input.isPressed(BtnID::BTN_BACK))
      backPressed();
  }

  const bool spectrum_visible = _mode == MODE_AUDIO_PLAY && _gui_enabled && _visualizer_enabled;
  const bool neo_output = _neo_enabled && _is_playing && _audio.isRunning();
  if (_neo_output_active && !neo_output)
    _visualizer.clearNeoPixels();
  _neo_output_active = neo_output;
  const bool spectrum_output = spectrum_visible || neo_output;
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
    if (neo_output)
      _visualizer.drawNeoPixels();
  }

  if (_mode == MODE_AUDIO_PLAY)
  {
    if (_audio.isRunning())
    {
      if (!_is_radio_mode)
      {
        if (_is_new_track)
        {
          if (updateTrackDuration())
          {
            if (_resume_time > 0)
            {
              if (_resume_time < _audio.getAudioFileDuration() &&
                  !_audio.setAudioPlayPosition(min(_resume_time, static_cast<uint32_t>(UINT16_MAX))))
                showToast("Відновлення позиції недоступне");
              _resume_time = 0;
            }

            _track_name_lbl->setText(_track_name);
            _is_new_track = false;
          }
        }
        else if (millis() - _upd_msg_time > UPD_TRACK_INF_INTERVAL)
        {
          updateTrackTime();
          _upd_msg_time = millis();
        }
      }
      else if (_audio.hasNewStreamTitle())
      {
        _audio.resetStreamTitleState();
        _stream_title_lbl->setText(_audio.getStreamTitle());
      }
    }
    else if (_is_playing)
    {
      // Якщо трек скінчився самостійно
      if (playNext())
      {
        // Намагаємося перемкнути
        _is_new_track = true;
      }
      else if (_try_next_counter == 3)
      {
        // Якщо не вдалося змінити трек з 3х спроб, зупинити плеєр
        setStopState();
      }
      else
      {
        ++_try_next_counter;
      }
    }
  }
}

//-------------------------------------------------------------------------------------------

bool Mp3Context::handleSeekInput()
{
  _input.setHoldLockTime(0);
  const bool right_held = _input.isHolded(BtnID::BTN_RIGHT);
  const bool left_held = _input.isHolded(BtnID::BTN_LEFT);
  _input.setHoldLockTime(HOLD_LOCK_TIME_MS);

  const int8_t direction = right_held ? 1 : left_held ? -1 : 0;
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
      if (previous_direction < 0)
        left();
      else
        right();
      return true;
    }
  }
  else if (direction && millis() - _seek_time >=
      (_seek_long ? PRESS_DURATION_TIME_MS + PRESS_LOCK_TIME_MS : PRESS_DURATION_TIME_MS))
  {
    _seek_time = millis();
    _seek_long = true;
    seek(direction);
    return true;
  }
  return false;
}

void Mp3Context::leftPressed()
{
  seek(-1);
}

void Mp3Context::rightPressed()
{
  seek(1);
}

void Mp3Context::seek(int8_t direction)
{
  if (_mode != MODE_AUDIO_PLAY)
    return;

  const int offset = _seek_count < 3 ? 10 : _seek_count < 6 ? 20 : 30;
  if (!_audio.setTimeOffset(direction * offset))
  {
    showToast("Перемотування недоступне");
    return;
  }

  if (_seek_count < 6)
    ++_seek_count;
}

void Mp3Context::left()
{
  if (_mode == MODE_AUDIO_PLAY)
    playPrev();
}

void Mp3Context::right()
{
  if (_mode == MODE_AUDIO_PLAY)
    playNext();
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
  if (_tracks.empty() || _track_pos == 0)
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

  String track_path = getTrackPath(_playlist_name.c_str(), _track_name.c_str());

  const bool radio_mode = _track_name.endsWith(AUDIO_RADIO_EXT);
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
    result = _audio.connecttoFS(track_path.c_str());
  }

  if (!result)
  {
    setStopState();
    updateCpuFrequency(false);

    showToast(STR_FAIL);
    return false;
  }

  _is_radio_mode = radio_mode;
  _is_new_track = true;
  _is_playing = true;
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
  if (_mode != MODE_AUDIO_PLAY)
    return;

  _audio.stopSong();

  _is_playing = false;
  _track_pos = 0;
  _track_name = "";

  _play_btn->setSrc(PLAY_IMG);
  _track_name_lbl->setText(STR_STOPPED);
  if (!_is_radio_mode)
  {
    _cur_track_time_lbl->setText(STR_ZERO_TRACK_TIME);
    _gen_track_time_lbl->setText(STR_ZERO_TRACK_TIME);
    _progress->reset();
  }
  updateCpuFrequency(false);
}

bool Mp3Context::updateTrackDuration()
{
  uint32_t duration = _audio.getAudioFileDuration();

  if (duration == 0)
    return false;

  uint32_t minutes = floor((float)duration / 60);
  String track_time{""};

  if (minutes < 100)
    track_time += "0";

  if (minutes < 10)
    track_time += "0";

  track_time += minutes;

  track_time += ":";

  uint32_t sec = duration - minutes * 60;
  if (sec < 10)
    track_time += "0";

  track_time += sec;

  _gen_track_time_lbl->setText(track_time);

  _progress->setProgress(0);
  _progress->setMax(duration);

  return true;
}

void Mp3Context::updateTrackTime()
{
  _track_time = _audio.getAudioCurrentTime();
  uint32_t minutes = floor((float)_track_time / 60);
  String track_time_str;

  if (minutes < 100)
    track_time_str += "0";

  if (minutes < 10)
    track_time_str += "0";

  track_time_str += String(minutes);

  track_time_str += ":";

  uint32_t sec = _track_time - minutes * 60;

  if (sec < 10)
    track_time_str += "0";

  track_time_str += String(sec);

  _cur_track_time_lbl->setText(track_time_str);

  _progress->setProgress(_track_time);
}

void Mp3Context::up()
{
  if (_mode == MODE_PLST_SEL)
  {
    _playlists_list->focusUp();
    _scrollbar->scrollUp();
  }
  else if (_mode == MODE_TRACK_SEL)
  {
    _tracks_list->focusUp();
    _scrollbar->scrollUp();
  }
  else if (_mode == MODE_AUDIO_PLAY)
  {
    volumeUp();
  }
  else if (_mode == MODE_PLST_MENU)
  {
    _context_menu->focusUp();
  }
  else if (_mode == MODE_SETTINGS || _mode == MODE_EQUALIZER || _mode == MODE_VISUALIZER || _mode == MODE_NEOPIXEL)
  {
    if (_mode == MODE_EQUALIZER && _eq_editing)
    {
      SpinItem* item = _settings_menu->getCurrItem()->castTo<SpinItem>();
      if (item->getValue() < 12.0f)
        item->up();
      applyEqualizerPreview();
    }
    else if ((_mode == MODE_VISUALIZER && _visualizer_editing) || (_mode == MODE_NEOPIXEL && _neo_editing))
    {
      SpinItem* item = _settings_menu->getCurrItem()->castTo<SpinItem>();
      if (item->getValue() + item->getSpin()->getStep() <= item->getSpin()->getMax())
        item->up();
    }
    else
    {
      _settings_menu->focusUp();
      _scrollbar->setValue(_settings_menu->getCurrFocusPos());
    }
  }
}

void Mp3Context::down()
{
  if (_mode == MODE_PLST_SEL)
  {
    _playlists_list->focusDown();
    _scrollbar->scrollDown();
  }
  else if (_mode == MODE_TRACK_SEL)
  {
    _tracks_list->focusDown();
    _scrollbar->scrollDown();
  }
  else if (_mode == MODE_AUDIO_PLAY)
  {
    volumeDown();
  }
  else if (_mode == MODE_PLST_MENU)
  {
    _context_menu->focusDown();
  }
  else if (_mode == MODE_SETTINGS || _mode == MODE_EQUALIZER || _mode == MODE_VISUALIZER || _mode == MODE_NEOPIXEL)
  {
    if (_mode == MODE_EQUALIZER && _eq_editing)
    {
      SpinItem* item = _settings_menu->getCurrItem()->castTo<SpinItem>();
      if (item->getValue() > -12.0f)
        item->down();
      applyEqualizerPreview();
    }
    else if ((_mode == MODE_VISUALIZER && _visualizer_editing) || (_mode == MODE_NEOPIXEL && _neo_editing))
    {
      SpinItem* item = _settings_menu->getCurrItem()->castTo<SpinItem>();
      if (item->getValue() - item->getSpin()->getStep() >= item->getSpin()->getMin())
        item->down();
    }
    else
    {
      _settings_menu->focusDown();
      _scrollbar->setValue(_settings_menu->getCurrFocusPos());
    }
  }
}

void Mp3Context::ok()
{
  if (_mode == MODE_PLST_SEL)
  {
    uint16_t item_ID = _playlists_list->getCurrItemID();

    if (item_ID == ID_SETTINGS_ITEM)
    {
      _settings_from_playing = false;
      showSettingsTmpl();
    }
    else if (item_ID == ID_CONT_ITEM)
    {
      if (_explorer.open(_playlist_name) != FileExplorer::OK)
      {
        showToast("Плейлист не знайдено");
        return;
      }
      indexTracks();
      bool found = false;
      for (size_t i = 0; i < _tracks.size(); i++)
      {
        if (_track_name.equals(_tracks[i].getName()))
        {
          _track_pos = i;
          found = true;
          break;
        }
      }
      if (found)
      {
        showTracksTmpl();
        fillTracks(0);
        playTrack(true);
      }
      else
      {
        indexPlaylists();
        showPlaylistsTmpl();
        fillPlaylists();
        showToast("Збережений трек не знайдено");
      }
    }
    else
    {
      if (item_ID <= ID_CONT_ITEM || item_ID - ID_CONT_ITEM - 1 >= _playlists.size())
        return;

      const FileInfo& entry = _playlists[item_ID - ID_CONT_ITEM - 1];
      if (entry.isDir())
      {
        if (_explorer.openChild(entry.getName()) != FileExplorer::OK)
        {
          showToast(STR_FAIL);
          return;
        }
        showTracksTmpl();
        fillTracks(0);
      }
      else
      {
        _playlist_name = ROOT_PATH;
        _track_name = entry.getName();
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
  }
  else if (_mode == MODE_TRACK_SEL)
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
  else if (_mode == MODE_AUDIO_PLAY)
  {
    if (!_track_name.isEmpty())
    {
      if (!_is_radio_mode)
        _audio.pauseResume();
      else if (_is_playing)
        _audio.stopSong();
      else
        playTrack();

      if (_audio.isRunning())
      {
        _play_btn->setSrc(PAUSE_IMG);
        _is_playing = true;
      }
      else
      {
        _play_btn->setSrc(PLAY_IMG);
        _is_playing = false;
      }
    }
  }
  else if (_mode == MODE_PLST_MENU)
  {
    uint16_t id = _context_menu->getCurrItemID();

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
        showToast("Збережений трек не знайдено");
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
      showToast("Збережений трек не знайдено");
    }
    else if (id == ID_ITEM_DEL)
    {
      const String selected_name = _tracks_list->getCurrItemText();
      if (selected_name.isEmpty())
        return;

      if (_explorer.removeFile(selected_name))
      {
        if (_tracks_list->getCurrItemID() - 2 > -1)
          _track_pos = _tracks_list->getCurrItemID() - 2;
        else
          _track_pos = 0;

        hidePlMenu();
        if (_explorer.refresh() != FileExplorer::OK)
          showToast(STR_FAIL);
        fillTracks(_track_pos);
      }
      else
      {
        showToast(STR_FAIL);
      }
    }
  }
  else if (_mode == MODE_SETTINGS)
  {
    const uint16_t id = _settings_menu->getCurrItemID();
    if (id == ID_SETTINGS_EQ)
    {
      showEqualizerTmpl();
      return;
    }
    if (id == ID_SETTINGS_VISUALIZER)
    {
      showVisualizerSettings();
      return;
    }
    if (id == ID_SETTINGS_NEOPIXEL)
    {
      showNeoPixelSettings();
      return;
    }
    const char* keys[] = {STR_PREF_MONO_AUDIO, STR_EQ_ENABLED_PREF};
    ToggleItem* item = _settings_menu->getCurrItem()->castTo<ToggleItem>();
    const bool enabled = !item->isOn();
    if (SettingsManager::set(keys[id - ID_SETTINGS_MONO], enabled ? "1" : "0"))
    {
      item->setOn(enabled);
      loadPlayerSettings();
    }
    else
    {
      showToast(STR_FAIL);
    }
  }
  else if (_mode == MODE_EQUALIZER)
  {
    _eq_editing = !_eq_editing;
    SpinItem* item = _settings_menu->getCurrItem()->castTo<SpinItem>();
    item->getLabel()->setTextColor(_eq_editing ? THEME_TEXT_ACCENT : THEME_TEXT);
    item->getSpin()->setTextColor(_eq_editing ? THEME_TEXT_ACCENT : THEME_TEXT);
  }
  else if (_mode == MODE_VISUALIZER || _mode == MODE_NEOPIXEL)
  {
    const uint16_t id = _settings_menu->getCurrItemID();
    if (id == ID_VISUALIZER_SCREEN || id == ID_NEOPIXEL_ENABLED)
    {
      ToggleItem* item = _settings_menu->getCurrItem()->castTo<ToggleItem>();
      item->setOn(!item->isOn());
    }
    else
    {
      bool& editing = _mode == MODE_VISUALIZER ? _visualizer_editing : _neo_editing;
      editing = !editing;
      SpinItem* item = _settings_menu->getCurrItem()->castTo<SpinItem>();
      item->getLabel()->setTextColor(editing ? THEME_TEXT_ACCENT : THEME_TEXT);
      item->getSpin()->setTextColor(editing ? THEME_TEXT_ACCENT : THEME_TEXT);
    }
  }
}

void Mp3Context::indexPlaylists()
{
  if (_explorer.setRoot(ROOT_PATH) != FileExplorer::OK)
    showToast(STR_FAIL);
}

void Mp3Context::indexTracks()
{
  if (_playlist_name.isEmpty())
    return;

  if (!_fs.indexFilesByExt(_playlist_name.c_str(), {AUDIO_MP3_EXT, AUDIO_FLAC_EXT, AUDIO_AAC_EXT, AUDIO_RADIO_EXT}, _tracks))
    showToast(STR_FAIL);
}

String Mp3Context::getTrackPath(const char* dirname, const char* track_name) const
{
  String track_path = dirname;
  if (track_path != "/")
    track_path += "/";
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

void Mp3Context::okPressed()
{
  if (_mode == MODE_TRACK_SEL)
    showPlMenu();
  else if (_mode == MODE_EQUALIZER)
    saveEqualizer();
  else if (_mode == MODE_VISUALIZER)
    saveVisualizerSettings();
  else if (_mode == MODE_NEOPIXEL)
    saveNeoPixelSettings();
}

void Mp3Context::back()
{
  if (_mode == MODE_PLST_SEL)
  {
    openContext(new MenuContext());
  }
  else if (_mode == MODE_TRACK_SEL)
  {
    if (_explorer.getPath() == ROOT_PATH)
    {
      openContext(new MenuContext());
    }
    else if (_explorer.openParent() != FileExplorer::OK)
    {
      showToast(STR_FAIL);
    }
    else if (_explorer.getPath() == ROOT_PATH)
    {
      showPlaylistsTmpl();
      fillPlaylists();
    }
    else
    {
      fillTracks(0);
    }
  }
  else if (_mode == MODE_PLST_MENU)
  {
    hidePlMenu();
  }
  else if (_mode == MODE_AUDIO_PLAY)
  {
    _settings_from_playing = true;
    showSettingsTmpl();
  }
  else if (_mode == MODE_SETTINGS)
  {
    if (_settings_from_playing)
      showPlaying(true);
    else
    {
      showTracksTmpl();
      fillTracks(0);
    }
  }
  else if (_mode == MODE_EQUALIZER)
  {
    _audio.setEqualizer(_eq_gains[0], _eq_gains[1], _eq_gains[2]);
    showSettingsTmpl();
  }
  else if (_mode == MODE_VISUALIZER || _mode == MODE_NEOPIXEL)
  {
    showSettingsTmpl();
  }
}

void Mp3Context::backPressed()
{
  if (_mode == MODE_AUDIO_PLAY)
  {
    if (!_is_radio_mode)
      _track_time = _resume_time ? _resume_time : _audio.getAudioCurrentTime();
    else
      _track_time = 0;
    _audio.stopSong();
    _is_playing = false;
    _is_radio_mode = false;
    updateCpuFrequency(false);
    savePref();
    if (_explorer.open(_playlist_name) != FileExplorer::OK)
    {
      indexPlaylists();
      showPlaylistsTmpl();
      fillPlaylists();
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
}
