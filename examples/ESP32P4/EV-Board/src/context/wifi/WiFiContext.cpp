#include "WiFiContext.h"

#include "res/ico_connect.h"
#include "context/WidgetCreator.h"
#include "context/menu/MenuContext.h"
#include "manager/FileManager.h"
#include "widget/keyboard/KeyboardRow.h"
#include "widget/menu/item/MenuItem.h"
#include "widget/menu/item/ToggleItem.h"

static constexpr uint32_t OPERATION_TIMEOUT_MS{16000};
static constexpr uint16_t KEY_ID_OFFSET{128};
static constexpr char SYMBOL_KEYS[] = "!@#$%^&*()-_=+[]{};:'\",.<>/?\\|`~";

WiFiContext::WiFiContext()
{
  setCpuFrequency(FREQ_MAX);
  showMain();
  if (_wifi.isEnabled())
    startScan();
}

WiFiContext::~WiFiContext()
{
  if (_operation == Operation::SCAN)
  {
    xSemaphoreTake(_scan_event->mutex, portMAX_DELAY);
    _scan_event->owner = nullptr;
    xSemaphoreGive(_scan_event->mutex);
    _wifi.onScanComplete(nullptr, nullptr);
  }
  else if (_operation == Operation::CONNECT)
    _wifi.disconnect();
}

bool WiFiContext::loop()
{
  if (_operation == Operation::NONE)
    return true;

  if (_operation == Operation::SCAN)
  {
    if (millis() - _operation_started >= OPERATION_TIMEOUT_MS)
      finishScan(_scan_event, true);

    return true;
  }

  if (_wifi.isBusy() && millis() - _operation_started < OPERATION_TIMEOUT_MS)
    return true;

  const bool connected = _wifi.isConnected() && _wifi.getSSID() == _selected_ssid;
  if (!connected && millis() - _operation_started >= OPERATION_TIMEOUT_MS)
    _wifi.disconnect();

  if (connected && _save_password && _fs.isMounted() && !_wifi.saveSSID(_selected_ssid, _pending_password))
    showToast("Не вдалося зберегти пароль");
  else
    showToast(connected ? "Підключено" : "Помилка підключення");

  _pending_password = "";
  _save_password = false;
  _operation = Operation::NONE;
  showMain();
  return true;
}

void WiFiContext::showMain()
{
  _mode = Mode::MAIN;
  _actions = nullptr;
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  _menu = new FixedMenu(ID_MENU);
  layout->addWidget(_menu);
  _menu->setWidth(UI_WIDTH - DISPLAY_PADDING * 2);
  _menu->setHeight(UI_HEIGHT - DISPLAY_PADDING * 2);
  _menu->setPos(DISPLAY_PADDING, DISPLAY_PADDING);
  _menu->setItemHeight(70);
  _menu->setTouchSupport(true);
  _menu->setTouchable(true);

  ToggleItem* state = new ToggleItem(ID_WIFI);
  state->setTouchable(true);
  state->setBackColor(COLOR_MENU_ITEM);
  state->setFocusBorderColor(COLOR_LIME);
  state->setFocusBackColor(COLOR_FOCUS_BACK);
  state->setChangingBorder(true);
  state->setChangingBack(true);
  state->setLabel(WidgetCreator::getItemLabel("Стан модуля WiFi", font_10x20));
  ToggleSwitch* toggle = new ToggleSwitch(1);
  toggle->setWidth(60);
  toggle->setHeight(30);
  toggle->setCornerRadius(7);
  state->setToggle(toggle);
  state->setOn(_wifi.isEnabled());
  _menu->addItem(state);

  if (!_wifi.isEnabled())
    return;

  if (_wifi.isConnected())
  {
    MenuItem* current = WidgetCreator::getMenuItem(ID_CURRENT);
    Image* icon = new Image(1);
    icon->setWidth(16);
    icon->setHeight(16);
    icon->setCornerRadius(1);
    icon->setTransparent(true);
    icon->setSrc(ICO_CONNECT);
    current->setImage(icon);
    current->setLabel(WidgetCreator::getItemLabel(_wifi.getSSID().c_str(), font_10x20));
    _menu->addItem(current);
  }

  uint16_t id = ID_NETWORK_FIRST;
  for (const String& ssid : _networks)
  {
    if (ssid.isEmpty() || (_wifi.isConnected() && ssid == _wifi.getSSID()) || id == UINT16_MAX)
      continue;

    MenuItem* item = WidgetCreator::getMenuItem(id++);
    item->setLabel(WidgetCreator::getItemLabel(ssid.c_str(), font_10x20));
    _menu->addItem(item);
  }
}

void WiFiContext::showPassword()
{
  _mode = Mode::PASSWORD;
  _keyboard = nullptr;
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  _password = new TextBox(ID_PASSWORD);
  _password->setType(TextBox::TYPE_PASSWORD);
  _password->setHint(_selected_ssid.c_str());
  _password->setPos(10, 10);
  _password->setWidth(UI_WIDTH - 20);
  _password->setHeight(60);
  _password->setBackColor(COLOR_WHITE);
  _password->setTextColor(COLOR_BLACK);
  layout->addWidget(_password);

  const char* labels[] = {"ABC", "#+=", "Стерти", "Пробіл", "Підключити"};
  const uint16_t ids[] = {ID_CAPS, ID_SYMBOLS, ID_BACKSPACE, ID_SPACE, ID_CONNECT};
  for (uint32_t i = 0; i < 5; ++i)
  {
    Label* button = new Label(ids[i]);
    button->setText(labels[i]);
    button->setFont(font_10x20);
    button->setGravity(IWidget::GRAVITY_CENTER);
    button->setAlign(IWidget::ALIGN_CENTER);
    button->setTouchable(true);
    button->setBackColor(COLOR_GREY);
    button->setBorderColor(COLOR_DARKGREY);
    button->setBorder(true);
    button->setCornerRadius(5);
    button->setPos(10 + i * 200, 80);
    button->setWidth(190);
    button->setHeight(60);
    layout->addWidget(button);
  }

  showKeyboard();
}

void WiFiContext::showKeyboard()
{
  if (_keyboard && _keyboard->getParent() == getLayout())
    getLayout()->delWidgetByID(ID_KEYBOARD);

  if (!_symbols)
  {
    _keyboard = _uppercase ? WidgetCreator::getCapsdEnKeyboard(ID_KEYBOARD) : WidgetCreator::getStandardEnKeyboard(ID_KEYBOARD);
    _keyboard->setPos(10, 160);
    _keyboard->setWidth(UI_WIDTH - 20);
    _keyboard->setHeight(UI_HEIGHT - 170);
    for (uint16_t i = 0; i < _keyboard->getSize(); ++i)
    {
      KeyboardRow* row = static_cast<KeyboardRow*>(_keyboard->getWidgetByIndx(i));
      row->setHeight(80);
      row->setBtnWidth(88);
      row->setBtnHeight(70);
    }
    getLayout()->addWidget(_keyboard);
    return;
  }

  _keyboard = new Keyboard(ID_KEYBOARD);
  _keyboard->setPos(10, 160);
  _keyboard->setWidth(UI_WIDTH - 20);
  _keyboard->setHeight(UI_HEIGHT - 170);
  getLayout()->addWidget(_keyboard);

  const char* keys = SYMBOL_KEYS;
  uint32_t index = 0;
  for (uint16_t row_index = 0; row_index < 4 && keys[index]; ++row_index)
  {
    KeyboardRow* row = new KeyboardRow(row_index + 1);
    row->setHeight(95);
    row->setBtnWidth(92);
    row->setBtnHeight(80);
    _keyboard->addWidget(row);
    for (uint16_t column = 0; column < 10 && keys[index]; ++column, ++index)
    {
      const char text[] = {keys[index], '\0'};
      Label* key = new Label(KEY_ID_OFFSET + static_cast<uint8_t>(keys[index]));
      key->setText(text);
      key->setFont(font_10x20);
      key->setGravity(IWidget::GRAVITY_CENTER);
      key->setAlign(IWidget::ALIGN_CENTER);
      key->setTouchable(true);
      key->setTextColor(COLOR_WHITE);
      key->setBackColor(COLOR_GREY);
      key->setBorderColor(COLOR_DARKGREY);
      key->setBorder(true);
      key->setCornerRadius(5);
      row->addWidget(key);
    }
  }
}

void WiFiContext::showActions()
{
  _mode = Mode::ACTIONS;
  _actions = new FixedMenu(ID_MENU + 32);
  _actions->setWidth(UI_WIDTH / 2);
  _actions->setItemHeight(80);
  _actions->setTouchSupport(true);
  _actions->setTouchable(true);
  _actions->setBackColor(COLOR_MAIN_BACK);

  if (_wifi.isConnected() && _wifi.getSSID() == _selected_ssid)
  {
    const String ip = _wifi.getIP();
    MenuItem* address = WidgetCreator::getMenuItem(ID_CURRENT);
    address->setLabel(WidgetCreator::getItemLabel(ip.c_str(), font_10x20));
    _actions->addItem(address);

    MenuItem* item = WidgetCreator::getMenuItem(ID_DISCONNECT);
    item->setLabel(WidgetCreator::getItemLabel("Від'єднатися", font_10x20));
    _actions->addItem(item);
  }

  if (_wifi.hasKnownSSID(_selected_ssid))
  {
    MenuItem* item = WidgetCreator::getMenuItem(ID_FORGET);
    item->setLabel(WidgetCreator::getItemLabel("Забути мережу", font_10x20));
    _actions->addItem(item);
  }

  if (!_actions->getSize())
  {
    delete _actions;
    _actions = nullptr;
    _mode = Mode::MAIN;
    showToast("Немає доступних дій");
    return;
  }

  _menu->disable();
  _actions->setHeight(_actions->getItemHeight() * _actions->getSize() + 4);
  _actions->setPos(UI_WIDTH - _actions->getWidth() - DISPLAY_PADDING, UI_HEIGHT - _actions->getHeight() - DISPLAY_PADDING);
  getLayout()->addWidget(_actions);
}

void WiFiContext::startScan()
{
  if (_operation != Operation::NONE)
  {
    showToast("Не вдалося розпочати сканування");
    return;
  }

  _scan_event = std::make_shared<ScanEvent>(this);
  if (!_scan_event->mutex)
  {
    _scan_event.reset();
    showToast("Не вдалося створити блокування сканування");
    return;
  }

  const std::shared_ptr<ScanEvent> event = _scan_event;
  _wifi.onScanComplete([event](void*)
                       {
                         xSemaphoreTake(event->mutex, portMAX_DELAY);
                         WiFiContext* owner = event->owner;
                         if (owner && !owner->post([owner, event]()
                                                   { owner->finishScan(event, false); }))
                           log_e("Не вдалося поставити завершення сканування в чергу контексту");

                         xSemaphoreGive(event->mutex);
                       }, nullptr);
  if (!_wifi.startScan())
  {
    xSemaphoreTake(event->mutex, portMAX_DELAY);
    event->owner = nullptr;
    xSemaphoreGive(event->mutex);
    _wifi.onScanComplete(nullptr, nullptr);
    _scan_event.reset();
    showToast("Не вдалося розпочати сканування");
    return;
  }

  _operation = Operation::SCAN;
  _operation_started = millis();
  showToast("Сканування мереж...");
}

void WiFiContext::finishScan(const std::shared_ptr<ScanEvent>& event, bool timed_out)
{
  if (_operation != Operation::SCAN || _scan_event != event)
    return;

  xSemaphoreTake(event->mutex, portMAX_DELAY);
  event->owner = nullptr;
  xSemaphoreGive(event->mutex);

  _networks = _wifi.getScanResult();
  _wifi.onScanComplete(nullptr, nullptr);
  _scan_event.reset();
  _operation = Operation::NONE;
  if (_mode == Mode::MAIN)
    showMain();

  if (timed_out)
    showToast("Час очікування сканування вичерпано");
}

void WiFiContext::connect(const String& password, bool save_password)
{
  if (_operation != Operation::NONE || !_wifi.tryConnectTo(_selected_ssid, password))
  {
    showToast("Не вдалося розпочати підключення");
    return;
  }

  _pending_password = password;
  _save_password = save_password;
  _operation = Operation::CONNECT;
  _operation_started = millis();
  showToast("Підключення...");
}

void WiFiContext::update()
{
  const ITouchscreen::Swipe swipe = _input.getSwipe();
  if (swipe == ITouchscreen::SWIPE_L)
  {
    if (_mode == Mode::MAIN)
      openContext(new MenuContext());
    else
      showMain();
  }
  else if (_mode != Mode::PASSWORD && swipe == ITouchscreen::SWIPE_U)
    (_mode == Mode::ACTIONS ? _actions : _menu)->pageDown();
  else if (_mode != Mode::PASSWORD && swipe == ITouchscreen::SWIPE_D)
    (_mode == Mode::ACTIONS ? _actions : _menu)->pageUp();
  else if (_input.isPressed() && _mode == Mode::MAIN)
  {
    IWidget* item = _menu->findTouchableAt(_input.getTouchX(), _input.getTouchY());
    if (item && item->getTypeID() == IWidget::TYPE_MENU_ITEM && item->getID() == ID_CURRENT)
    {
      _selected_ssid = _wifi.getSSID();
      showActions();
      _ignore_release = false;
    }
    else if (item && item->getTypeID() == IWidget::TYPE_MENU_ITEM && item->getID() >= ID_NETWORK_FIRST)
    {
      _selected_ssid = static_cast<MenuItem*>(item)->getText();
      showActions();
      _ignore_release = false;
    }
  }
  else if (_input.isReleased())
  {
    if (_ignore_release)
      _ignore_release = false;
    else
      handleTouch();
  }
}

void WiFiContext::handleTouch()
{
  const uint16_t x = _input.getTouchX();
  const uint16_t y = _input.getTouchY();
  if (_mode == Mode::PASSWORD)
  {
    IWidget* key = _keyboard->findTouchableAt(x, y);
    if (key && key->getTypeID() == IWidget::TYPE_LABEL)
    {
      _password->addChars(static_cast<Label*>(key)->getText().c_str());
      return;
    }

    IWidget* button = getLayout()->findTouchableAt(x, y);
    if (!button)
      return;

    switch (button->getID())
    {
      case ID_CAPS:
        _symbols = false;
        _uppercase = !_uppercase;
        showKeyboard();
        break;
      case ID_SYMBOLS:
        _symbols = !_symbols;
        showKeyboard();
        break;
      case ID_BACKSPACE:
        _password->removeLastChar();
        break;
      case ID_SPACE:
        _password->addChars(" ");
        break;
      case ID_CONNECT:
        connect(_password->getText(), true);
        break;
      default:
        break;
    }
    return;
  }

  IWidget* item = (_mode == Mode::ACTIONS ? _actions : _menu)->findTouchableAt(x, y);
  if (!item || (item->getTypeID() != IWidget::TYPE_MENU_ITEM && item->getTypeID() != IWidget::TYPE_TOGGLE_ITEM) || _operation != Operation::NONE)
    return;

  const uint16_t id = item->getID();
  if (_mode == Mode::ACTIONS)
  {
    if (id == ID_CURRENT)
      return;

    if (id == ID_DISCONNECT)
    {
      _wifi.disconnect();
      showMain();
      startScan();
      return;
    }
    else if (id == ID_FORGET && !_wifi.forgetSSID(_selected_ssid))
      showToast("Не вдалося забути мережу");

    showMain();
  }
  else if (id == ID_WIFI)
  {
    const bool was_enabled = _wifi.isEnabled();
    if (!_wifi.toggle())
    {
      showToast("Не вдалося змінити стан Wi-Fi");
      return;
    }

    _networks.clear();
    showMain();
    if (!was_enabled && _wifi.isEnabled())
      startScan();
  }
  else if (id == ID_CURRENT)
  {
    _selected_ssid = _wifi.getSSID();
    showActions();
  }
  else if (id >= ID_NETWORK_FIRST)
  {
    _selected_ssid = static_cast<MenuItem*>(item)->getText();
    if (_wifi.hasKnownSSID(_selected_ssid))
      connect(_wifi.getSSIDKey(_selected_ssid), false);
    else
      showPassword();
  }
}
