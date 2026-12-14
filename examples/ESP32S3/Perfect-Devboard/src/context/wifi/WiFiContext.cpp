#include "WiFiContext.h"

#include "../WidgetCreator.h"
#include "./res/ico_connect.h"
#include "context/menu/MenuContext.h"
#include "manager/SettingsManager.h"
#include "widget/layout/EmptyLayout.h"
#include "widget/menu/item/ToggleItem.h"
#include "widget/toggle/ToggleSwitch.h"

static const char STR_TRANSMITTER_STATE[] = "Стан модуля WiFi";
static const char STR_START_SCAN[] = "Розпочато сканування";
static const char STR_START_SCAN_ERR[] = "Помилка сканування";
static const char STR_WIFI_BUSY[] = "Модуль зайнятий";
static const char STR_DISCONNECT[] = "Від'єднатися";
static const char STR_FORGET[] = "Забути";
static const char STR_CONNECTING[] = "З'єднання...";
static const char STR_CONNECT_ERR[] = "Помилка з'єднання";
static const char STR_SAVE_PASSWORD_ERR[] = "Не вдалося зберегти пароль WiFi";
static const char STR_SETTING_ENABLED[] = "1";
static const char STR_POST_FAILED[] = "Не вдалося передати подію WiFi до контексту";
static const char STR_SAVE_LAST_SSID_FAILED[] = "Не вдалося зберегти останню мережу WiFi";

WiFiContext::WiFiContext()
{
  setCpuFrequency(FREQ_MAX);

  if (!_fs.isMounted())
  {
    showSDErrTmpl();
    return;
  }

  showMainTmpl();
}

bool WiFiContext::loop()
{
  return true;
}

WiFiContext::Action WiFiContext::readAction()
{
  if (_input.isReleased(BtnID::BTN_UP))
    return Action::UP;
  if (_input.isReleased(BtnID::BTN_DOWN))
    return Action::DOWN;
  if (_input.isReleased(BtnID::BTN_LEFT))
    return Action::LEFT;
  if (_input.isReleased(BtnID::BTN_RIGHT))
    return Action::RIGHT;
  if (_input.isReleased(BtnID::BTN_OK))
    return Action::SELECT;
  if (_input.isPressed(BtnID::BTN_OK))
    return Action::CONFIRM;
  if (_input.isPressed(BtnID::BTN_UP))
    return Action::TOGGLE_CASE;
  if (_input.isReleased(BtnID::BTN_BACK))
    return Action::BACK;
  if (_input.isPressed(BtnID::BTN_BACK))
    return Action::EXIT;

  return Action::NONE;
}

void WiFiContext::update()
{
  (this->*_state_handler)();
}

void WiFiContext::selectNetwork()
{
  const uint16_t item_id = _main_menu->getCurrItemID();

  if (item_id == ID_ITEM_WIFI_STATE)
  {
    toggleWiFi();
  }
  else if (item_id != ID_ITEM_CUR_NET)
  {
    const String ssid = _main_menu->getCurrItemText();
    connectToSSID(ssid);
  }
}

void WiFiContext::leaveWiFi()
{
  // TODO: WiFiManager копіює callback і аргумент перед викликом поза своїм блокуванням.
  // Якщо подія вже отримала цей вказівник, скасування реєстрації не чекає її завершення:
  // після знищення контексту callback може звернутися до звільненої пам'яті.
  // Потрібен узгоджений механізм очікування активних callback у WiFiManager;
  // локально не виправлено, бо це змінює контракт синхронізації між класами.
  _wifi.onScanComplete(nullptr, nullptr);
  _wifi.onConnectComplete(nullptr, nullptr);
  openContext(new MenuContext());
}

void WiFiContext::handleMain()
{
  switch (readAction())
  {
    case Action::UP:
      _main_menu->focusUp();
      break;
    case Action::DOWN:
      _main_menu->focusDown();
      break;
    case Action::SELECT:
      selectNetwork();
      break;
    case Action::CONFIRM:
      showContextMenuTmpl();
      break;
    case Action::BACK:
      leaveWiFi();
      break;
    case Action::EXIT:
      leaveWiFi();
      break;
    default:
      break;
  }
}

void WiFiContext::handleMenu()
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
      handleContextSelection();
      break;
    case Action::BACK:
      hideContextMenu();
      break;
    case Action::EXIT:
      hideContextMenu();
      break;
    default:
      break;
  }
}

void WiFiContext::handlePassword()
{
  switch (readAction())
  {
    case Action::UP:
      _keyboard->focusUp();
      break;
    case Action::DOWN:
      _keyboard->focusDown();
      break;
    case Action::LEFT:
      _keyboard->focusLeft();
      break;
    case Action::RIGHT:
      _keyboard->focusRight();
      break;
    case Action::SELECT:
      _input_keyboard.press(*_keyboard, *_pwd_txt);
      break;
    case Action::CONFIRM:
      savePressed();
      break;
    case Action::TOGGLE_CASE:
      _input_keyboard.toggleCase(_keyboard);
      break;
    case Action::BACK:
      _pwd_txt->removeLastChar();
      break;
    case Action::EXIT:
      showMainTmpl();
      break;
    default:
      break;
  }
}

void WiFiContext::handleStorageError()
{
  if (readAction() == Action::BACK)
    leaveWiFi();
}

void WiFiContext::showSDErrTmpl()
{
  _state_handler = &WiFiContext::handleStorageError;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);
  layout->addWidget(WidgetCreator::getStatusMsgLable(ID_ERR_LBL, STR_SD_ERR));
}

void WiFiContext::showMainTmpl()
{
  _scan_list_pending = false;
  _state_handler = &WiFiContext::handleMain;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  _main_menu = new FixedMenu(ID_MAIN_MENU);
  layout->addWidget(_main_menu);
  _main_menu->setBackColor(COLOR_MENU_ITEM);
  _main_menu->setWidth(UI_WIDTH);
  _main_menu->setHeight(UI_HEIGHT);
  _main_menu->setItemHeight(40);
  _main_menu->setLooped(true);

  ToggleItem* wifi_state_item = new ToggleItem(ID_ITEM_WIFI_STATE);
  wifi_state_item->setBackColor(COLOR_MENU_ITEM);
  _main_menu->addItem(wifi_state_item);
  wifi_state_item->setFocusBorderColor(THEME_FOCUS_BORDER);
  wifi_state_item->setFocusBackColor(COLOR_FOCUS_BACK);
  wifi_state_item->setChangingBorder(true);
  wifi_state_item->setChangingBack(true);

  Label* wifi_state_lbl = WidgetCreator::getItemLabel(STR_TRANSMITTER_STATE, font_10x20);
  wifi_state_item->setLabel(wifi_state_lbl);

  ToggleSwitch* wifi_state_toggle = new ToggleSwitch(1);
  wifi_state_toggle->setLeverColor(THEME_TOGGLE_LEVER);
  wifi_state_toggle->setOnColor(THEME_TOGGLE_ON);
  wifi_state_toggle->setOffColor(THEME_TOGGLE_OFF);
  wifi_state_item->setToggle(wifi_state_toggle);
  wifi_state_toggle->setWidth(40);
  wifi_state_toggle->setHeight(20);
  wifi_state_toggle->setCornerRadius(7);

  if (_wifi.isEnabled())
  {
    addCurrSSIDItem();
    wifi_state_toggle->setOn(true);
    scanSSIDs();
  }
  else
  {
    wifi_state_toggle->setOn(false);
  }
}

void WiFiContext::showEnterPwdTmpl()
{
  _state_handler = &WiFiContext::handlePassword;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  _pwd_txt = new TextBox(ID_PWD_TXT);
  _pwd_txt->setHintColor(THEME_INPUT_HINT);
  layout->addWidget(_pwd_txt);
  _pwd_txt->setHPadding(5);
  _pwd_txt->setWidth(UI_WIDTH - 10);
  _pwd_txt->setHeight(40);
  _pwd_txt->setBackColor(THEME_INPUT_BACK);
  _pwd_txt->setTextColor(THEME_INPUT_TEXT);
  _pwd_txt->setTextSize(2);
  _pwd_txt->setPos(5, 0);
  _pwd_txt->setCornerRadius(3);

  _keyboard = _input_keyboard.createDialog(ID_KEYBOARD);
  layout->addWidget(_keyboard);
}

void WiFiContext::addCurrSSIDItem()
{
  if (!_wifi.isConnected())
    return;

  const String ssid_name = _wifi.getSSID();

  MenuItem* cur_net_item = WidgetCreator::getMenuItem(ID_ITEM_CUR_NET);
  _main_menu->addItem(cur_net_item);

  Image* conn_ico = new Image(1);
  cur_net_item->setImage(conn_ico);
  conn_ico->setWidth(16);
  conn_ico->setHeight(16);
  conn_ico->setCornerRadius(1);
  conn_ico->setTransparent(true);
  conn_ico->setSrc(ICO_CONNECT);

  Label* conn_lbl = WidgetCreator::getItemLabel(ssid_name.c_str(), font_10x20);
  cur_net_item->setLabel(conn_lbl);
  conn_lbl->setAutoscrollInFocus(true);
}

void WiFiContext::toggleWiFi()
{
  ToggleItem* wifi_state_item = _main_menu->getWidgetByID(ID_ITEM_WIFI_STATE)->castTo<ToggleItem>();
  const bool was_enabled = _wifi.isEnabled();

  if (!_wifi.toggle())
  {
    showToast(STR_WIFI_BUSY, TOAST_LENGTH_SHORT);
  }
  else if (!_wifi.isEnabled())
  {
    if (!was_enabled)
    {
      showToast(STR_FAIL, TOAST_LENGTH_SHORT);
    }
    else
    {
      wifi_state_item->setOn(false);
      clearSSIDList();
    }
  }
  else
  {
    wifi_state_item->setOn(true);
    scanSSIDs();
  }
}

void WiFiContext::handleContextSelection()
{
  const uint16_t item_id = _context_menu->getCurrItemID();
  if (item_id == ID_ITEM_DISCONN)
  {
    _wifi.disconnect();
    clearSSIDList();
    hideContextMenu();
    scanSSIDs();
  }
  else if (item_id == ID_ITEM_FORGET)
  {
    if (!_wifi.forgetSSID(_main_menu->getCurrItemText()))
      showToast(STR_FAIL);
    else
      showToast(STR_SUCCESS);

    hideContextMenu();
  }
}

void WiFiContext::showContextMenuTmpl()
{
  const uint16_t item_id = _main_menu->getCurrItemID();
  if (item_id == ID_ITEM_WIFI_STATE)
    return;

  _context_menu = WidgetCreator::getContextMenu(ID_CTX_MENU);

  if (item_id == ID_ITEM_CUR_NET)
  {
    const String ip = _wifi.getIP();

    MenuItem* ip_item = WidgetCreator::getMenuItem(ID_ITEM_IP);
    _context_menu->addItem(ip_item);
    Label* ip_lbl = WidgetCreator::getItemLabel(ip.c_str());
    ip_item->setLabel(ip_lbl);
    ip_lbl->setFullAutoscroll(false);

    MenuItem* disconn_item = WidgetCreator::getMenuItem(ID_ITEM_DISCONN);
    _context_menu->addItem(disconn_item);
    Label* disconn_lbl = WidgetCreator::getItemLabel(STR_DISCONNECT);
    disconn_item->setLabel(disconn_lbl);
  }

  if (_wifi.hasKnownSSID(_main_menu->getCurrItemText()))
  {
    MenuItem* forget_item = WidgetCreator::getMenuItem(ID_ITEM_FORGET);
    _context_menu->addItem(forget_item);

    Label* forget_lbl = WidgetCreator::getItemLabel(STR_FORGET);
    forget_item->setLabel(forget_lbl);
  }

  if (_context_menu->getSize() == 0)
  {
    delete _context_menu;
  }
  else
  {
    _main_menu->disable();
    _state_handler = &WiFiContext::handleMenu;
    getLayout()->addWidget(_context_menu);
    _context_menu->setHeight(_context_menu->getItemHeight() * _context_menu->getSize() + 4);
    _context_menu->setPos(UI_WIDTH - _context_menu->getWidth(), UI_HEIGHT - _context_menu->getHeight());
  }
}

void WiFiContext::hideContextMenu()
{
  if (_state_handler != &WiFiContext::handleMenu)
    return;

  _state_handler = &WiFiContext::handleMain;
  getLayout()->delWidgetByID(ID_CTX_MENU);
  _main_menu->enable();
  if (_scan_list_pending)
  {
    _scan_list_pending = false;
    updateSSIDList(true);
  }
}

void WiFiContext::savePressed()
{
  if (_wifi.isBusy())
  {
    showToast(STR_WIFI_BUSY, TOAST_LENGTH_SHORT);
    return;
  }

  const String password = _pwd_txt->getText();
  _wifi.onConnectComplete(
      [password](void* arg, const String& ssid, wl_status_t status)
      {
        WiFiContext* self = static_cast<WiFiContext*>(arg);
        if (!self->post([self, ssid, status, password]()
                        { self->handleConnectionResult(ssid, status, &password); }))
          log_e("%s", STR_POST_FAILED);
      },
      this);

  if (!_wifi.tryConnectTo(_sel_ssid, password))
    showToast(STR_FAIL, TOAST_LENGTH_SHORT);
  else
    showToast(STR_CONNECTING, TOAST_LENGTH_SHORT);
}

void WiFiContext::scanSSIDs()
{
  _wifi.onScanComplete(scanCompleteHandler, this);
  if (!_wifi.startScan())
    showToast(STR_START_SCAN_ERR, TOAST_LENGTH_SHORT);
  else
    showToast(STR_START_SCAN, TOAST_LENGTH_SHORT);
}

void WiFiContext::clearSSIDList()
{
  ToggleItem* wifi_state_item = _main_menu->getWidgetByID(ID_ITEM_WIFI_STATE)->castTo<ToggleItem>();
  ToggleItem* toggle_copy = wifi_state_item->clone(ID_ITEM_WIFI_STATE);
  _main_menu->delWidgets();
  _main_menu->addItem(toggle_copy);
}

void WiFiContext::updateSSIDList(bool without_scanning)
{
  if (!without_scanning)
  {
    if (!_wifi.isEnabled())
      return;

    _ssids = _wifi.getScanResult();
    if (_state_handler == &WiFiContext::handleMenu)
    {
      _scan_list_pending = true;
      return;
    }
    if (_state_handler == &WiFiContext::handlePassword)
      return;
  }

  if (_state_handler != &WiFiContext::handleMain)
  {
    showMainTmpl();
    return;
  }

  clearSSIDList();

  addCurrSSIDItem();

  const bool is_connected = _wifi.isConnected();
  bool current_skipped = false;
  const String current_ssid = _wifi.getSSID();

  uint16_t item_id = ID_ITEM_CUR_NET + 1;
  for (const String& ssid : _ssids)
  {
    if (!current_skipped && is_connected && ssid.equals(current_ssid))
    {
      current_skipped = true;
      continue;
    }

    MenuItem* item = WidgetCreator::getMenuItem(item_id);
    _main_menu->addItem(item);

    Label* item_lbl = WidgetCreator::getItemLabel(ssid.c_str(), font_10x20);
    item->setLabel(item_lbl);
    ++item_id;
  }
}

void WiFiContext::scanCompleteHandler(void* arg)
{
  WiFiContext* self = static_cast<WiFiContext*>(arg);
  if (!self->post([self]()
                  { self->updateSSIDList(); }))
    log_e("%s", STR_POST_FAILED);
}

void WiFiContext::connectToSSID(const String& ssid)
{
  // TODO: SSID з ефіру використовується WiFiManager як ім'я файла без перевірки компонентів шляху.
  // Мережа з "/" або "../" у назві може залежно від файлової системи спрямувати читання,
  // запис чи видалення за межі каталогу Wi-Fi і пошкодити інші дані.
  // Потрібна безпечна схема кодування SSID та міграція збережених записів у WiFiManager;
  // локальна заборона змінить підтримувані назви й не захистить інших його користувачів.
  if (_wifi.isBusy())
  {
    showToast(STR_WIFI_BUSY, TOAST_LENGTH_SHORT);
    return;
  }

  if (!_wifi.hasKnownSSID(ssid))
  {
    _sel_ssid = ssid;
    showEnterPwdTmpl();
  }
  else
  {
    _wifi.onConnectComplete(connDoneHandler, this);

    if (!_wifi.tryConnectToKnown(ssid))
      showToast(STR_FAIL, TOAST_LENGTH_SHORT);
    else
      showToast(STR_CONNECTING, TOAST_LENGTH_SHORT);
  }
}

void WiFiContext::connDoneHandler(void* arg, const String& ssid, wl_status_t conn_status)
{
  WiFiContext* self = static_cast<WiFiContext*>(arg);
  if (!self->post([self, ssid, conn_status]()
                  { self->handleConnectionResult(ssid, conn_status, nullptr); }))
    log_e("%s", STR_POST_FAILED);
}

void WiFiContext::handleConnectionResult(const String& ssid, wl_status_t status, const String* password)
{
  if (status != WL_CONNECTED)
  {
    showToast(STR_CONNECT_ERR, TOAST_LENGTH_LONG);
    return;
  }

  // TODO: WiFiManager не відрізняє відкриту мережу від відсутнього запису та не записує порожній пароль.
  // Потрібен узгоджений формат збереження; інакше після перезапуску мережа не буде відомою.
  if (password && (password->isEmpty() || !_wifi.saveSSID(ssid, *password)))
    showToast(STR_SAVE_PASSWORD_ERR, TOAST_LENGTH_LONG);
  else
  {
    if (SettingsManager::get(STR_PREF_WIFI_AUTOCONNECT, STR_WIFI_SUBDIR).equals(STR_SETTING_ENABLED) &&
        !SettingsManager::set(STR_PREF_WIFI_LAST_SSID, ssid, STR_WIFI_SUBDIR))
      log_e("%s", STR_SAVE_LAST_SSID_FAILED);

    showToast(STR_SUCCESS, TOAST_LENGTH_SHORT);
  }

  updateSSIDList(true);
}
