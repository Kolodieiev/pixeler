#include "MapContext.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "../WidgetCreator.h"
#include "../menu/MenuContext.h"
#include "manager/CoprocessorManager.h"
#include "manager/FileManager.h"
#include "manager/SettingsManager.h"

static constexpr char MAP_SETTINGS_DIR[] = "map";
static constexpr char SUMMER_TIME_SETTING[] = "summer_time";
static constexpr char CROSSHAIR_SETTING[] = "crosshair";
static constexpr char LAST_DIRECTORY_SETTING[] = "last_directory";
static constexpr char POINTS_SETTINGS_DIR[] = "map/points";
static constexpr uint8_t MAX_POINTS = 64;
static constexpr uint8_t MAX_POINT_NAME_LENGTH = 24;
static constexpr size_t MAX_POINT_FILE_SIZE = 64;
static constexpr uint32_t MAP_WORLD_SIZE = 1u << 25;
static constexpr uint8_t DAYS_IN_MONTH[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
static constexpr uint8_t UTC_OFFSET_HOURS = 2;
static constexpr uint8_t GPS_UART_NUMBER = 1;
static constexpr int8_t GPS_PIN_RX = 46;
static constexpr int8_t GPS_PIN_TX = 9;
static constexpr uint32_t GPS_BAUD_RATE = 9600;
static_assert(GPS_UART_NUMBER == 1 || GPS_UART_NUMBER == 2, "GPS UART має бути 1 або 2");
static constexpr unsigned long GPS_FIX_MAX_AGE = 5000UL;
static constexpr unsigned long GPS_ACTIVITY_MAX_AGE = 5000UL;
static constexpr unsigned long GPS_SATELLITES_MAX_AGE = 5000UL;
static constexpr unsigned long GPS_POLL_INTERVAL = 1000UL;
static constexpr int32_t PAN_STEP = 24;
static constexpr uint16_t HEADER_HEIGHT = 24;
static constexpr uint16_t FOOTER_HEIGHT = 24;
static constexpr uint16_t MAP_PAGE_SIZE = 128;
static constexpr uint16_t MAP_PREVIOUS_PAGE_ID = MAP_PAGE_SIZE + 1;
static constexpr uint16_t MAP_NEXT_PAGE_ID = MAP_PAGE_SIZE + 2;
static constexpr uint8_t MAX_COORD_LENGTH = 16;
static constexpr uint8_t INITIAL_ZOOM = 13;
static constexpr uint16_t HEADER_SIDE_PADDING = 2;
static constexpr uint16_t HEADER_NAME_WIDTH = UI_WIDTH / 2 - HEADER_SIDE_PADDING;
static constexpr uint16_t HEADER_VALUE_WIDTH = 18;
static constexpr uint16_t HEADER_INDICATOR_SIZE = 10;
static constexpr unsigned long ATTRIBUTION_DURATION = 5000UL;
static constexpr const char* LAYER_NAMES[] = {
    "Вода", "Річки", "Зелені зони", "Будівлі", "Дороги", "Залізниці", "Межі", "Населені пункти", "Номери будинків"};

using namespace pixeler;

MapContext::MapContext()
    : _gps_receiver(GPS_UART_NUMBER == 1 ? Serial1 : Serial2, GPS_PIN_RX, GPS_PIN_TX, GPS_BAUD_RATE),
      _gps_service(_gps_receiver)
{
  setCpuFrequency(FREQ_MAX);

  uint8_t ccpu_cmd_data[2]{CCPU_CMD_PIN_ON, CH_PIN_MIC_PWR};
  if (!_ccpu.sendCmd(ccpu_cmd_data, sizeof(ccpu_cmd_data)))
  {
    _gps_enabled = false;
    showToast("Не вдалося увімкнути живлення GPS");
  }

  if (!_fs.isMounted())
  {
    showMessage("Карта пам'яті недоступна");
    return;
  }
  _summer_time = SettingsManager::get(SUMMER_TIME_SETTING, MAP_SETTINGS_DIR) == "1";
  _crosshair_visible = SettingsManager::get(CROSSHAIR_SETTING, MAP_SETTINGS_DIR) != "0";
  _points_available = loadPoints();
  if (!_points_available)
    showToast("Не вдалося завантажити точки");
  if (_gps_enabled && !_gps_service.begin())
  {
    _gps_enabled = false;
    ccpu_cmd_data[0] = CCPU_CMD_PIN_OFF;
    if (!_ccpu.sendCmd(ccpu_cmd_data, sizeof(ccpu_cmd_data)))
      log_e("Не вдалося вимкнути живлення GPS");
    log_e("Не вдалося запустити GPS");
    showToast("GPS недоступний");
  }
  _explorer.setExtensions({".pmtiles", ".PMTILES"});
  if (_explorer.setRoot("/") != FileExplorer::OK)
  {
    showMessage("Не вдалося прочитати карту пам'яті");
    return;
  }
  const String last_directory = SettingsManager::get(LAST_DIRECTORY_SETTING, MAP_SETTINGS_DIR);
  if (!last_directory.isEmpty() && last_directory != "/")
  {
    const FileExplorer::Result result = _explorer.open(last_directory);
    if (result != FileExplorer::OK && result != FileExplorer::NOT_FOUND)
      showToast("Не вдалося відкрити каталог мап");
  }
  showMaps();
}

MapContext::~MapContext()
{
  _gps_service.end();
  getLayout()->delWidgets();
  _generator.close();

  uint8_t ccpu_cmd_data[2]{CCPU_CMD_PIN_OFF, CH_PIN_MIC_PWR};
  if (!_ccpu.sendCmd(ccpu_cmd_data, sizeof(ccpu_cmd_data)))
    log_e("Не вдалося вимкнути живлення GPS");
}

bool MapContext::loop()
{
  pollGps();
  return true;
}

void MapContext::update()
{
  if (_state_handler)
    (this->*_state_handler)();
}

void MapContext::pollGps()
{
  if (!_gps_enabled || millis() - _gps_last_poll < GPS_POLL_INTERVAL)
    return;
  _gps_last_poll = millis();
  GpsFix fix;
  const bool has_fix = _gps_service.getFix(fix);
  const unsigned long now = millis();
  _gps_active = has_fix && fix.activity_valid && now - fix.activity_updated_at <= GPS_ACTIVITY_MAX_AGE;
  const bool valid_position = has_fix && fix.valid && now - fix.updated_at <= GPS_FIX_MAX_AGE;
  _satellites_used = _gps_active && valid_position && fix.satellites_used_valid &&
          now - fix.satellites_used_updated_at <= GPS_SATELLITES_MAX_AGE ?
      fix.satellites_used :
      0;
  updateHeader();
  if (!valid_position)
  {
    if (_gps_fix_active)
    {
      _gps_fix_active = false;
      showToast("GPS: сигнал втрачено");
    }
    return;
  }
  if (!_controller.setPosition(fix.latitude, fix.longitude))
  {
    if (!_gps_fix_active)
      showToast("GPS: координати поза межами мапи");
    _gps_fix_active = true;
    return;
  }
  _gps_fix_active = true;
  updateHeader();
}

void MapContext::showMap()
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);
  _menu = nullptr;
  _input_box = nullptr;
  _keyboard = nullptr;

  _map_widget = new MapWidget(ID_MAP, _controller);
  _map_widget->setPos(0, HEADER_HEIGHT);
  _map_widget->setWidth(UI_WIDTH);
  _map_widget->setHeight(UI_HEIGHT - HEADER_HEIGHT - FOOTER_HEIGHT);
  _map_widget->setDetailFont(font_6x12);
  _map_widget->setAttributionVisible(false);
  _map_widget->setPoints(&_points);
  _map_widget->setCenterCrosshairVisible(_crosshair_visible);
  _map_widget->setTerrainBufferEnabled(true);
  layout->addWidget(_map_widget);

  _header = new Label(ID_HEADER);
  _header->setPos(HEADER_SIDE_PADDING, 0);
  _header->setWidth(HEADER_NAME_WIDTH);
  _header->setHeight(HEADER_HEIGHT);
  _header->setFont(font_6x12);
  _header->setBackColor(COLOR_MAIN_BACK);
  _header->setTextColor(THEME_TEXT);
  _header->setGravity(IWidget::GRAVITY_CENTER);
  _header->setAutoscroll(true);
  layout->addWidget(_header);

  _zoom_label = new Label(ID_ZOOM);
  _zoom_label->setPos(UI_WIDTH / 2 + 10, 0);
  _zoom_label->setWidth(HEADER_VALUE_WIDTH);
  _zoom_label->setHeight(HEADER_HEIGHT);
  _zoom_label->setFont(font_6x12);
  _zoom_label->setBackColor(COLOR_MAIN_BACK);
  _zoom_label->setTextColor(THEME_TEXT);
  _zoom_label->setGravity(IWidget::GRAVITY_CENTER);
  _zoom_label->setAlign(IWidget::ALIGN_CENTER);
  layout->addWidget(_zoom_label);

  _satellites_label = new Label(ID_SATELLITES);
  _satellites_label->setPos(UI_WIDTH / 2 + 48, 0);
  _satellites_label->setWidth(HEADER_VALUE_WIDTH);
  _satellites_label->setHeight(HEADER_HEIGHT);
  _satellites_label->setFont(font_6x12);
  _satellites_label->setBackColor(COLOR_MAIN_BACK);
  _satellites_label->setTextColor(THEME_TEXT);
  _satellites_label->setGravity(IWidget::GRAVITY_CENTER);
  _satellites_label->setAlign(IWidget::ALIGN_CENTER);
  layout->addWidget(_satellites_label);

  _gps_indicator = new Label(ID_GPS_INDICATOR);
  _gps_indicator->setPos(UI_WIDTH - HEADER_SIDE_PADDING - HEADER_INDICATOR_SIZE, (HEADER_HEIGHT - HEADER_INDICATOR_SIZE) / 2);
  _gps_indicator->setWidth(HEADER_INDICATOR_SIZE);
  _gps_indicator->setHeight(HEADER_INDICATOR_SIZE);
  _gps_indicator->setCornerRadius(HEADER_INDICATOR_SIZE / 2);
  layout->addWidget(_gps_indicator);

  _footer = new Label(ID_HINT);
  _footer->setPos(0, UI_HEIGHT - FOOTER_HEIGHT);
  _footer->setWidth(UI_WIDTH);
  _footer->setHeight(FOOTER_HEIGHT);
  _footer->setBackColor(COLOR_MAIN_BACK);
  _footer->setTextColor(THEME_TEXT);
  _footer->setGravity(IWidget::GRAVITY_CENTER);
  _footer->setAlign(IWidget::ALIGN_CENTER);
  layout->addWidget(_footer);

  _state_handler = &MapContext::handleMap;
  _info_valid = false;
  updateHeader();
}

void MapContext::updateHeader()
{
  if (_state_handler != &MapContext::handleMap || !_header || !_zoom_label || !_footer)
    return;
  String satellites = "S";
  satellites += String(_satellites_used);
  if (_satellites_label->getText() != satellites)
    _satellites_label->setText(satellites);
  const uint16_t gps_color = _gps_active ? THEME_STATUS_ACTIVE : THEME_ERROR;
  if (_gps_indicator->getBackColor() != gps_color)
    _gps_indicator->setBackColor(gps_color);
  const uint32_t revision = _controller.getRevision();
  const uint32_t map_revision = _generator.getRevision();
  if (_info_valid && _info_revision == revision && _info_map_revision == map_revision)
    return;

  String name = _map_path.substring(_map_path.lastIndexOf('/') + 1);
  const int32_t dot = name.lastIndexOf('.');
  if (dot > 0)
    name = name.substring(0, dot);
  if (_header->getText() != name)
    _header->setText(name);

  String zoom = "Z";
  zoom += String(_controller.getZoom());
  if (_zoom_label->getText() != zoom)
    _zoom_label->setText(zoom);

  float latitude = 0.0f, longitude = 0.0f;
  String coordinates = "Координати не задано";
  if (_controller.getViewportCenter(latitude, longitude))
  {
    coordinates = String(latitude, 5);
    coordinates += ", ";
    coordinates += String(longitude, 5);
  }
  if (_footer->getText() != coordinates)
    _footer->setText(coordinates);
  _info_revision = revision;
  _info_map_revision = map_revision;
  _info_valid = true;
}

void MapContext::handleMap()
{
  if (_input.isPressed(BtnID::BTN_OK))
  {
    changeBackLight();
    return;
  }
  if (_backlight_off)
    return;
  if (_input.isHolded(BtnID::BTN_UP))
    _controller.pan(0, PAN_STEP);
  else if (_input.isHolded(BtnID::BTN_DOWN))
    _controller.pan(0, -PAN_STEP);
  else if (_input.isHolded(BtnID::BTN_LEFT))
    _controller.pan(PAN_STEP, 0);
  else if (_input.isHolded(BtnID::BTN_RIGHT))
    _controller.pan(-PAN_STEP, 0);
  else if (_input.isReleased(BtnID::BTN_OK))
  {
    showMenu();
    return;
  }
  else if (_input.isPressed(BtnID::BTN_BACK))
  {
    openContext(new MenuContext());
    return;
  }
  updateHeader();
}

void MapContext::changeBackLight()
{
  if (_backlight_off)
  {
    uint8_t ccpu_cmd_data[2]{CCPU_CMD_PIN_ON, CH_PIN_DISPLAY_PWR};
    if (!_ccpu.sendCmd(ccpu_cmd_data, sizeof(ccpu_cmd_data), 2))
    {
      log_e("Не вдалося увімкнути живлення дисплея");
      return;
    }
    _gui_enabled = true;
    getLayout()->drawForced();
    _display.setBrightness(_brightness);
    _backlight_off = false;
  }
  else
  {
    _brightness = _display.getBrightness();
    _display.setBrightness(0);
    _display.__flush();
    uint8_t ccpu_cmd_data[2]{CCPU_CMD_PIN_OFF, CH_PIN_DISPLAY_PWR};
    if (!_ccpu.sendCmd(ccpu_cmd_data, sizeof(ccpu_cmd_data), 2))
    {
      _display.setBrightness(_brightness);
      getLayout()->drawForced();
      showToast("Не вдалося вимкнути дисплей");
      return;
    }
    _gui_enabled = false;
    _backlight_off = true;
  }
}

FixedMenu* MapContext::createMenu()
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);
  _map_widget = nullptr;
  _header = nullptr;
  _zoom_label = nullptr;
  _footer = nullptr;
  _input_box = nullptr;
  _keyboard = nullptr;
  _menu = new FixedMenu(ID_MENU);
  _menu->setPos(DISPLAY_PADDING, DISPLAY_PADDING);
  _menu->setWidth(UI_WIDTH - DISPLAY_PADDING * 2);
  _menu->setHeight(UI_HEIGHT - DISPLAY_PADDING * 2);
  _menu->setItemHeight(42);
  _menu->setBackColor(COLOR_MAIN_BACK);
  _menu->setLooped(true);
  layout->addWidget(_menu);
  return _menu;
}

void MapContext::addMenuItem(FixedMenu* menu, uint16_t id, const String& text, bool is_dir, bool file_list)
{
  MenuItem* item = WidgetCreator::getMenuItem(id);
  if (is_dir)
    item->setImage(WidgetCreator::getFolderIcon());
  item->setLabel(WidgetCreator::getItemLabel(text, file_list ? font_9x15 : font_unifont));
  menu->addItem(item);
}

void MapContext::showMenu()
{
  FixedMenu* menu = createMenu();
  addMenuItem(menu, ITEM_FOLLOW, "До позиції");
  addMenuItem(menu, ITEM_ZOOM_IN, "Масштаб +");
  addMenuItem(menu, ITEM_ZOOM_OUT, "Масштаб -");
  addMenuItem(menu, ITEM_COORDINATES, "Ввести координати");
  addMenuItem(menu, ITEM_MAPS, "Вибрати мапу");
  addMenuItem(menu, ITEM_LAYERS, "Шари мапи");
  addMenuItem(menu, ITEM_GPS, _gps_enabled ? "GPS: увімкнено" : "GPS: вимкнено");
  addMenuItem(menu, ITEM_TIME, "Дата і час");
  addMenuItem(menu, ITEM_ADD_POINT, "Додати точку");
  addMenuItem(menu, ITEM_POINTS, "Мої точки");
  addMenuItem(menu, ITEM_CROSSHAIR, _crosshair_visible ? "Хрестик: увімкнено" : "Хрестик: вимкнено");
  addMenuItem(menu, ITEM_ABOUT, "Про мапу");
  addMenuItem(menu, ITEM_BACK, "Назад до мапи");
  _state_handler = &MapContext::handleMenu;
}

void MapContext::handleMenu()
{
  if (_input.isHolded(BtnID::BTN_UP))
    _menu->focusUp();
  else if (_input.isHolded(BtnID::BTN_DOWN))
    _menu->focusDown();
  else if (_input.isReleased(BtnID::BTN_BACK))
    showMap();
  else if (_input.isReleased(BtnID::BTN_OK))
  {
    switch (_menu->getCurrItemID())
    {
      case ITEM_FOLLOW:
        if (!_controller.followPosition())
          showToast("Позицію не задано");
        showMap();
        break;
      case ITEM_ZOOM_IN:
        if (_controller.getZoom() >= 17 || !_controller.setZoom(_controller.getZoom() + 1))
          showToast("Максимальний масштаб");
        showMap();
        break;
      case ITEM_ZOOM_OUT:
        if (_controller.getZoom() == 0 || !_controller.setZoom(_controller.getZoom() - 1))
          showToast("Мінімальний масштаб");
        showMap();
        break;
      case ITEM_COORDINATES:
        _latitude_input = "";
        showCoordinateInput(false);
        break;
      case ITEM_MAPS:
        showMaps();
        break;
      case ITEM_LAYERS:
        showLayers();
        break;
      case ITEM_GPS:
        if (_gps_enabled)
        {
          _gps_enabled = false;
          _gps_fix_active = false;
          _gps_active = false;
          _satellites_used = 0;
          _gps_service.end();
          uint8_t ccpu_cmd_data[2]{CCPU_CMD_PIN_OFF, CH_PIN_MIC_PWR};
          if (!_ccpu.sendCmd(ccpu_cmd_data, sizeof(ccpu_cmd_data)))
            showToast("Не вдалося вимкнути живлення GPS");
        }
        else
        {
          uint8_t ccpu_cmd_data[2]{CCPU_CMD_PIN_ON, CH_PIN_MIC_PWR};
          if (!_ccpu.sendCmd(ccpu_cmd_data, sizeof(ccpu_cmd_data)))
            showToast("Не вдалося увімкнути живлення GPS");
          else if (_gps_service.begin())
            _gps_enabled = true;
          else
          {
            ccpu_cmd_data[0] = CCPU_CMD_PIN_OFF;
            if (!_ccpu.sendCmd(ccpu_cmd_data, sizeof(ccpu_cmd_data)))
              log_e("Не вдалося вимкнути живлення GPS");
            showToast("GPS недоступний");
          }
        }
        _gps_last_poll = millis() - GPS_POLL_INTERVAL;
        showMenu();
        break;
      case ITEM_TIME:
        showTime();
        break;
      case ITEM_ADD_POINT:
        if (!_points_available)
          showToast("Точки недоступні");
        else if (_points.size() >= MAX_POINTS)
          showToast("Досягнуто ліміт точок");
        else
        {
          _new_point_x = _controller.getCenterX();
          _new_point_y = _controller.getCenterY();
          showPointInput();
        }
        break;
      case ITEM_POINTS:
        if (!_points_available)
          showToast("Точки недоступні");
        else if (_points.empty())
          showToast("Немає збережених точок");
        else
          showPoints();
        break;
      case ITEM_CROSSHAIR:
      {
        const uint16_t focus = _menu->getCurrFocusPos();
        const bool next = !_crosshair_visible;
        if (SettingsManager::set(CROSSHAIR_SETTING, next ? "1" : "0", MAP_SETTINGS_DIR))
          _crosshair_visible = next;
        else
          showToast("Не вдалося зберегти налаштування");
        showMenu();
        _menu->setCurrFocusPos(focus);
        break;
      }
      case ITEM_ABOUT:
        showAbout(false);
        break;
      case ITEM_BACK:
        showMap();
        break;
    }
  }
}

void MapContext::showMaps()
{
  if (!_fs.isMounted())
  {
    showMessage("Карта пам'яті недоступна");
    return;
  }
  if (_explorer.refresh() != FileExplorer::OK)
  {
    showToast("Помилка читання каталогу");
  }
  FixedMenu* menu = createMenu();
  menu->setItemHeight(30);
  const std::vector<FileInfo>& entries = _explorer.getEntries();
  const size_t page_count = entries.empty() ? 1 : (entries.size() - 1) / MAP_PAGE_SIZE + 1;
  if (_map_page >= page_count)
    _map_page = page_count - 1;

  const size_t start = _map_page * MAP_PAGE_SIZE;
  const size_t remaining = entries.size() - start;
  const size_t count = remaining < MAP_PAGE_SIZE ? remaining : MAP_PAGE_SIZE;
  if (_map_page > 0)
    addMenuItem(menu, MAP_PREVIOUS_PAGE_ID, "Попередня сторінка", false, true);
  if (_map_page + 1 < page_count)
    addMenuItem(menu, MAP_NEXT_PAGE_ID, "Наступна сторінка", false, true);

  for (size_t i = 0; i < count; ++i)
  {
    const FileInfo& entry = entries[start + i];
    const String path = _explorer.getEntryPath(entry.getName());
    String label = path == _map_path ? "* " : "";
    label += entry.getName();
    addMenuItem(menu, static_cast<uint16_t>(i + 1), label, entry.isDir(), true);
  }
  _state_handler = &MapContext::handleMaps;
}

void MapContext::handleMaps()
{
  if (_input.isHolded(BtnID::BTN_UP))
  {
    _menu->focusUp();
  }
  else if (_input.isHolded(BtnID::BTN_DOWN))
  {
    _menu->focusDown();
  }
  else if (_input.isReleased(BtnID::BTN_BACK))
  {
    if (_explorer.getPath() != "/")
    {
      if (_explorer.openParent() == FileExplorer::OK)
      {
        _map_page = 0;
        showMaps();
      }
      else
      {
        showToast("Помилка читання каталогу");
      }
    }
    else if (_generator.isOpen())
    {
      showMenu();
    }
    else
    {
      openContext(new MenuContext());
    }
  }
  else if (_input.isReleased(BtnID::BTN_OK))
  {
    const uint16_t id = _menu->getCurrItemID();
    if (id == MAP_PREVIOUS_PAGE_ID)
    {
      if (_map_page > 0)
      {
        --_map_page;
        showMaps();
      }
      return;
    }
    if (id == MAP_NEXT_PAGE_ID)
    {
      ++_map_page;
      showMaps();
      return;
    }

    if (!id || id > MAP_PAGE_SIZE)
      return;

    const std::vector<FileInfo>& entries = _explorer.getEntries();
    const size_t index = _map_page * MAP_PAGE_SIZE + id - 1;
    if (index >= entries.size())
      return;

    if (entries[index].isDir())
    {
      if (_explorer.openChild(entries[index].getName()) == FileExplorer::OK)
      {
        _map_page = 0;
        showMaps();
      }
      else
      {
        showToast("Помилка читання каталогу");
      }
    }
    else if (openMap(entries[index].getName()))
    {
      if (_attribution_shown)
        showMap();
      else
        showAbout(true);
    }
  }
}

bool MapContext::openMap(const char* name)
{
  const String path = _explorer.getEntryPath(name);
  const String previous_path = _map_path;
  const MapGenerator::Result result = _generator.open(path.c_str());
  if (result != MapGenerator::Result::OK)
  {
    _map_path = "";
    if (!previous_path.isEmpty() && _generator.open(previous_path.c_str()) == MapGenerator::Result::OK)
      _map_path = previous_path;
    log_e("Не вдалося відкрити мапу: %u", static_cast<unsigned int>(result));
    showToast("Не вдалося відкрити мапу");
    return false;
  }

  const uint8_t view_zoom = !_initial_zoom_set ? (_generator.getMinZoom() > INITIAL_ZOOM ? _generator.getMinZoom() : INITIAL_ZOOM) : _controller.getZoom();
  const uint8_t tile_zoom = view_zoom > _generator.getMaxZoom() ? _generator.getMaxZoom() : view_zoom;
  float latitude = 0.0f, longitude = 0.0f;
  const MapGenerator::Result position_result = _generator.getFirstTilePosition(tile_zoom, latitude, longitude);

  if (position_result != MapGenerator::Result::OK || !_controller.setPosition(latitude, longitude))
  {
    _controller.clearPosition();
    log_e("Не вдалося визначити початкову позицію мапи: %u", static_cast<unsigned int>(position_result));
  }
  else
  {
    _controller.followPosition();
  }

  _map_path = path;
  if (!SettingsManager::set(LAST_DIRECTORY_SETTING, _explorer.getPath(), MAP_SETTINGS_DIR))
    showToast("Не вдалося зберегти каталог мап");

  if (!_initial_zoom_set)
  {
    const uint8_t zoom = _generator.getMinZoom() > INITIAL_ZOOM ? _generator.getMinZoom() : INITIAL_ZOOM;
    if (_controller.setZoom(zoom))
      _initial_zoom_set = true;
    else
      log_e("Не вдалося встановити початковий масштаб мапи");
  }
  return true;
}

void MapContext::showLayers()
{
  FixedMenu* menu = createMenu();
  for (uint8_t i = 0; i < 9; ++i)
  {
    const MapController::Layer layer = static_cast<MapController::Layer>(i);
    String text = _controller.isLayerVisible(layer) ? "[+] " : "[-] ";
    text += LAYER_NAMES[i];
    addMenuItem(menu, i + 1, text);
  }
  _state_handler = &MapContext::handleLayers;
}

void MapContext::handleLayers()
{
  if (_input.isHolded(BtnID::BTN_UP))
    _menu->focusUp();
  else if (_input.isHolded(BtnID::BTN_DOWN))
    _menu->focusDown();
  else if (_input.isReleased(BtnID::BTN_BACK))
    showMenu();
  else if (_input.isReleased(BtnID::BTN_OK))
  {
    const uint16_t id = _menu->getCurrItemID();
    if (id >= 1 && id <= 9)
    {
      const MapController::Layer layer = static_cast<MapController::Layer>(id - 1);
      _controller.setLayerVisible(layer, !_controller.isLayerVisible(layer));
      const uint16_t focus = _menu->getCurrFocusPos();
      showLayers();
      _menu->setCurrFocusPos(focus);
    }
  }
}

String MapContext::pointFilename(uint8_t id) const
{
  String filename = "point_";
  filename += String(id);
  filename += ".txt";
  return filename;
}

bool MapContext::loadPoints()
{
  const String directory = SettingsManager::getSettingsDirPath(POINTS_SETTINGS_DIR);
  if (directory.isEmpty())
    return false;
  bool invalid_point = false;
  for (uint8_t id = 0; id < MAX_POINTS; ++id)
  {
    String path = directory;
    path += "/";
    path += pointFilename(id);
    if (!_fs.fileExistSilently(path.c_str()))
      continue;
    const size_t size = _fs.getFileSize(path.c_str());
    if (!size || size > MAX_POINT_FILE_SIZE)
    {
      invalid_point = true;
      continue;
    }
    const String contents = _fs.readFileToStr(path);
    if (contents.length() != size || !contents.endsWith("\n"))
    {
      invalid_point = true;
      continue;
    }
    const char* data = contents.c_str();
    if (*data < '0' || *data > '9')
    {
      invalid_point = true;
      continue;
    }
    char* end = nullptr;
    const unsigned long x = strtoul(data, &end, 10);
    if (*end != ',' || x >= MAP_WORLD_SIZE || end[1] < '0' || end[1] > '9')
    {
      invalid_point = true;
      continue;
    }
    data = end + 1;
    const unsigned long y = strtoul(data, &end, 10);
    if (*end != ',' || y >= MAP_WORLD_SIZE)
    {
      invalid_point = true;
      continue;
    }
    const char* name = end + 1;
    const size_t name_length = strlen(name);
    if (name_length < 2 || name_length > MAX_POINT_NAME_LENGTH + 1 || name[name_length - 1] != '\n')
    {
      invalid_point = true;
      continue;
    }
    bool valid_name = true;
    for (size_t i = 0; i + 1 < name_length; ++i)
      if (!((name[i] >= 'a' && name[i] <= 'z') || (name[i] >= '0' && name[i] <= '9') ||
            name[i] == '.' || name[i] == '_' || name[i] == '-'))
      {
        valid_name = false;
        break;
      }
    if (!valid_name)
    {
      invalid_point = true;
      continue;
    }
    MapWidget::Point point;
    point.x = static_cast<uint32_t>(x);
    point.y = static_cast<uint32_t>(y);
    point.name = contents.substring(static_cast<unsigned int>(name - contents.c_str()), contents.length() - 1);
    point.id = id;
    _points.push_back(point);
  }
  if (invalid_point)
  {
    log_e("Деякі файли точок мапи не вдалося прочитати");
    showToast("Деякі точки не прочитано");
  }
  return true;
}

void MapContext::showPointInput()
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);
  _map_widget = nullptr;
  _header = nullptr;
  _zoom_label = nullptr;
  _footer = nullptr;
  _menu = nullptr;

  Label* title = new Label(ID_HEADER);
  title->setWidth(UI_WIDTH);
  title->setHeight(HEADER_HEIGHT);
  title->setText("Назва точки (латиниця)");
  title->setTextColor(THEME_TEXT);
  title->setBackColor(COLOR_MAIN_BACK);
  layout->addWidget(title);

  _input_box = new TextBox(ID_INPUT);
  _input_box->setHintColor(THEME_INPUT_HINT);
  _input_box->setPos(4, HEADER_HEIGHT);
  _input_box->setWidth(UI_WIDTH - 8);
  _input_box->setHeight(32);
  _input_box->setBackColor(THEME_INPUT_BACK);
  _input_box->setTextColor(THEME_INPUT_TEXT);
  _input_box->setHint("Наприклад: home");
  layout->addWidget(_input_box);

  _keyboard = WidgetCreator::getStandardEnKeyboard(ID_KEYBOARD);
  _keyboard->setPos(0, HEADER_HEIGHT + 34);
  layout->addWidget(_keyboard);

  Label* hint = new Label(ID_HINT);
  hint->setPos(0, UI_HEIGHT - FOOTER_HEIGHT);
  hint->setWidth(UI_WIDTH);
  hint->setHeight(FOOTER_HEIGHT);
  hint->setBackColor(COLOR_MAIN_BACK);
  hint->setTextColor(THEME_TEXT);
  hint->setText("OK: символ, утримати OK: зберегти; BACK: стерти/вихід");
  hint->setAutoscroll(true);
  layout->addWidget(hint);
  _state_handler = &MapContext::handlePointInput;
}

void MapContext::handlePointInput()
{
  if (_input.isPressed(BtnID::BTN_BACK))
    showMenu();
  else if (_input.isPressed(BtnID::BTN_OK))
  {
    const String name = _input_box->getText();
    if (name.isEmpty())
    {
      showToast("Введіть назву точки");
      return;
    }
    const String directory = SettingsManager::getSettingsDirPath(POINTS_SETTINGS_DIR);
    if (directory.isEmpty())
    {
      showToast("Не вдалося зберегти точку");
      return;
    }
    uint8_t id = 0;
    for (; id < MAX_POINTS; ++id)
    {
      String path = directory;
      path += "/";
      path += pointFilename(id);
      if (!_fs.existsSilently(path.c_str()))
        break;
    }
    if (id == MAX_POINTS)
    {
      showToast("Досягнуто ліміт точок");
      return;
    }
    String data = String(_new_point_x);
    const String y = String(_new_point_y);
    if (data.isEmpty() || y.isEmpty() || !data.concat(',') || !data.concat(y) || !data.concat(',') ||
        !data.concat(name) || !data.concat('\n') ||
        !SettingsManager::set(pointFilename(id), data, POINTS_SETTINGS_DIR))
    {
      showToast("Не вдалося зберегти точку");
      return;
    }
    MapWidget::Point point;
    point.x = _new_point_x;
    point.y = _new_point_y;
    point.name = name;
    point.id = id;
    _points.push_back(point);
    showMap();
    showToast("Точку збережено");
  }
  else if (_input.isHolded(BtnID::BTN_UP))
    _keyboard->focusUp();
  else if (_input.isHolded(BtnID::BTN_DOWN))
    _keyboard->focusDown();
  else if (_input.isHolded(BtnID::BTN_LEFT))
    _keyboard->focusLeft();
  else if (_input.isHolded(BtnID::BTN_RIGHT))
    _keyboard->focusRight();
  else if (_input.isReleased(BtnID::BTN_BACK))
    _input_box->removeLastChar();
  else if (_input.isReleased(BtnID::BTN_OK))
  {
    const String value = _keyboard->getCurrBtnTxt();
    if (_input_box->getText().length() < MAX_POINT_NAME_LENGTH && value.length() == 1 &&
        ((value[0] >= 'a' && value[0] <= 'z') || (value[0] >= '0' && value[0] <= '9') ||
         value[0] == '.' || value[0] == '_' || value[0] == '-'))
      _input_box->addChars(value.c_str());
  }
}

void MapContext::showPoints()
{
  FixedMenu* menu = createMenu();
  for (size_t i = 0; i < _points.size(); ++i)
    addMenuItem(menu, static_cast<uint16_t>(i + 1), _points[i].name);
  _state_handler = &MapContext::handlePoints;
}

void MapContext::handlePoints()
{
  if (_input.isHolded(BtnID::BTN_UP))
    _menu->focusUp();
  else if (_input.isHolded(BtnID::BTN_DOWN))
    _menu->focusDown();
  else if (_input.isReleased(BtnID::BTN_BACK))
    showMenu();
  else if (_input.isReleased(BtnID::BTN_OK))
  {
    const uint16_t id = _menu->getCurrItemID();
    if (id > 0 && id <= _points.size())
    {
      _selected_point = id - 1;
      showPointActions();
    }
  }
}

void MapContext::showPointActions()
{
  FixedMenu* menu = createMenu();
  addMenuItem(menu, 1, "Перейти до точки");
  addMenuItem(menu, 2, "Видалити точку");
  addMenuItem(menu, 3, "Назад");
  _state_handler = &MapContext::handlePointActions;
}

void MapContext::handlePointActions()
{
  if (_input.isHolded(BtnID::BTN_UP))
    _menu->focusUp();
  else if (_input.isHolded(BtnID::BTN_DOWN))
    _menu->focusDown();
  else if (_input.isReleased(BtnID::BTN_BACK))
    showPoints();
  else if (_input.isReleased(BtnID::BTN_OK))
  {
    const uint16_t id = _menu->getCurrItemID();
    if (id == 1)
    {
      const MapWidget::Point& point = _points[_selected_point];
      if (!_controller.setViewportCenter(point.x, point.y))
        showToast("Не вдалося перейти до точки");
      showMap();
    }
    else if (id == 2)
      showPointDeleteConfirmation();
    else if (id == 3)
      showPoints();
  }
}

void MapContext::showPointDeleteConfirmation()
{
  FixedMenu* menu = createMenu();
  String text = "Видалити: ";
  text += _points[_selected_point].name;
  addMenuItem(menu, 1, text);
  addMenuItem(menu, 2, "Скасувати");
  menu->setCurrFocusPos(1);
  _state_handler = &MapContext::handlePointDeleteConfirmation;
}

void MapContext::handlePointDeleteConfirmation()
{
  if (_input.isHolded(BtnID::BTN_UP))
    _menu->focusUp();
  else if (_input.isHolded(BtnID::BTN_DOWN))
    _menu->focusDown();
  else if (_input.isReleased(BtnID::BTN_BACK))
    showPointActions();
  else if (_input.isReleased(BtnID::BTN_OK))
  {
    if (_menu->getCurrItemID() == 1)
    {
      if (!SettingsManager::remove(pointFilename(_points[_selected_point].id), POINTS_SETTINGS_DIR))
      {
        showToast("Не вдалося видалити точку");
        return;
      }
      _points.erase(_points.begin() + _selected_point);
      if (_points.empty())
        showMenu();
      else
        showPoints();
      showToast("Точку видалено");
    }
    else
      showPointActions();
  }
}

void MapContext::showCoordinateInput(bool longitude)
{
  _editing_longitude = longitude;
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);
  _map_widget = nullptr;
  _header = nullptr;
  _zoom_label = nullptr;
  _footer = nullptr;
  _menu = nullptr;

  Label* title = new Label(ID_HEADER);
  title->setWidth(UI_WIDTH);
  title->setHeight(HEADER_HEIGHT);
  title->setText(longitude ? "Довгота: -180 .. 180" : "Широта: -85.051 .. 85.051");
  title->setTextColor(THEME_TEXT);
  title->setBackColor(COLOR_MAIN_BACK);
  layout->addWidget(title);

  _input_box = new TextBox(ID_INPUT);
  _input_box->setHintColor(THEME_INPUT_HINT);
  _input_box->setPos(4, HEADER_HEIGHT);
  _input_box->setWidth(UI_WIDTH - 8);
  _input_box->setHeight(32);
  _input_box->setBackColor(THEME_INPUT_BACK);
  _input_box->setTextColor(THEME_INPUT_TEXT);
  _input_box->setHint("Наприклад: 50.4501");
  layout->addWidget(_input_box);

  _keyboard = WidgetCreator::getStandardEnKeyboard(ID_KEYBOARD);
  _keyboard->setPos(0, HEADER_HEIGHT + 34);
  layout->addWidget(_keyboard);

  Label* hint = new Label(ID_HINT);
  hint->setPos(0, UI_HEIGHT - FOOTER_HEIGHT);
  hint->setWidth(UI_WIDTH);
  hint->setHeight(FOOTER_HEIGHT);
  hint->setBackColor(COLOR_MAIN_BACK);
  hint->setTextColor(THEME_TEXT);
  hint->setText("OK: символ, утримати OK: далі; BACK: стерти/вихід");
  hint->setAutoscroll(true);
  layout->addWidget(hint);
  _state_handler = &MapContext::handleCoordinateInput;
}

bool MapContext::parseCoordinate(const String& text, float& result) const
{
  if (text.isEmpty())
    return false;
  char* end = nullptr;
  const float value = strtof(text.c_str(), &end);
  if (end == text.c_str() || *end != '\0' || !std::isfinite(value))
    return false;
  result = value;
  return true;
}

void MapContext::handleCoordinateInput()
{
  if (_input.isPressed(BtnID::BTN_BACK))
    showMenu();
  else if (_input.isPressed(BtnID::BTN_OK))
  {
    float value = 0.0f;
    const String text = _input_box->getText();
    if (!parseCoordinate(text, value))
    {
      showToast("Некоректне число");
      return;
    }
    if (!_editing_longitude)
    {
      if (value < -85.05112878f || value > 85.05112878f)
      {
        showToast("Некоректна широта");
        return;
      }
      _latitude_input = text;
      showCoordinateInput(true);
      return;
    }
    float latitude = 0.0f;
    if (!parseCoordinate(_latitude_input, latitude) || !_controller.setPosition(latitude, value))
    {
      showToast("Некоректна довгота");
      return;
    }
    _gps_enabled = false;
    _gps_fix_active = false;
    _gps_active = false;
    _satellites_used = 0;
    _gps_service.end();
    uint8_t ccpu_cmd_data[2]{CCPU_CMD_PIN_OFF, CH_PIN_MIC_PWR};
    if (!_ccpu.sendCmd(ccpu_cmd_data, sizeof(ccpu_cmd_data)))
      showToast("Не вдалося вимкнути живлення GPS");
    _controller.followPosition();
    showMap();
  }
  else if (_input.isHolded(BtnID::BTN_UP))
    _keyboard->focusUp();
  else if (_input.isHolded(BtnID::BTN_DOWN))
    _keyboard->focusDown();
  else if (_input.isHolded(BtnID::BTN_LEFT))
    _keyboard->focusLeft();
  else if (_input.isHolded(BtnID::BTN_RIGHT))
    _keyboard->focusRight();
  else if (_input.isReleased(BtnID::BTN_BACK))
    _input_box->removeLastChar();
  else if (_input.isReleased(BtnID::BTN_OK))
  {
    const String value = _keyboard->getCurrBtnTxt();
    if (_input_box->getText().length() < MAX_COORD_LENGTH && value.length() == 1 &&
        ((value[0] >= '0' && value[0] <= '9') || value[0] == '-' || value[0] == '.'))
      _input_box->addChars(value.c_str());
  }
}

void MapContext::showMessage(const char* text)
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);
  _map_widget = nullptr;
  _header = nullptr;
  _zoom_label = nullptr;
  _footer = nullptr;
  _menu = nullptr;
  _input_box = nullptr;
  _keyboard = nullptr;
  Label* label = WidgetCreator::getStatusMsgLable(ID_HEADER, text);
  layout->addWidget(label);
  _state_handler = &MapContext::handleMessage;
}

void MapContext::showTime()
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);
  _map_widget = nullptr;
  _header = nullptr;
  _zoom_label = nullptr;
  _footer = nullptr;
  _menu = nullptr;
  _input_box = nullptr;
  _keyboard = nullptr;

  _date_label = new Label(ID_HEADER);
  _date_label->setPos(0, UI_HEIGHT / 2 + 8);
  _date_label->setWidth(UI_WIDTH);
  _date_label->setHeight(40);
  _date_label->setTextSize(2);
  _date_label->setAlign(IWidget::ALIGN_CENTER);
  _date_label->setGravity(IWidget::GRAVITY_CENTER);
  _date_label->setBackColor(COLOR_MAIN_BACK);
  _date_label->setTextColor(THEME_TEXT);
  layout->addWidget(_date_label);

  _time_label = new Label(ID_INPUT);
  _time_label->setPos(0, UI_HEIGHT / 2 - 48);
  _time_label->setWidth(UI_WIDTH);
  _time_label->setHeight(56);
  _time_label->setTextSize(3);
  _time_label->setAlign(IWidget::ALIGN_CENTER);
  _time_label->setGravity(IWidget::GRAVITY_CENTER);
  _time_label->setBackColor(COLOR_MAIN_BACK);
  _time_label->setTextColor(THEME_TEXT);
  layout->addWidget(_time_label);

  _summer_time_label = new Label(ID_HINT);
  _summer_time_label->setPos(0, UI_HEIGHT - FOOTER_HEIGHT - 40);
  _summer_time_label->setWidth(UI_WIDTH);
  _summer_time_label->setHeight(32);
  _summer_time_label->setBackColor(COLOR_MAIN_BACK);
  _summer_time_label->setTextColor(THEME_TEXT);
  _summer_time_label->setAlign(IWidget::ALIGN_CENTER);
  _summer_time_label->setGravity(IWidget::GRAVITY_CENTER);
  layout->addWidget(_summer_time_label);

  Label* hint = new Label(ID_ZOOM);
  hint->setPos(0, UI_HEIGHT - FOOTER_HEIGHT);
  hint->setWidth(UI_WIDTH);
  hint->setHeight(FOOTER_HEIGHT);
  hint->setBackColor(COLOR_MAIN_BACK);
  hint->setTextColor(THEME_TEXT);
  hint->setAlign(IWidget::ALIGN_CENTER);
  hint->setGravity(IWidget::GRAVITY_CENTER);
  hint->setText("OK: змінити  BACK: назад");
  layout->addWidget(hint);

  _state_handler = &MapContext::handleTime;
  updateTime();
}

void MapContext::handleTime()
{
  if (_input.isReleased(BtnID::BTN_BACK))
  {
    showMenu();
    return;
  }
  if (_input.isReleased(BtnID::BTN_OK))
  {
    const bool next = !_summer_time;
    if (SettingsManager::set(SUMMER_TIME_SETTING, next ? "1" : "0", MAP_SETTINGS_DIR))
      _summer_time = next;
    else
      showToast("Не вдалося зберегти налаштування");
  }
  updateTime();
}

void MapContext::updateTime()
{
  const String setting = _summer_time ? "Літній час: увімкнено" : "Літній час: вимкнено";
  if (_summer_time_label->getText() != setting)
    _summer_time_label->setText(setting);

  GpsFix fix;
  const bool has_fix = _gps_enabled && _gps_service.getFix(fix);
  const unsigned long now = millis();
  String date_text = "Дані відсутні";
  String time_text;
  if (has_fix && fix.valid && fix.date_time.valid &&
      now - fix.updated_at <= GPS_FIX_MAX_AGE && now - fix.date_time.updated_at <= GPS_FIX_MAX_AGE)
  {
    GpsDateTime local = fix.date_time;
    local.hour += UTC_OFFSET_HOURS + (_summer_time ? 1 : 0);
    if (local.hour >= 24)
    {
      local.hour -= 24;
      const bool leap = local.year % 4 == 0 && (local.year % 100 != 0 || local.year % 400 == 0);
      const uint8_t max_day = DAYS_IN_MONTH[local.month - 1] + (local.month == 2 && leap ? 1 : 0);
      if (++local.day > max_day)
      {
        local.day = 1;
        if (++local.month > 12)
        {
          local.month = 1;
          ++local.year;
        }
      }
    }
    char formatted[16];
    snprintf(formatted, sizeof(formatted), "%02u.%02u.%04u", static_cast<unsigned int>(local.day),
             static_cast<unsigned int>(local.month), static_cast<unsigned int>(local.year));
    date_text = formatted;
    snprintf(formatted, sizeof(formatted), "%02u:%02u:%02u", static_cast<unsigned int>(local.hour),
             static_cast<unsigned int>(local.minute), static_cast<unsigned int>(local.second));
    time_text = formatted;
  }
  if (_date_label->getText() != date_text)
    _date_label->setText(date_text);
  if (_time_label->getText() != time_text)
    _time_label->setText(time_text);
}

void MapContext::showAbout(bool from_open)
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);
  _map_widget = nullptr;
  _header = nullptr;
  _zoom_label = nullptr;
  _footer = nullptr;
  _menu = nullptr;
  _input_box = nullptr;
  _keyboard = nullptr;

  Label* label = new Label(ID_HEADER);
  label->setPos(DISPLAY_PADDING, DISPLAY_PADDING);
  label->setWidth(UI_WIDTH - DISPLAY_PADDING * 2);
  label->setHeight(UI_HEIGHT - DISPLAY_PADDING * 2);
  label->setBackColor(COLOR_MAIN_BACK);
  label->setTextColor(THEME_TEXT);
  label->setMultiline(true);
  label->setText("Дані мапи: © OpenStreetMap contributors\nЛіцензія: ODbL\nopenstreetmap.org/copyright\n\nOK або BACK: продовжити");
  layout->addWidget(label);
  _about_from_open = from_open;
  _about_started = millis();
  _state_handler = &MapContext::handleAbout;
}

void MapContext::handleAbout()
{
  if (_input.isReleased(BtnID::BTN_OK) || _input.isReleased(BtnID::BTN_BACK) ||
      (_about_from_open && millis() - _about_started >= ATTRIBUTION_DURATION))
  {
    if (_about_from_open)
    {
      _attribution_shown = true;
      showMap();
    }
    else
    {
      showMenu();
    }
  }
}

void MapContext::handleMessage()
{
  if (_input.isReleased(BtnID::BTN_OK))
    showMaps();
  else if (_input.isReleased(BtnID::BTN_BACK))
  {
    if (_generator.isOpen())
      showMenu();
    else
      openContext(new MenuContext());
  }
}
