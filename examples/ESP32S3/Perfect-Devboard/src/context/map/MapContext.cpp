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
#include "manager/UsbManager.h"

static constexpr char MAP_TITLE[] = "Мапа";
static constexpr char MAP_SETTINGS_DIR[] = "map";
static constexpr char SUMMER_TIME_SETTING[] = "summer_time";
static constexpr char CROSSHAIR_SETTING[] = "crosshair";
static constexpr char POINTS_SETTINGS_DIR[] = "map/points";
static constexpr char POINT_NAME_CHARS[] = "abcdefghijklmnopqrstuvwxyz0123456789._-";
static constexpr char COORDINATE_CHARS[] = "0123456789.-";
static constexpr char POINT_INPUT_TITLE[] = "Назва точки (латиниця)";
static constexpr char POINT_INPUT_HINT[] = "Наприклад: home";
static constexpr char POINT_CONTROLS_HINT[] = "OK: символ, утримати OK: зберегти; BACK: стерти/вихід";
static constexpr char LONGITUDE_INPUT_TITLE[] = "Довгота: -180 .. 180";
static constexpr char LATITUDE_INPUT_TITLE[] = "Широта: -85.051 .. 85.051";
static constexpr char COORDINATE_INPUT_HINT[] = "Наприклад: 50.4501";
static constexpr char COORDINATE_CONTROLS_HINT[] = "OK: символ, утримати OK: далі; BACK: стерти/вихід";
static constexpr char MAP_EXTENSION[] = ".pmtiles";
static constexpr char GPS_POWER_ON_ERROR[] = "Не вдалося увімкнути живлення GPS";
static constexpr char GPS_POWER_OFF_ERROR[] = "Не вдалося вимкнути живлення GPS";
static constexpr char GPS_START_ERROR[] = "Не вдалося запустити GPS";
static constexpr char GPS_UNAVAILABLE[] = "GPS недоступний";
static constexpr char MAP_CARD_READ_ERROR[] = "Не вдалося прочитати карту пам'яті";
static constexpr char MAP_DIRECTORY_READ_ERROR[] = "Помилка читання каталогу";
static constexpr char MAP_DIRECTORY_OPEN_ERROR[] = "Не вдалося відкрити каталог мап";
static constexpr char MAP_DIRECTORY_SAVE_ERROR[] = "Не вдалося зберегти каталог мап";
static constexpr char MAP_SETTINGS_SAVE_ERROR[] = "Не вдалося зберегти налаштування";
static constexpr char MAP_POINTS_LOAD_ERROR[] = "Не вдалося завантажити точки";
static constexpr char MAP_POINTS_UNAVAILABLE[] = "Точки недоступні";
static constexpr char MAP_POINTS_LIMIT[] = "Досягнуто ліміт точок";
static constexpr char MAP_POINT_SAVE_ERROR[] = "Не вдалося зберегти точку";
static constexpr char MAP_CURRENT_MARKER[] = "* ";
static constexpr char MAP_LAYER_VISIBLE[] = "[+] ";
static constexpr char MAP_LAYER_HIDDEN[] = "[-] ";
static constexpr char MAP_POINT_PREFIX[] = "point_";
static constexpr char MAP_LINE_END[] = "\n";
static constexpr char MAP_COORDINATE_SEPARATOR[] = ", ";
static constexpr char MAP_COORDINATES_UNSET[] = "Координати не задано";
static constexpr char MAP_GPS_SIGNAL_LOST[] = "GPS: сигнал втрачено";
static constexpr char MAP_GPS_OUTSIDE[] = "GPS: координати поза межами мапи";
static constexpr char MAP_DISPLAY_POWER_OFF_ERROR[] = "Не вдалося вимкнути дисплей";
static constexpr char MAP_SATELLITES_PREFIX[] = "S";
static constexpr char MAP_ZOOM_PREFIX[] = "Z";
static constexpr char MAP_MENU_FOLLOW[] = "До позиції";
static constexpr char MAP_MENU_ZOOM_IN[] = "Масштаб +";
static constexpr char MAP_MENU_ZOOM_OUT[] = "Масштаб -";
static constexpr char MAP_MENU_COORDINATES[] = "Ввести координати";
static constexpr char MAP_MENU_MAPS[] = "Вибрати мапу";
static constexpr char MAP_MENU_LAYERS[] = "Шари мапи";
static constexpr char MAP_MENU_GPS_ON[] = "GPS: увімкнено";
static constexpr char MAP_MENU_GPS_OFF[] = "GPS: вимкнено";
static constexpr char MAP_MENU_TIME[] = "Дата і час";
static constexpr char MAP_MENU_ADD_POINT[] = "Додати точку";
static constexpr char MAP_MENU_POINTS[] = "Мої точки";
static constexpr char MAP_MENU_CROSSHAIR_ON[] = "Хрестик: увімкнено";
static constexpr char MAP_MENU_CROSSHAIR_OFF[] = "Хрестик: вимкнено";
static constexpr char MAP_MENU_ABOUT[] = "Про мапу";
static constexpr char MAP_MENU_BACK[] = "Назад до мапи";
static constexpr char MAP_POSITION_UNSET[] = "Позицію не задано";
static constexpr char MAP_ZOOM_MAXIMUM[] = "Максимальний масштаб";
static constexpr char MAP_ZOOM_MINIMUM[] = "Мінімальний масштаб";
static constexpr char MAP_POINTS_EMPTY[] = "Немає збережених точок";
static constexpr char MAP_PREVIOUS_PAGE_LABEL[] = "Попередня сторінка";
static constexpr char MAP_NEXT_PAGE_LABEL[] = "Наступна сторінка";
static constexpr char MAP_OPEN_ERROR[] = "Не вдалося відкрити мапу";
static constexpr char MAP_OPEN_ERROR_PREFIX[] = "Не вдалося відкрити мапу: ";
static constexpr char MAP_INITIAL_POSITION_ERROR_PREFIX[] = "Не вдалося визначити початкову позицію мапи: ";
static constexpr char MAP_INITIAL_ZOOM_ERROR[] = "Не вдалося встановити початковий масштаб мапи";
static constexpr char MAP_POINTS_READ_ERROR[] = "Деякі файли точок мапи не вдалося прочитати";
static constexpr char MAP_POINTS_PARTIAL[] = "Деякі точки не прочитано";
static constexpr char MAP_POINT_NAME_REQUIRED[] = "Введіть назву точки";
static constexpr char MAP_POINT_SAVED[] = "Точку збережено";
static constexpr char MAP_POINT_GOTO[] = "Перейти до точки";
static constexpr char MAP_POINT_DELETE[] = "Видалити точку";
static constexpr char MAP_POINT_GOTO_ERROR[] = "Не вдалося перейти до точки";
static constexpr char MAP_POINT_DELETE_PREFIX[] = "Видалити: ";
static constexpr char MAP_CANCEL_LABEL[] = "Скасувати";
static constexpr char MAP_POINT_DELETE_ERROR[] = "Не вдалося видалити точку";
static constexpr char MAP_POINT_DELETED[] = "Точку видалено";
static constexpr char MAP_INVALID_NUMBER[] = "Некоректне число";
static constexpr char MAP_INVALID_LATITUDE[] = "Некоректна широта";
static constexpr char MAP_INVALID_LONGITUDE[] = "Некоректна довгота";
static constexpr char MAP_TIME_CONTROLS_HINT[] = "OK: змінити  BACK: назад";
static constexpr char MAP_SUMMER_TIME_ON[] = "Літній час: увімкнено";
static constexpr char MAP_SUMMER_TIME_OFF[] = "Літній час: вимкнено";
static constexpr char MAP_DATE_UNAVAILABLE[] = "Дані відсутні";
static constexpr char MAP_DATE_FORMAT[] = "%02u.%02u.%04u";
static constexpr char MAP_TIME_FORMAT[] = "%02u:%02u:%02u";
static constexpr char MAP_ATTRIBUTION[] = "Дані мапи: © OpenStreetMap contributors\nЛіцензія: ODbL\nopenstreetmap.org/copyright\n\nOK або BACK: продовжити";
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
static constexpr float MAX_LATITUDE = 85.05112878f;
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
    showToast(GPS_POWER_ON_ERROR);
  }

  if (initializeStorage())
    showMaps();
}

bool MapContext::initializeStorage()
{
  const bool sd_mounted = _fs.isMounted(FileManager::SD_MOUNTPOINT, true);
  if (!sd_mounted && !_fs.isUsbMounted())
  {
    showNoSdCard();
    return false;
  }

  _on_usb = !sd_mounted;

  _summer_time = SettingsManager::get(SUMMER_TIME_SETTING, MAP_SETTINGS_DIR) == STR_VALUE_ONE;
  _crosshair_visible = SettingsManager::get(CROSSHAIR_SETTING, MAP_SETTINGS_DIR) != STR_VALUE_ZERO;
  _points.clear();
  _points_available = loadPoints();
  if (!_points_available)
    showToast(MAP_POINTS_LOAD_ERROR);
  if (!_storage_ready && _gps_enabled && !_gps_service.begin())
  {
    _gps_enabled = false;
    uint8_t ccpu_cmd_data[2]{CCPU_CMD_PIN_OFF, CH_PIN_MIC_PWR};
    if (!_ccpu.sendCmd(ccpu_cmd_data, sizeof(ccpu_cmd_data)))
      log_e("%s", GPS_POWER_OFF_ERROR);
    log_e("%s", GPS_START_ERROR);
    showToast(GPS_UNAVAILABLE);
  }
  _explorer.setShowHidden(SettingsManager::get(STR_PREF_SHOW_HIDDEN, STR_FILE_SETTINGS_DIR) == STR_VALUE_ONE);
  _explorer.setExtensions({MAP_EXTENSION});
  const char* root = storageRoot();
  if (_explorer.setRoot(root) != FileExplorer::OK)
  {
    showMessage(MAP_CARD_READ_ERROR);
    return false;
  }
  const String last_directory = SettingsManager::get(STR_PREF_LAST_DIRECTORY, MAP_SETTINGS_DIR);
  if (!last_directory.isEmpty() && last_directory != root &&
      (!_on_usb || last_directory.startsWith(FileManager::USB_MOUNTPOINT)))
  {
    const FileExplorer::Result result = _explorer.open(last_directory);
    if (result != FileExplorer::OK && result != FileExplorer::NOT_FOUND)
      showToast(MAP_DIRECTORY_OPEN_ERROR);
  }
  _storage_ready = true;
  return true;
}

MapContext::~MapContext()
{
  _gps_service.end();
  getLayout()->delWidgets();
  _generator.close();

  uint8_t ccpu_cmd_data[2]{CCPU_CMD_PIN_OFF, CH_PIN_MIC_PWR};
  if (!_ccpu.sendCmd(ccpu_cmd_data, sizeof(ccpu_cmd_data)))
    log_e("%s", GPS_POWER_OFF_ERROR);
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

void MapContext::stopGps()
{
  _gps_enabled = false;
  _gps_fix_active = false;
  _gps_active = false;
  _satellites_used = 0;
  _gps_service.end();
  uint8_t ccpu_cmd_data[2]{CCPU_CMD_PIN_OFF, CH_PIN_MIC_PWR};
  if (!_ccpu.sendCmd(ccpu_cmd_data, sizeof(ccpu_cmd_data)))
    showToast(GPS_POWER_OFF_ERROR);
}

void MapContext::pollGps()
{
  const unsigned long now = millis();
  if (!_storage_ready || !_gps_enabled || now - _gps_last_poll < GPS_POLL_INTERVAL)
    return;

  _gps_last_poll = now;
  GpsFix fix;
  const bool has_fix = _gps_service.getFix(fix);
  const unsigned long sampled_at = millis();
  _gps_active = has_fix && fix.activity_valid && sampled_at - fix.activity_updated_at <= GPS_ACTIVITY_MAX_AGE;
  const bool valid_position = has_fix && fix.valid && sampled_at - fix.updated_at <= GPS_FIX_MAX_AGE;
  const bool satellites_valid = _gps_active && valid_position && fix.satellites_used_valid &&
      sampled_at - fix.satellites_used_updated_at <= GPS_SATELLITES_MAX_AGE;
  _satellites_used = satellites_valid ? fix.satellites_used : 0;
  if (!valid_position)
  {
    if (_gps_fix_active)
    {
      _gps_fix_active = false;
      showToast(MAP_GPS_SIGNAL_LOST);
    }
  }
  else
  {
    if (!_controller.setPosition(fix.latitude, fix.longitude) && !_gps_fix_active)
      showToast(MAP_GPS_OUTSIDE);
    _gps_fix_active = true;
  }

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
  String satellites = MAP_SATELLITES_PREFIX;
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

  String zoom = MAP_ZOOM_PREFIX;
  zoom += String(_controller.getZoom());
  if (_zoom_label->getText() != zoom)
    _zoom_label->setText(zoom);

  float latitude = 0.0f, longitude = 0.0f;
  String coordinates = MAP_COORDINATES_UNSET;
  if (_controller.getViewportCenter(latitude, longitude))
  {
    coordinates = String(latitude, 5);
    coordinates += MAP_COORDINATE_SEPARATOR;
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
  {
    _controller.pan(0, PAN_STEP);
  }
  else if (_input.isHolded(BtnID::BTN_DOWN))
  {
    _controller.pan(0, -PAN_STEP);
  }
  else if (_input.isHolded(BtnID::BTN_LEFT))
  {
    _controller.pan(PAN_STEP, 0);
  }
  else if (_input.isHolded(BtnID::BTN_RIGHT))
  {
    _controller.pan(-PAN_STEP, 0);
  }
  else if (_input.isReleased(BtnID::BTN_R_DOWN))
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
      log_e("%s", STR_DISPLAY_ON_ERROR);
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
      showToast(MAP_DISPLAY_POWER_OFF_ERROR);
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
  addMenuItem(menu, ITEM_FOLLOW, MAP_MENU_FOLLOW);
  addMenuItem(menu, ITEM_ZOOM_IN, MAP_MENU_ZOOM_IN);
  addMenuItem(menu, ITEM_ZOOM_OUT, MAP_MENU_ZOOM_OUT);
  addMenuItem(menu, ITEM_COORDINATES, MAP_MENU_COORDINATES);
  addMenuItem(menu, ITEM_MAPS, MAP_MENU_MAPS);
  addMenuItem(menu, ITEM_LAYERS, MAP_MENU_LAYERS);
  addMenuItem(menu, ITEM_GPS, _gps_enabled ? MAP_MENU_GPS_ON : MAP_MENU_GPS_OFF);
  addMenuItem(menu, ITEM_TIME, MAP_MENU_TIME);
  addMenuItem(menu, ITEM_ADD_POINT, MAP_MENU_ADD_POINT);
  addMenuItem(menu, ITEM_POINTS, MAP_MENU_POINTS);
  addMenuItem(menu, ITEM_CROSSHAIR, _crosshair_visible ? MAP_MENU_CROSSHAIR_ON : MAP_MENU_CROSSHAIR_OFF);
  addMenuItem(menu, ITEM_ABOUT, MAP_MENU_ABOUT);
  addMenuItem(menu, ITEM_BACK, MAP_MENU_BACK);
  _state_handler = &MapContext::handleMenu;
}

MapContext::MenuAction MapContext::readMenuAction()
{
  if (_input.isHolded(BtnID::BTN_UP))
    _menu->focusUp();
  else if (_input.isHolded(BtnID::BTN_DOWN))
    _menu->focusDown();
  else if (_input.isReleased(BtnID::BTN_BACK))
    return MenuAction::BACK;
  else if (_input.isReleased(BtnID::BTN_OK))
    return MenuAction::SELECT;

  return MenuAction::NONE;
}

void MapContext::handleMenu()
{
  const MenuAction action = readMenuAction();
  if (action == MenuAction::BACK)
  {
    showMap();
  }
  else if (action == MenuAction::SELECT)
  {
    switch (_menu->getCurrItemID())
    {
      case ITEM_FOLLOW:
        if (!_controller.followPosition())
          showToast(MAP_POSITION_UNSET);
        showMap();
        break;
      case ITEM_ZOOM_IN:
        if (_controller.getZoom() >= 17 || !_controller.setZoom(_controller.getZoom() + 1))
          showToast(MAP_ZOOM_MAXIMUM);
        showMap();
        break;
      case ITEM_ZOOM_OUT:
        if (_controller.getZoom() == 0 || !_controller.setZoom(_controller.getZoom() - 1))
          showToast(MAP_ZOOM_MINIMUM);
        showMap();
        break;
      case ITEM_COORDINATES:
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
          stopGps();
        }
        else
        {
          uint8_t ccpu_cmd_data[2]{CCPU_CMD_PIN_ON, CH_PIN_MIC_PWR};
          if (!_ccpu.sendCmd(ccpu_cmd_data, sizeof(ccpu_cmd_data)))
          {
            showToast(GPS_POWER_ON_ERROR);
          }
          else if (_gps_service.begin())
          {
            _gps_enabled = true;
          }
          else
          {
            ccpu_cmd_data[0] = CCPU_CMD_PIN_OFF;
            if (!_ccpu.sendCmd(ccpu_cmd_data, sizeof(ccpu_cmd_data)))
              log_e("%s", GPS_POWER_OFF_ERROR);
            showToast(GPS_UNAVAILABLE);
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
        {
          showToast(MAP_POINTS_UNAVAILABLE);
        }
        else if (_points.size() >= MAX_POINTS)
        {
          showToast(MAP_POINTS_LIMIT);
        }
        else
        {
          _new_point_x = _controller.getCenterX();
          _new_point_y = _controller.getCenterY();
          showPointInput();
        }
        break;
      case ITEM_POINTS:
        if (!_points_available)
        {
          showToast(MAP_POINTS_UNAVAILABLE);
        }
        else if (_points.empty())
        {
          showToast(MAP_POINTS_EMPTY);
        }
        else
        {
          showPoints();
        }
        break;
      case ITEM_CROSSHAIR:
      {
        const uint16_t focus = _menu->getCurrFocusPos();
        const bool next = !_crosshair_visible;
        if (SettingsManager::set(CROSSHAIR_SETTING, next ? STR_VALUE_ONE : STR_VALUE_ZERO, MAP_SETTINGS_DIR))
          _crosshair_visible = next;
        else
          showToast(MAP_SETTINGS_SAVE_ERROR);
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
  if (!_fs.isMounted(storageRoot(), true))
  {
    showNoSdCard();
    return;
  }
  if (_explorer.refresh() != FileExplorer::OK)
  {
    showToast(MAP_DIRECTORY_READ_ERROR);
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
    addMenuItem(menu, MAP_PREVIOUS_PAGE_ID, MAP_PREVIOUS_PAGE_LABEL, false, true);
  if (_map_page + 1 < page_count)
    addMenuItem(menu, MAP_NEXT_PAGE_ID, MAP_NEXT_PAGE_LABEL, false, true);

  for (size_t i = 0; i < count; ++i)
  {
    const FileInfo& entry = entries[start + i];
    const String path = _explorer.getEntryPath(entry.getName());
    String label = path == _map_path ? MAP_CURRENT_MARKER : STR_EMPTY;
    label += entry.getName();
    addMenuItem(menu, static_cast<uint16_t>(i + 1), label, entry.isDir(), true);
  }
  _state_handler = &MapContext::handleMaps;
}

void MapContext::handleMaps()
{
  const MenuAction action = readMenuAction();
  if (action == MenuAction::BACK)
  {
    if (_explorer.getPath() != storageRoot())
    {
      if (_explorer.openParent() == FileExplorer::OK)
      {
        _map_page = 0;
        showMaps();
      }
      else
      {
        showToast(MAP_DIRECTORY_READ_ERROR);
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
  else if (action == MenuAction::SELECT)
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
        showToast(MAP_DIRECTORY_READ_ERROR);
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
  const MapGenerator::Result result = _generator.open(path.c_str());
  if (result != MapGenerator::Result::OK)
  {
    if (!_map_path.isEmpty() && _generator.open(_map_path.c_str()) != MapGenerator::Result::OK)
      _map_path = emptyString;
    log_e("%s%u", MAP_OPEN_ERROR_PREFIX, static_cast<unsigned int>(result));
    showToast(MAP_OPEN_ERROR);
    return false;
  }

  const uint8_t min_zoom = _generator.getMinZoom();
  const uint8_t initial_zoom = min_zoom > INITIAL_ZOOM ? min_zoom : INITIAL_ZOOM;
  const uint8_t view_zoom = _initial_zoom_set ? _controller.getZoom() : initial_zoom;
  const uint8_t tile_zoom = view_zoom > _generator.getMaxZoom() ? _generator.getMaxZoom() : view_zoom;
  float latitude = 0.0f, longitude = 0.0f;
  const MapGenerator::Result position_result = _generator.getFirstTilePosition(tile_zoom, latitude, longitude);

  if (position_result != MapGenerator::Result::OK || !_controller.setPosition(latitude, longitude))
  {
    _controller.clearPosition();
    log_e("%s%u", MAP_INITIAL_POSITION_ERROR_PREFIX, static_cast<unsigned int>(position_result));
  }
  else
  {
    _controller.followPosition();
  }

  _map_path = path;
  if (!SettingsManager::set(STR_PREF_LAST_DIRECTORY, _explorer.getPath(), MAP_SETTINGS_DIR))
    showToast(MAP_DIRECTORY_SAVE_ERROR);

  if (!_initial_zoom_set)
  {
    if (_controller.setZoom(initial_zoom))
      _initial_zoom_set = true;
    else
      log_e("%s", MAP_INITIAL_ZOOM_ERROR);
  }
  return true;
}

void MapContext::showLayers()
{
  FixedMenu* menu = createMenu();
  for (uint8_t i = 0; i < 9; ++i)
  {
    const MapController::Layer layer = static_cast<MapController::Layer>(i);
    String text = _controller.isLayerVisible(layer) ? MAP_LAYER_VISIBLE : MAP_LAYER_HIDDEN;
    text += LAYER_NAMES[i];
    addMenuItem(menu, i + 1, text);
  }
  _state_handler = &MapContext::handleLayers;
}

void MapContext::handleLayers()
{
  const MenuAction action = readMenuAction();
  if (action == MenuAction::BACK)
  {
    showMenu();
  }
  else if (action == MenuAction::SELECT)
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
  String filename = MAP_POINT_PREFIX;
  filename += String(id);
  filename += STR_TXT_EXT;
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
    path += STR_ROOT;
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
    if (contents.length() != size || !contents.endsWith(MAP_LINE_END))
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
    const size_t name_length = contents.length() - (name - contents.c_str());
    if (name_length < 2 || name_length > MAX_POINT_NAME_LENGTH + 1 || name[name_length - 1] != '\n')
    {
      invalid_point = true;
      continue;
    }
    if (strspn(name, POINT_NAME_CHARS) != name_length - 1)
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
    log_e("%s", MAP_POINTS_READ_ERROR);
    showToast(MAP_POINTS_PARTIAL);
  }
  return true;
}

void MapContext::showPointInput()
{
  showInput(POINT_INPUT_TITLE, POINT_INPUT_HINT, POINT_CONTROLS_HINT);
  _state_handler = &MapContext::handlePointInput;
}

void MapContext::showInput(const char* title_text, const char* input_hint, const char* controls_hint)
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
  title->setText(title_text);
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
  _input_box->setHint(input_hint);
  layout->addWidget(_input_box);

  _keyboard = _input_keyboard.createDialog(ID_KEYBOARD);
  _keyboard->setPos(0, HEADER_HEIGHT + 34);
  layout->addWidget(_keyboard);

  Label* hint = new Label(ID_HINT);
  hint->setPos(0, UI_HEIGHT - FOOTER_HEIGHT);
  hint->setWidth(UI_WIDTH);
  hint->setHeight(FOOTER_HEIGHT);
  hint->setBackColor(COLOR_MAIN_BACK);
  hint->setTextColor(THEME_TEXT);
  hint->setText(controls_hint);
  hint->setAutoscroll(true);
  layout->addWidget(hint);
}

void MapContext::handlePointInput()
{
  const auto action = _input_keyboard.handleDialog(*_keyboard, *_input_box, [](const String& text, const String& key)
                                                   { return text.length() < MAX_POINT_NAME_LENGTH && key.length() == 1 && strchr(POINT_NAME_CHARS, key[0]); });
  if (action == KeyboardAdapter::Action::CANCEL)
    showMenu();
  else if (action == KeyboardAdapter::Action::SUBMIT)
    savePoint();
}

void MapContext::savePoint()
{
  const String name = _input_box->getText();
  if (name.isEmpty())
  {
    showToast(MAP_POINT_NAME_REQUIRED);
    return;
  }
  const String directory = SettingsManager::getSettingsDirPath(POINTS_SETTINGS_DIR);
  if (directory.isEmpty())
  {
    showToast(MAP_POINT_SAVE_ERROR);
    return;
  }
  uint8_t id = 0;
  for (; id < MAX_POINTS; ++id)
  {
    String path = directory;
    path += STR_ROOT;
    path += pointFilename(id);
    if (!_fs.existsSilently(path.c_str()))
      break;
  }
  if (id == MAX_POINTS)
  {
    showToast(MAP_POINTS_LIMIT);
    return;
  }
  String data = String(_new_point_x);
  const String y = String(_new_point_y);
  if (data.isEmpty() || y.isEmpty() || !data.concat(',') || !data.concat(y) || !data.concat(',') ||
      !data.concat(name) || !data.concat('\n') ||
      !SettingsManager::set(pointFilename(id), data, POINTS_SETTINGS_DIR))
  {
    showToast(MAP_POINT_SAVE_ERROR);
    return;
  }
  MapWidget::Point point;
  point.x = _new_point_x;
  point.y = _new_point_y;
  point.name = name;
  point.id = id;
  _points.push_back(point);
  showMap();
  showToast(MAP_POINT_SAVED);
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
  const MenuAction action = readMenuAction();
  if (action == MenuAction::BACK)
  {
    showMenu();
  }
  else if (action == MenuAction::SELECT)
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
  addMenuItem(menu, 1, MAP_POINT_GOTO);
  addMenuItem(menu, 2, MAP_POINT_DELETE);
  addMenuItem(menu, 3, STR_BACK);
  _state_handler = &MapContext::handlePointActions;
}

void MapContext::handlePointActions()
{
  const MenuAction action = readMenuAction();
  if (action == MenuAction::BACK)
  {
    showPoints();
  }
  else if (action == MenuAction::SELECT)
  {
    const uint16_t id = _menu->getCurrItemID();
    if (id == 1)
    {
      const MapWidget::Point& point = _points[_selected_point];
      if (!_controller.setViewportCenter(point.x, point.y))
        showToast(MAP_POINT_GOTO_ERROR);
      showMap();
    }
    else if (id == 2)
    {
      showPointDeleteConfirmation();
    }
    else if (id == 3)
    {
      showPoints();
    }
  }
}

void MapContext::showPointDeleteConfirmation()
{
  FixedMenu* menu = createMenu();
  String text = MAP_POINT_DELETE_PREFIX;
  text += _points[_selected_point].name;
  addMenuItem(menu, 1, text);
  addMenuItem(menu, 2, MAP_CANCEL_LABEL);
  menu->setCurrFocusPos(1);
  _state_handler = &MapContext::handlePointDeleteConfirmation;
}

void MapContext::handlePointDeleteConfirmation()
{
  const MenuAction action = readMenuAction();
  if (action == MenuAction::BACK)
  {
    showPointActions();
  }
  else if (action == MenuAction::SELECT)
  {
    if (_menu->getCurrItemID() == 1)
    {
      if (!SettingsManager::remove(pointFilename(_points[_selected_point].id), POINTS_SETTINGS_DIR))
      {
        showToast(MAP_POINT_DELETE_ERROR);
        return;
      }
      _points.erase(_points.begin() + _selected_point);
      if (_points.empty())
        showMenu();
      else
        showPoints();
      showToast(MAP_POINT_DELETED);
    }
    else
    {
      showPointActions();
    }
  }
}

void MapContext::showCoordinateInput(bool longitude)
{
  _editing_longitude = longitude;
  showInput(longitude ? LONGITUDE_INPUT_TITLE : LATITUDE_INPUT_TITLE, COORDINATE_INPUT_HINT, COORDINATE_CONTROLS_HINT);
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
  const auto action = _input_keyboard.handleDialog(*_keyboard, *_input_box, [](const String& text, const String& key)
                                                   { return text.length() < MAX_COORD_LENGTH && key.length() == 1 && strchr(COORDINATE_CHARS, key[0]); });
  if (action == KeyboardAdapter::Action::CANCEL)
    showMenu();
  else if (action == KeyboardAdapter::Action::SUBMIT)
    applyCoordinate();
}

void MapContext::applyCoordinate()
{
  float value = 0.0f;
  const String text = _input_box->getText();
  if (!parseCoordinate(text, value))
  {
    showToast(MAP_INVALID_NUMBER);
    return;
  }
  if (!_editing_longitude)
  {
    if (value < -MAX_LATITUDE || value > MAX_LATITUDE)
    {
      showToast(MAP_INVALID_LATITUDE);
      return;
    }
    _latitude_input = value;
    showCoordinateInput(true);
    return;
  }
  if (!_controller.setPosition(_latitude_input, value))
  {
    showToast(MAP_INVALID_LONGITUDE);
    return;
  }
  stopGps();
  _controller.followPosition();
  showMap();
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
  hint->setText(MAP_TIME_CONTROLS_HINT);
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
    if (SettingsManager::set(SUMMER_TIME_SETTING, next ? STR_VALUE_ONE : STR_VALUE_ZERO, MAP_SETTINGS_DIR))
      _summer_time = next;
    else
      showToast(MAP_SETTINGS_SAVE_ERROR);
  }
  updateTime();
}

void MapContext::updateTime()
{
  const String setting = _summer_time ? MAP_SUMMER_TIME_ON : MAP_SUMMER_TIME_OFF;
  if (_summer_time_label->getText() != setting)
    _summer_time_label->setText(setting);

  GpsFix fix;
  const bool has_fix = _gps_enabled && _gps_service.getFix(fix);
  const unsigned long now = millis();
  String date_text = MAP_DATE_UNAVAILABLE;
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
    snprintf(formatted, sizeof(formatted), MAP_DATE_FORMAT, static_cast<unsigned int>(local.day),
             static_cast<unsigned int>(local.month), static_cast<unsigned int>(local.year));
    date_text = formatted;
    snprintf(formatted, sizeof(formatted), MAP_TIME_FORMAT, static_cast<unsigned int>(local.hour),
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
  label->setText(MAP_ATTRIBUTION);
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
  {
    if (_storage_ready || initializeStorage())
      showMaps();
  }
  else if (_input.isReleased(BtnID::BTN_BACK))
  {
    if (_generator.isOpen())
      showMenu();
    else
      openContext(new MenuContext());
  }
}

const char* MapContext::storageRoot() const
{
  return _on_usb ? FileManager::USB_MOUNTPOINT : STR_ROOT;
}

void MapContext::showNoSdCard()
{
  setLayout(WidgetCreator::createNoSdCardLayout(MAP_TITLE));
  _map_widget = nullptr;
  _header = nullptr;
  _zoom_label = nullptr;
  _footer = nullptr;
  _menu = nullptr;
  _input_box = nullptr;
  _keyboard = nullptr;
  _state_handler = &MapContext::handleNoSdInput;
}

void MapContext::showUsbWait()
{
  setLayout(WidgetCreator::createUsbWaitLayout());
  _map_widget = nullptr;
  _header = nullptr;
  _zoom_label = nullptr;
  _footer = nullptr;
  _menu = nullptr;
  _input_box = nullptr;
  _keyboard = nullptr;
  _state_handler = &MapContext::handleUsbWaitInput;
}

void MapContext::handleNoSdInput()
{
  if (_input.isReleased(BtnID::BTN_OK))
  {
    if (_fs.isMounted(FileManager::SD_MOUNTPOINT, true) || _fs.isUsbMounted())
    {
      if (initializeStorage())
        showMaps();
    }
    else if (_usb.enableMscHost())
    {
      if (_fs.isUsbMounted())
      {
        if (initializeStorage())
          showMaps();
      }
      else
      {
        showUsbWait();
      }
    }
    else
    {
      showToast(STR_FAIL);
    }
  }
  else if (_input.isReleased(BtnID::BTN_BACK))
  {
    if (_generator.isOpen())
      showMenu();
    else
      openContext(new MenuContext());
  }
}

void MapContext::handleUsbWaitInput()
{
  if (_fs.isUsbMounted() || (_usb.isMscDeviceConnected() && _usb.mountMsc()))
  {
    if (initializeStorage())
      showMaps();
    return;
  }

  if (_input.isReleased(BtnID::BTN_BACK))
  {
    _usb.disableMscHost();
    showNoSdCard();
  }
}
