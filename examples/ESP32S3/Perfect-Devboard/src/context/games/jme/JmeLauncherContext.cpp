#include "JmeLauncherContext.h"

#include <algorithm>
#include <cstddef>
#include <iterator>

#include "context/WidgetCreator.h"
#include "context/games/GameListContext.h"
#include "manager/SettingsManager.h"

struct JmeScreen
{
  uint16_t width;
  uint16_t height;
};

static constexpr JmeScreen SCREENS[] = {
    {UI_WIDTH, UI_HEIGHT},
    {128, 128},
    {128, 160},
    {176, 208},
    {176, 220},
    {240, 320},
    {320, 240},
    {240, 272},
    {280, 240}};
static constexpr char PREF_VM[] = "jme_vm";
static constexpr char PREF_LAST[] = "jme_last";
static constexpr uint16_t ID_LIST = 1;
static constexpr uint16_t ID_SCROLL = 2;
static constexpr uint16_t ID_FOOTER = 3;
static constexpr uint16_t ID_SETTINGS = 4;
static constexpr uint16_t ID_SCREEN = 1;
static constexpr uint16_t ID_HEAP = 2;
static constexpr uint16_t ID_VOLUME = 3;
static constexpr uint16_t ID_DELAY = 4;
static constexpr uint16_t ID_ENCODING = 6;
static constexpr uint16_t FOOTER_HEIGHT = UI_HEIGHT < 128 ? 18 : 24;
static constexpr uint16_t LIST_HEIGHT = UI_HEIGHT - FOOTER_HEIGHT;
static constexpr uint16_t ROWS = std::max<int>(2, (LIST_HEIGHT - 4) / (UI_HEIGHT < 240 ? 22 : 36));
static constexpr uint16_t ITEM_HEIGHT = (LIST_HEIGHT - 4) / ROWS;
static constexpr uint8_t MAX_HEAP_MIB = 4;
static constexpr uint8_t MAX_FRAME_DELAY_MS = 200;
static constexpr uint8_t FRAME_DELAY_STEP_MS = 10;
static constexpr uint32_t MIB = 1024u * 1024;
static constexpr const char* LIST_HINT = UI_WIDTH < 208 ? "Утримуй OK" : "Довге OK: налаштування";
static constexpr char OPEN_ERROR[] = "Не вдалося відкрити каталог";

static bool fitsScreen(uint8_t index)
{
  if (!index)
    return true;
  if (index >= std::size(SCREENS))
    return false;

  const auto screen = SCREENS[index];
  return screen.width <= UI_WIDTH && screen.height <= UI_HEIGHT &&
      (screen.width != UI_WIDTH || screen.height != UI_HEIGHT);
}

JmeLauncherContext::JmeLauncherContext(const String& directory, const String& jar)
{
  setCpuFrequency(FREQ_MAX);

  uint8_t ccpu_cmd_data[2]{CCPU_CMD_PIN_ON, CH_PIN_SPK_PWR};
  if (!_ccpu.sendCmd(ccpu_cmd_data, sizeof(ccpu_cmd_data), 2))
  {
    log_e("%s", MP3_SPEAKER_ON_ERROR);
    return;
  }

  auto* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  _explorer.setShowHidden(SettingsManager::get(STR_PREF_SHOW_HIDDEN, STR_FILE_SETTINGS_DIR) == STR_VALUE_ONE);
  _explorer.setExtensions(std::vector<String>(std::begin(STR_JAR_EXTENSIONS), std::end(STR_JAR_EXTENSIONS)));
  String path = directory;
  String selected = jar;
  if (path.isEmpty())
  {
    const String last = SettingsManager::get(PREF_LAST);
    const int slash = last.lastIndexOf('/');
    path = slash > 0 ? last.substring(0, slash) : String(STR_ROOT);
    selected = last.substring(slash + 1);
  }

  if (_explorer.open(path) != FileExplorer::OK && _explorer.open(STR_ROOT) != FileExplorer::OK)
  {
    layout->addWidget(WidgetCreator::getStatusMsgLable(ID_LIST, STR_SD_ERR));
    return;
  }

  if (!SettingsManager::load(&_prefs, sizeof(_prefs), PREF_VM))
  {
    _prefs = {};
    if (!SettingsManager::load(&_prefs, offsetof(Preferences, encoding), PREF_VM))
      if (!SettingsManager::load(&_prefs, offsetof(Preferences, reserved), PREF_VM))
        if (!SettingsManager::load(&_prefs, offsetof(Preferences, frame_delay_ms), PREF_VM))
          if (!SettingsManager::load(&_prefs, offsetof(Preferences, volume), PREF_VM))
            _prefs = {};
  }
  if (!fitsScreen(_prefs.screen))
    _prefs.screen = 0;
  if (!_prefs.heap_mib || _prefs.heap_mib > MAX_HEAP_MIB)
    _prefs.heap_mib = Preferences{}.heap_mib;
  if (_prefs.volume > 100)
    _prefs.volume = Preferences{}.volume;
  if (_prefs.frame_delay_ms > MAX_FRAME_DELAY_MS)
    _prefs.frame_delay_ms = Preferences{}.frame_delay_ms;
  if (_prefs.encoding > 1)
    _prefs.encoding = 0;

  _list = WidgetCreator::getDynamicMenu(ID_LIST);
  layout->addWidget(_list);
  _list->setWidth(UI_WIDTH - SCROLLBAR_WIDTH);
  _list->setHeight(LIST_HEIGHT);
  _list->setItemHeight(ITEM_HEIGHT);
  _list->setOnNextItemsLoadHandler([](auto& items, uint8_t count, uint16_t id, void* arg)
                                   { static_cast<JmeLauncherContext*>(arg)->makeItems(items, id, count); }, this);
  _list->setOnPrevItemsLoadHandler([](auto& items, uint8_t count, uint16_t id, void* arg)
                                   {
                                     if (id <= 1)
                                       return;

                                     const uint16_t size = std::min<uint16_t>(count, id - 1);
                                     static_cast<JmeLauncherContext*>(arg)->makeItems(items, id - 1 - size, size); }, this);

  _scroll = new ScrollBar(ID_SCROLL);
  layout->addWidget(_scroll);
  _scroll->setSliderColor(THEME_SCROLLBAR_SLIDER);
  _scroll->setWidth(SCROLLBAR_WIDTH);
  _scroll->setHeight(_list->getHeight());
  _scroll->setPos(UI_WIDTH - SCROLLBAR_WIDTH, 0);

  _footer = WidgetCreator::getWindowHeader(ID_FOOTER, LIST_HINT);
  layout->addWidget(_footer);
  _footer->setFont(font_9x15);
  _footer->setAutoscroll(true);
  _footer->setHeight(FOOTER_HEIGHT);
  _footer->setPos(0, LIST_HEIGHT);
  fillList(path == _explorer.getPath() ? selected : String());
  if (!jar.isEmpty())
  {
    const uint16_t id = _list->getCurrItemID();
    const auto& entries = _explorer.getEntries();
    if (directory == _explorer.getPath() && id && id <= entries.size() &&
        !entries[id - 1].isDir() && jar == entries[id - 1].getName())
      selectEntry();
    else
      showToast("JAR не знайдено");
  }
}

JmeLauncherContext::~JmeLauncherContext()
{
  uint8_t ccpu_cmd_data[2]{CCPU_CMD_PIN_OFF, CH_PIN_SPK_PWR};
  if (!_ccpu.sendCmd(ccpu_cmd_data, sizeof(ccpu_cmd_data), 2))
    log_e("%s", MP3_SPEAKER_OFF_ERROR);
}

void JmeLauncherContext::makeItems(std::vector<MenuItem*>& items, uint16_t first, uint16_t count) const
{
  const auto& entries = _explorer.getEntries();
  const size_t end = std::min<size_t>({entries.size(), UINT16_MAX, static_cast<size_t>(first) + count});
  for (size_t i = first; i < end; ++i)
  {
    MenuItem* item = WidgetCreator::getMenuItem(i + 1);
    item->setLabel(WidgetCreator::getItemLabel(entries[i].getName(), font_9x15));
    if (entries[i].isDir())
      item->setImage(WidgetCreator::getFolderIcon());
    items.push_back(item);
  }
}

void JmeLauncherContext::fillList(const String& selected)
{
  _list->delWidgets();
  const auto& entries = _explorer.getEntries();
  const uint16_t total = std::min<size_t>(entries.size(), UINT16_MAX);
  uint16_t pos = 0;
  if (!selected.isEmpty())
    for (uint16_t i = 0; i < total; ++i)
      if (selected == entries[i].getName())
      {
        pos = i;
        break;
      }

  std::vector<MenuItem*> items;
  const uint16_t page_size = _list->getItemsPerPage();
  const uint16_t page_start = page_size ? (pos / page_size) * page_size : 0;
  makeItems(items, page_start, page_size);
  for (MenuItem* item : items)
    _list->addItem(item);

  for (uint16_t i = page_start; i < pos; ++i)
    _list->focusDown();

  _scroll->setMax(total);
  _scroll->setValue(pos);
  _footer->setText(LIST_HINT);
  if (!total)
    showToast("Немає JAR-файлів");
}

void JmeLauncherContext::selectEntry()
{
  const uint16_t id = _list->getCurrItemID();
  const auto& entries = _explorer.getEntries();
  if (!id || id > entries.size())
    return;

  const FileInfo& entry = entries[id - 1];
  if (entry.isDir())
  {
    if (_explorer.openChild(entry.getName()) == FileExplorer::OK)
      fillList(String());
    else
      showToast(OPEN_ERROR);
    return;
  }

  _jar_path = _explorer.getEntryPath(entry.getName());
  showSettings();
}

void JmeLauncherContext::startGame()
{
  const auto screen = SCREENS[_prefs.screen];
  const JmeContext::Config config{screen.width, screen.height, _prefs.heap_mib * MIB, _prefs.frame_delay_ms, _prefs.volume, _prefs.encoding == 1};
  _game = std::make_unique<JmeContext>();
  if (!_game->execJar(_jar_path.c_str(), config))
  {
    showToast(_game->getMsg().c_str(), TOAST_LENGTH_LONG);
    _game.reset();
    setCpuFrequency(FREQ_MAX);
    return;
  }

  _gui_enabled = false;
  if (!SettingsManager::set(PREF_LAST, _jar_path))
    log_e("JME: не вдалося зберегти шлях до гри");
}

bool JmeLauncherContext::loop()
{
  if (!_game)
    return true;

  if (!_game->isReleased())
  {
    _game->tick();
    return false;
  }

  if (!_game->getMsg().isEmpty())
    showToast(_game->getMsg().c_str(), TOAST_LENGTH_LONG);

  _game.reset();
  setCpuFrequency(FREQ_MAX);
  _wait_back_release = true;
  _gui_enabled = true;
  getLayout()->drawForced();
  return true;
}

void JmeLauncherContext::showSettings()
{
  _draft = _prefs;
  _list->disable();
  _settings = WidgetCreator::getContextMenu(ID_SETTINGS);
  getLayout()->addWidget(_settings);
  _settings->setWidth(UI_WIDTH);
  _settings->setItemHeight(_list->getItemHeight());
  _settings->setHeight(_settings->getItemHeight() * std::min<uint16_t>(ROWS, 4) + 4);
  const uint16_t bottom = _list->getHeight() - _settings->getHeight();
  const uint16_t selection_end = 2 + (_list->getCurrFocusPos() + 1) * ITEM_HEIGHT;
  _settings->setPos(0, selection_end > bottom ? 0 : bottom);
  MenuItem* screen = WidgetCreator::getMenuItem(ID_SCREEN);
  MenuItem* heap = WidgetCreator::getMenuItem(ID_HEAP);
  MenuItem* volume = WidgetCreator::getMenuItem(ID_VOLUME);
  MenuItem* delay_item = WidgetCreator::getMenuItem(ID_DELAY);
  MenuItem* encoding = WidgetCreator::getMenuItem(ID_ENCODING);
  screen->setLabel(WidgetCreator::getItemLabel("", font_9x15));
  heap->setLabel(WidgetCreator::getItemLabel("", font_9x15));
  volume->setLabel(WidgetCreator::getItemLabel("", font_9x15));
  delay_item->setLabel(WidgetCreator::getItemLabel("", font_9x15));
  encoding->setLabel(WidgetCreator::getItemLabel("", font_9x15));
  _screen_label = screen->getLabel();
  _heap_label = heap->getLabel();
  _volume_label = volume->getLabel();
  _delay_label = delay_item->getLabel();
  _encoding_label = encoding->getLabel();
  _settings->addItem(screen);
  _settings->addItem(heap);
  _settings->addItem(volume);
  _settings->addItem(delay_item);
  _settings->addItem(encoding);
  _footer->setText(_jar_path.isEmpty() ? "< >  OK: запис" : "< >  OK: запуск");
  updateLabels();
}

void JmeLauncherContext::updateLabels()
{
  const auto screen = SCREENS[_draft.screen];
  _screen_label->setText(String(UI_WIDTH < 152 ? "" : "Екран: ") + screen.width + "x" + screen.height);
  _heap_label->setText(String(UI_WIDTH < 152 ? "Купа: " : "Купа JVM: ") + static_cast<unsigned>(_draft.heap_mib) + " МіБ");
  _volume_label->setText(String(UI_WIDTH < 152 ? "Звук: " : "Гучність: ") + static_cast<unsigned>(_draft.volume) + "%");
  _delay_label->setText(String(UI_WIDTH < 152 ? "Пауза: " : "Пауза кадру: ") + static_cast<unsigned>(_draft.frame_delay_ms) + " мс");
  _encoding_label->setText(String("Текст: ") + (_draft.encoding ? "Windows-1251" : "UTF-8"));
}

void JmeLauncherContext::handleSettings()
{
  if (_input.isHolded(BTN_UP))
  {
    _settings->focusUp();
    return;
  }
  if (_input.isHolded(BTN_DOWN))
  {
    _settings->focusDown();
    return;
  }

  const int step = _input.isReleased(BTN_RIGHT) ? 1 : (_input.isReleased(BTN_LEFT) ? -1 : 0);
  if (step)
  {
    if (_settings->getCurrItemID() == ID_SCREEN)
    {
      const int count = std::size(SCREENS);
      do
      {
        _draft.screen = (_draft.screen + step + count) % count;
      } while (!fitsScreen(_draft.screen));
    }
    else if (_settings->getCurrItemID() == ID_HEAP)
    {
      _draft.heap_mib = 1 + (_draft.heap_mib - 1 + step + MAX_HEAP_MIB) % MAX_HEAP_MIB;
    }
    else if (_settings->getCurrItemID() == ID_VOLUME)
    {
      _draft.volume = std::clamp(_draft.volume + step * 5, 0, 100);
    }
    else if (_settings->getCurrItemID() == ID_DELAY)
    {
      _draft.frame_delay_ms = std::clamp(_draft.frame_delay_ms + step * FRAME_DELAY_STEP_MS, 0, static_cast<int>(MAX_FRAME_DELAY_MS));
    }
    else if (_settings->getCurrItemID() == ID_ENCODING)
      _draft.encoding = 1 - _draft.encoding;
    updateLabels();
    return;
  }

  const bool confirmed = _input.isReleased(BTN_OK);
  if (confirmed)
  {
    if ((_draft.screen != _prefs.screen || _draft.heap_mib != _prefs.heap_mib ||
         _draft.volume != _prefs.volume || _draft.frame_delay_ms != _prefs.frame_delay_ms ||
         _draft.encoding != _prefs.encoding) &&
        !SettingsManager::save(&_draft, sizeof(_draft), PREF_VM))
    {
      showToast("Не вдалося зберегти налаштування");
      return;
    }
    _prefs = _draft;
  }
  else if (!_input.isReleased(BTN_BACK))
  {
    return;
  }

  getLayout()->delWidgetByID(ID_SETTINGS);
  _settings = nullptr;
  _screen_label = nullptr;
  _heap_label = nullptr;
  _volume_label = nullptr;
  _delay_label = nullptr;
  _encoding_label = nullptr;
  _list->enable();
  _footer->setText(LIST_HINT);
  getLayout()->drawForced();
  if (confirmed && !_jar_path.isEmpty())
    startGame();

  _jar_path.clear();
}

void JmeLauncherContext::update()
{
  if (_wait_back_release)
  {
    _input.setHoldLockTime(0);
    _wait_back_release = _input.isHolded(BTN_BACK);
    _input.setHoldLockTime(HOLD_LOCK_TIME_MS);
    if (_wait_back_release || _input.isReleased(BTN_BACK))
      return;
  }

  if (!_list)
  {
    if (_input.isReleased(BTN_BACK))
      openContext(new GameListContext());
    return;
  }

  if (_settings)
  {
    handleSettings();
    return;
  }

  if (_input.isHolded(BTN_UP))
  {
    if (_list->focusUp())
      _scroll->scrollUp();
  }
  else if (_input.isHolded(BTN_DOWN))
  {
    if (_list->focusDown())
      _scroll->scrollDown();
  }
  else if (_input.isPressed(BTN_OK))
  {
    showSettings();
  }
  else if (_input.isReleased(BTN_OK))
  {
    selectEntry();
  }
  else if (_input.isReleased(BTN_BACK))
  {
    const String path = _explorer.getPath();
    const auto result = _explorer.openParent();
    if (result == FileExplorer::AT_ROOT)
      openContext(new GameListContext());
    else if (result == FileExplorer::OK)
      fillList(path.substring(path.lastIndexOf('/') + 1));
    else
      showToast(OPEN_ERROR);
  }
}
