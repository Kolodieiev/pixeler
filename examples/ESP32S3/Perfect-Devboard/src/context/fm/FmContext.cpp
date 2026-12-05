#include "FmContext.h"

#include "../WidgetCreator.h"
#include "context/menu/MenuContext.h"
#include "manager/CoprocessorManager.h"
#include "manager/SettingsManager.h"
#include "widget/menu/item/MenuItem.h"

static constexpr uint32_t FM_MIN_KHZ = 87500u;
static constexpr uint32_t FM_MAX_KHZ = 108000u;
static constexpr uint32_t FM_STEP_KHZ = 100u;
static constexpr uint32_t FM_POLL_MS = 100u;
static constexpr uint32_t FM_TIMEOUT_MS = 15000u;
static constexpr uint32_t FM_MAX_STATIONS = 211u;
static constexpr uint32_t FM_STATIONS_MAGIC = 0x464D0001u;
static constexpr uint32_t FM_STATIONS_HEADER_SIZE = 4u;
static const char FM_SETTINGS_DIR[] = "fm";
static const char FM_FILE_A[] = "stations_a";
static const char FM_FILE_B[] = "stations_b";

FmContext::FmContext()
{
  setCpuFrequency(FREQ_MIN);
  const int brightness = SettingsManager::get(STR_PREF_BRIGHT).toInt();
  if (brightness > 0 && brightness <= 255)
    _brightness = static_cast<uint8_t>(brightness);

  loadStations();
  createLayout();
  if (!beginReceiver())
    _status_label->setText("Помилка приймача");
}

FmContext::~FmContext()
{
  if (_display_off)
  {
    toggleDisplay();
    if (_display_off)
    {
      _input.enableBtn(BtnID::BTN_BACK);
      _input.enableBtn(BtnID::BTN_LEFT);
      _input.enableBtn(BtnID::BTN_RIGHT);
      _display.setBrightness(_brightness);
    }
  }

  if (_operation == OP_SEARCH || _operation == OP_SCAN_SEARCH)
  {
    if (!_receiver.stopSearch())
      log_e("Не вдалося зупинити FM пошук");
  }

#if FM_USE_TEA5767
  if (_ready)
  {
    _settings.mute = true;
    _settings.standby = true;
    if (!_receiver.configure(_settings))
      log_e("Не вдалося перевести TEA5767 у режим очікування");
  }
#else
  if (_ready && !_receiver.setVolume(_volume, true))
    log_e("Не вдалося приглушити RDA5807M");
#endif
}

bool FmContext::loop()
{
  return true;
}

void FmContext::createLayout()
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);
  _showing_stations = false;

  Label* header = new Label(1);
  layout->addWidget(header);
  header->setText("FM  /  RADIO");
  header->setFont(font_10x20);
  header->setTextColor(COLOR_ORANGE);
  header->setBackColor(COLOR_NAV_PANEL_BACK);
  header->setAlign(IWidget::ALIGN_CENTER);
  header->setGravity(IWidget::GRAVITY_CENTER);
  header->setWidth(UI_WIDTH);
  header->setHeight(36);

  _frequency_label = new Label(2);
  layout->addWidget(_frequency_label);
  _frequency_label->setFont(font_inr24);
  _frequency_label->setTextColor(COLOR_WHITE);
  _frequency_label->setBackColor(COLOR_MAIN_BACK);
  _frequency_label->setAlign(IWidget::ALIGN_CENTER);
  _frequency_label->setGravity(IWidget::GRAVITY_CENTER);
  _frequency_label->setWidth(UI_WIDTH);
  _frequency_label->setHeight(55);
  _frequency_label->setPos(0, 48);
  updateFrequency();

  _status_label = new Label(3);
  layout->addWidget(_status_label);
  _status_label->setText(_ready ? (_operation == OP_IDLE ? "FM готовий" : "Налаштування...") : "Немає зв'язку");
  _status_label->setTextColor(COLOR_ORANGE);
  _status_label->setBackColor(COLOR_MAIN_BACK);
  _status_label->setAlign(IWidget::ALIGN_CENTER);
  _status_label->setGravity(IWidget::GRAVITY_CENTER);
  _status_label->setWidth(UI_WIDTH);
  _status_label->setHeight(22);
  _status_label->setPos(0, 106);

  _signal_label = new Label(4);
  layout->addWidget(_signal_label);
  _signal_label->setText("Сигнал: --");
  _signal_label->setTextColor(COLOR_WHITE);
  _signal_label->setBackColor(COLOR_MAIN_BACK);
  _signal_label->setAlign(IWidget::ALIGN_CENTER);
  _signal_label->setWidth(UI_WIDTH);
  _signal_label->setHeight(20);
  _signal_label->setPos(0, 132);

#if !FM_USE_TEA5767
  Label** labels[] = {&_station_label, &_title_label, &_artist_label, &_text_label};
  const char* initial[] = {"Очікування RDS", "", "", ""};
  for (uint8_t i = 0; i < 4; ++i)
  {
    *labels[i] = new Label(5u + i);
    layout->addWidget(*labels[i]);
    (*labels[i])->setWidth(UI_WIDTH - 20);
    (*labels[i])->setHeight(22);
    (*labels[i])->setPos(10, 158 + i * 24);
    (*labels[i])->setBackColor(COLOR_MAIN_BACK);
    (*labels[i])->setTextColor(i == 0 ? COLOR_ORANGE : COLOR_WHITE);
    (*labels[i])->setAlign(IWidget::ALIGN_CENTER);
    (*labels[i])->setAutoscroll(true);
    (*labels[i])->setText(initial[i]);
  }

  _volume_label = new Label(10);
  layout->addWidget(_volume_label);
  _volume_label->setWidth(UI_WIDTH);
  _volume_label->setHeight(20);
  _volume_label->setPos(0, UI_HEIGHT - 54);
  _volume_label->setBackColor(COLOR_MAIN_BACK);
  _volume_label->setTextColor(COLOR_ORANGE);
  _volume_label->setAlign(IWidget::ALIGN_CENTER);
  _volume_label->setText(String("Гучність: ") + _volume + "/15");
#endif

  Label* hint = new Label(11);
  layout->addWidget(hint);
  hint->setWidth(UI_WIDTH);
  hint->setHeight(30);
  hint->setPos(0, UI_HEIGHT - 30);
  hint->setBackColor(COLOR_NAV_PANEL_BACK);
  hint->setTextColor(COLOR_WHITE);
  hint->setAlign(IWidget::ALIGN_CENTER);
  hint->setGravity(IWidget::GRAVITY_CENTER);
  hint->setText("OK: станції    >: скан");
}

bool FmContext::beginReceiver()
{
#if FM_USE_TEA5767
  _ready = _receiver.begin(Tea5767::CLOCK_32768_HZ, _frequency_khz);
  _operation = OP_IDLE;
#else
  Rda5807m::Settings settings;
  settings.rds = true;
  settings.volume = _volume;
  _ready = _receiver.begin(Rda5807m::CLOCK_32768_HZ, settings, _frequency_khz);
  _operation = _ready ? OP_TUNE : OP_IDLE;
  _operation_start = millis();
#endif
  if (_ready && _operation == OP_IDLE)
    _status_label->setText("FM готовий");
  return _ready;
}

void FmContext::updateFrequency()
{
  char text[24];
  snprintf(text, sizeof(text), "%lu.%02lu MHz",
           static_cast<unsigned long>(_frequency_khz / 1000u),
           static_cast<unsigned long>((_frequency_khz % 1000u) / 10u));
  if (!_frequency_label->getText().equals(text))
    _frequency_label->setText(text);
}

bool FmContext::tune(uint32_t frequency_khz, Operation operation)
{
  if (!_ready || _operation != OP_IDLE)
    return false;

  if (!_receiver.tune(frequency_khz))
  {
    _ready = false;
    if (!_showing_stations)
      _status_label->setText("Помилка приймача");
    return false;
  }

  _frequency_khz = frequency_khz;
  _operation = operation;
  _operation_start = millis();
  if (!_showing_stations)
  {
    updateFrequency();
    _status_label->setText(_scan_active ? "Сканування..." : "Налаштування...");
#if !FM_USE_TEA5767
    _station_label->setText("Очікування RDS");
    _title_label->setText("");
    _artist_label->setText("");
    _text_label->setText("");
#endif
  }
  return true;
}

void FmContext::stepFrequency(bool upwards)
{
  const uint32_t frequency = upwards ? (_frequency_khz >= FM_MAX_KHZ ? FM_MIN_KHZ : _frequency_khz + FM_STEP_KHZ) : (_frequency_khz <= FM_MIN_KHZ ? FM_MAX_KHZ : _frequency_khz - FM_STEP_KHZ);
  if (!tune(frequency, OP_TUNE))
    showToast("Приймач зайнятий або помилка");
}

void FmContext::startSearch(bool upwards)
{
  if (!_ready || _operation != OP_IDLE)
    return;

#if FM_USE_TEA5767
  const bool started = _receiver.search(upwards, Tea5767::SEARCH_MID);
#else
  const bool started = _receiver.search(upwards, false);
#endif
  if (!started)
  {
    _ready = false;
    if (_scan_active)
      finishScan(false);
    else
      showToast("Помилка пошуку");
    return;
  }
  _operation = _scan_active ? OP_SCAN_SEARCH : OP_SEARCH;
  _operation_start = millis();
  if (!_showing_stations)
  {
    _status_label->setText(_scan_active ? "Сканування..." : "Пошук...");
#if !FM_USE_TEA5767
    _station_label->setText("Очікування RDS");
    _title_label->setText("");
    _artist_label->setText("");
    _text_label->setText("");
#endif
  }
}

void FmContext::startScan()
{
  if (!_ready || _operation != OP_IDLE)
  {
    showToast("Приймач зайнятий");
    return;
  }
  _scan_stations.clear();
  _scan_active = true;
  if (!tune(FM_MIN_KHZ, OP_SCAN_TUNE))
    finishScan(false);
}

void FmContext::finishScan(bool success)
{
  _scan_active = false;
  _operation = OP_IDLE;
  if (success)
  {
    _stations = _scan_stations;
    if (saveStations())
      showToast("Станції збережено");
    else
      showToast("Список не збережено на SD");
  }
  else
  {
    showToast("Сканування скасовано");
  }

  if (!_showing_stations)
    _status_label->setText(success ? "Сканування завершено" : "Сканування зупинено");
}

void FmContext::updateReceiver()
{
  if (!_ready || millis() - _last_poll < FM_POLL_MS)
    return;
  _last_poll = millis();

#if FM_USE_TEA5767
  Tea5767::Status status;
#else
  Rda5807m::Status status;
#endif
  if (!_receiver.readStatus(status))
  {
    if ((_operation == OP_SEARCH || _operation == OP_SCAN_SEARCH) && !_receiver.stopSearch())
      log_e("Не вдалося зупинити FM пошук після помилки читання");
    if (_scan_active)
      finishScan(false);
    _ready = false;
    if (!_showing_stations)
      _status_label->setText("Помилка I2C");
    return;
  }

#if FM_USE_TEA5767
  const bool complete = _operation == OP_TUNE || _operation == OP_SCAN_TUNE || status.ready;
  const bool failed = status.band_limit;
  const bool station_at_start = status.signal_level >= 5u;
#else
  const bool complete = status.complete;
  const bool failed = status.seek_failed;
  const bool station_at_start = status.station;
#endif
  if (_operation != OP_IDLE && complete)
  {
    const Operation completed = _operation;
    _operation = OP_IDLE;
    if (completed == OP_SEARCH || completed == OP_SCAN_SEARCH)
    {
#if FM_USE_TEA5767
      if (!_receiver.stopSearch())
      {
        if (_scan_active)
          finishScan(false);
        _ready = false;
        return;
      }
#endif
      const uint32_t frequency = ((status.frequency_khz + FM_STEP_KHZ / 2u) / FM_STEP_KHZ) * FM_STEP_KHZ;
      if (completed == OP_SCAN_SEARCH)
      {
        if (failed || frequency > FM_MAX_KHZ)
        {
          if (frequency >= FM_MIN_KHZ && frequency <= FM_MAX_KHZ)
          {
            _frequency_khz = frequency;
            if (!_showing_stations)
              updateFrequency();
          }
          finishScan(true);
          return;
        }
        if (frequency <= _frequency_khz)
        {
          finishScan(false);
          return;
        }
        _frequency_khz = frequency;
        if (_scan_stations.size() >= FM_MAX_STATIONS)
        {
          finishScan(false);
          return;
        }
        _scan_stations.push_back(frequency);
        if (!_showing_stations)
          updateFrequency();
        if (frequency >= FM_MAX_KHZ)
          finishScan(true);
        else
          startSearch(true);
        return;
      }
      if (frequency >= FM_MIN_KHZ && frequency <= FM_MAX_KHZ)
        _frequency_khz = frequency;
      if (!_showing_stations)
        _status_label->setText(failed ? "Станцію не знайдено" : "Станцію знайдено");
    }
    else if (completed == OP_SCAN_TUNE)
    {
      if (station_at_start)
        _scan_stations.push_back(FM_MIN_KHZ);
      startSearch(true);
      return;
    }
    else if (!_showing_stations)
    {
      _status_label->setText("FM готовий");
    }
  }
  else if (_operation != OP_IDLE && millis() - _operation_start > FM_TIMEOUT_MS)
  {
    if ((_operation == OP_SEARCH || _operation == OP_SCAN_SEARCH) && !_receiver.stopSearch())
      _ready = false;
#if !FM_USE_TEA5767
    if (_operation == OP_TUNE || _operation == OP_SCAN_TUNE)
      _ready = false;
#endif
    if (_scan_active)
      finishScan(false);
    else
      _operation = OP_IDLE;
    if (!_showing_stations)
      _status_label->setText("Тайм-аут приймача");
    return;
  }

  if (!_showing_stations)
  {
    updateFrequency();
    const String signal = String(status.stereo ? "STEREO  |  " : "MONO  |  ") + "Сигнал: " + status.signal_level;
    if (!_signal_label->getText().equals(signal))
      _signal_label->setText(signal);
  }

#if !FM_USE_TEA5767
  if (_operation == OP_IDLE && status.rds_ready)
    updateRds();
#endif
}

bool FmContext::readStations(const char* filename, std::vector<uint32_t>& stations, uint32_t& revision) const
{
  std::vector<uint32_t> data(FM_STATIONS_HEADER_SIZE + FM_MAX_STATIONS, 0u);
  if (!SettingsManager::load(data.data(), data.size() * sizeof(uint32_t), filename, FM_SETTINGS_DIR))
    return false;
  const uint32_t version = data[1];
  const uint32_t count = data[2];
  if (data[0] != FM_STATIONS_MAGIC || version == 0 || count > FM_MAX_STATIONS)
    return false;

  std::vector<uint32_t> parsed;
  parsed.reserve(count);
  uint32_t checksum = ((2166136261u ^ version) * 16777619u ^ count) * 16777619u;
  for (uint32_t i = 0; i < count; ++i)
  {
    const uint32_t frequency = data[FM_STATIONS_HEADER_SIZE + i];
    if (frequency < FM_MIN_KHZ || frequency > FM_MAX_KHZ ||
        frequency % FM_STEP_KHZ != 0 || (!parsed.empty() && frequency <= parsed.back()))
      return false;
    parsed.push_back(frequency);
    checksum = (checksum ^ frequency) * 16777619u;
  }
  if (checksum != data[3])
    return false;

  stations = parsed;
  revision = version;
  return true;
}

void FmContext::loadStations()
{
  std::vector<uint32_t> first;
  std::vector<uint32_t> second;
  uint32_t version_a = 0;
  uint32_t version_b = 0;
  const bool valid_a = readStations(FM_FILE_A, first, version_a);
  const bool valid_b = readStations(FM_FILE_B, second, version_b);
  if (valid_b && (!valid_a || static_cast<int32_t>(version_b - version_a) > 0))
  {
    _stations = second;
    _revision = version_b;
    _slot_b = true;
  }
  else if (valid_a)
  {
    _stations = first;
    _revision = version_a;
    _slot_b = false;
  }
}

bool FmContext::saveStations()
{
  uint32_t revision = _revision + 1u;
  if (revision == 0)
    revision = 1;
  std::vector<uint32_t> data(FM_STATIONS_HEADER_SIZE + FM_MAX_STATIONS, 0u);
  data[0] = FM_STATIONS_MAGIC;
  data[1] = revision;
  data[2] = _stations.size();
  uint32_t checksum = ((2166136261u ^ revision) * 16777619u ^ data[2]) * 16777619u;
  for (uint32_t i = 0; i < _stations.size(); ++i)
  {
    data[FM_STATIONS_HEADER_SIZE + i] = _stations[i];
    checksum = (checksum ^ _stations[i]) * 16777619u;
  }
  data[3] = checksum;

  const char* filename = _slot_b ? FM_FILE_A : FM_FILE_B;
  if (!SettingsManager::save(data.data(), data.size() * sizeof(uint32_t), filename, FM_SETTINGS_DIR))
    return false;

  std::vector<uint32_t> verified;
  uint32_t stored_revision = 0;
  if (!readStations(filename, verified, stored_revision) || stored_revision != revision || verified != _stations)
    return false;

  _slot_b = !_slot_b;
  _revision = revision;
  return true;
}

void FmContext::showStations()
{
  if (_scan_active)
  {
    showToast("Дочекайтеся завершення сканування");
    return;
  }
  if (_stations.empty())
  {
    showToast("Список порожній: утримуйте >");
    return;
  }

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);
  _showing_stations = true;
  Label* header = WidgetCreator::getWindowHeader(1, "FM станції");
  layout->addWidget(header);

  _stations_menu = new FixedMenu(2);
  layout->addWidget(_stations_menu);
  _stations_menu->setWidth(UI_WIDTH);
  _stations_menu->setHeight(UI_HEIGHT - 40);
  _stations_menu->setPos(0, 40);
  _stations_menu->setItemHeight(38);
  _stations_menu->setBackColor(COLOR_MAIN_BACK);
  for (size_t i = 0; i < _stations.size(); ++i)
  {
    char text[24];
    snprintf(text, sizeof(text), "%lu.%02lu MHz",
             static_cast<unsigned long>(_stations[i] / 1000u),
             static_cast<unsigned long>((_stations[i] % 1000u) / 10u));
    MenuItem* item = WidgetCreator::getMenuItem(static_cast<uint16_t>(i + 1u));
    item->setLabel(WidgetCreator::getItemLabel(text, font_10x20));
    _stations_menu->addItem(item);
  }
}

#if !FM_USE_TEA5767
void FmContext::updateRds()
{
  if (!_receiver.updateRds() || _showing_stations)
    return;

  const char* values[] = {_receiver.getStationName(), _receiver.getSongTitle(),
                          _receiver.getSongArtist(), _receiver.getRadioText()};
  Label* labels[] = {_station_label, _title_label, _artist_label, _text_label};
  for (uint8_t i = 0; i < 4; ++i)
  {
    String text;
    if (values[i])
    {
      for (const char* p = values[i]; *p; ++p)
      {
        const uint8_t character = static_cast<uint8_t>(*p);
        text += character >= 32u && character < 127u ? *p : '?';
      }
    }
    else if (i == 0)
    {
      text = "Очікування RDS";
    }
    if (!labels[i]->getText().equals(text))
      labels[i]->setText(text);
  }
}
#endif

#if !FM_USE_TEA5767
void FmContext::changeVolume(bool upwards)
{
  if (!_ready || _operation != OP_IDLE || (upwards && _volume == 15u) || (!upwards && _volume == 0u))
    return;
  const uint8_t volume = upwards ? _volume + 1u : _volume - 1u;
  if (!_receiver.setVolume(volume, false))
  {
    _ready = false;
    _status_label->setText("Помилка I2C");
    return;
  }
  _volume = volume;
  _volume_label->setText(String("Гучність: ") + _volume + "/15");
}
#endif

void FmContext::toggleDisplay()
{
  if (_display_off)
  {
    uint8_t command[2]{CCPU_CMD_PIN_ON, CH_PIN_DISPLAY_PWR};
    if (!_ccpu.sendCmd(command, sizeof(command), 2))
    {
      log_e("Не вдалося увімкнути дисплей");
      return;
    }
    _display.setBrightness(_brightness);
    _gui_enabled = true;
    _input.enableBtn(BtnID::BTN_BACK);
    _input.enableBtn(BtnID::BTN_LEFT);
    _input.enableBtn(BtnID::BTN_RIGHT);
    _display_off = false;
    getLayout()->drawForced();
  }
  else
  {
    _display.setBrightness(0);
    _display.__flush();
    uint8_t command[2]{CCPU_CMD_PIN_OFF, CH_PIN_DISPLAY_PWR};
    if (!_ccpu.sendCmd(command, sizeof(command), 2))
    {
      _display.setBrightness(_brightness);
      showToast("Не вдалося вимкнути дисплей");
      return;
    }
    _gui_enabled = false;
    _input.disableBtn(BtnID::BTN_BACK);
    _input.disableBtn(BtnID::BTN_LEFT);
    _input.disableBtn(BtnID::BTN_RIGHT);
    _display_off = true;
  }
}

void FmContext::update()
{
  if (_input.isPressed(BtnID::BTN_BACK))
  {
    openContext(new MenuContext());
    return;
  }

  updateReceiver();

  if (_input.isPressed(BtnID::BTN_OK) && !_showing_stations)
  {
    toggleDisplay();
    return;
  }

  if (_display_off)
  {
#if !FM_USE_TEA5767
    if (_input.isHolded(BtnID::BTN_UP))
      changeVolume(true);
    else if (_input.isHolded(BtnID::BTN_DOWN))
      changeVolume(false);
#endif
    return;
  }
  if (_showing_stations)
  {
    if (_input.isHolded(BtnID::BTN_UP))
    {
      _stations_menu->focusUp();
    }
    else if (_input.isHolded(BtnID::BTN_DOWN))
    {
      _stations_menu->focusDown();
    }
    else if (_input.isReleased(BtnID::BTN_BACK))
    {
      createLayout();
    }
    else if (_input.isReleased(BtnID::BTN_OK))
    {
      const uint16_t index = _stations_menu->getCurrItemID();
      if (index > 0 && index <= _stations.size())
      {
        const uint32_t frequency = _stations[index - 1u];
        createLayout();
        if (!tune(frequency, OP_TUNE))
          showToast("Не вдалося налаштувати частоту");
      }
    }
    return;
  }

  if (_input.isReleased(BtnID::BTN_BACK))
  {
    if (_scan_active)
    {
      if (_operation == OP_SCAN_SEARCH && !_receiver.stopSearch())
        _ready = false;
      if (_operation == OP_SCAN_TUNE)
      {
        _scan_active = false;
        _operation = OP_TUNE;
        showToast("Сканування скасовано");
      }
      else
      {
        finishScan(false);
      }
    }
  }
  else if (_input.isPressed(BtnID::BTN_RIGHT))
  {
    startScan();
  }
  else if (_input.isPressed(BtnID::BTN_LEFT))
  {
    startSearch(false);
  }
  else if (_input.isReleased(BtnID::BTN_RIGHT))
  {
    stepFrequency(true);
  }
  else if (_input.isReleased(BtnID::BTN_LEFT))
  {
    stepFrequency(false);
  }
  else if (_input.isReleased(BtnID::BTN_OK))
  {
    if (!_ready)
    {
      if (!beginReceiver())
        _status_label->setText("Помилка приймача");
    }
    else
    {
      showStations();
    }
  }
#if !FM_USE_TEA5767
  else if (_input.isHolded(BtnID::BTN_UP))
  {
    changeVolume(true);
  }
  else if (_input.isHolded(BtnID::BTN_DOWN))
  {
    changeVolume(false);
  }
#endif
}
