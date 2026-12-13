#include "ClientChessContext.h"

#include "../../WidgetCreator.h"
#include "ChessContext.h"
#include "manager/SettingsManager.h"
#include "scene/ClientChessScene.h"
#include "widget/text/TextBox.h"

namespace chess
{
  static constexpr uint16_t ID_STATUS{1};
  static constexpr uint16_t ID_NETWORK_LIST{2};
  static constexpr uint16_t ID_NETWORK_TITLE{3};
  static constexpr uint16_t ID_PASSWORD{4};
  static constexpr uint16_t ID_KEYBOARD{5};
  static constexpr uint8_t ITEMS_PER_PAGE{4};
  static constexpr uint8_t ROW_HEIGHT_REDUCTION{2};
  static constexpr uint8_t DIALOG_MARGIN{5};
  static constexpr uint8_t FIELD_HEIGHT{40};
  static constexpr uint8_t FIELD_TEXT_SIZE{2};
  static constexpr uint8_t FIELD_RADIUS{3};
  static constexpr uint32_t WIFI_WAIT_MS{2000};
  static constexpr uint32_t WIFI_POLL_MS{10};
  static constexpr char WIFI_TIMEOUT_ERROR[] = "Модуль Wi-Fi не відповів вчасно";
  static constexpr char POST_ERROR[] = "Не вдалося передати подію шахового клієнта в інтерфейс";

  ClientChessContext::ClientChessContext()
  {
    startScan();
  }

  ClientChessContext::~ClientChessContext()
  {
    // TODO: WiFiManager копіює обробник і this під м'ютексом, але викликає їх після
    // розблокування. Відписка не зупиняє вже скопійований виклик post на знищеному
    // контексті. У WiFiManager потрібна відписка з очікуванням активних викликів.
    _wifi.onScanComplete(nullptr, nullptr);
    _wifi.onConnectComplete(nullptr, nullptr);
    _client.disconnect();
    delete _scene;
  }

  bool ClientChessContext::loop()
  {
    return true;
  }

  void ClientChessContext::update()
  {
    (this->*_state_handler)();
  }

  void ClientChessContext::showStatus(const char* message)
  {
    EmptyLayout* layout = WidgetCreator::getEmptyLayout();
    setLayout(layout);
    _menu = nullptr;
    _network_title = nullptr;
    _password = nullptr;
    _keyboard = nullptr;

    Label* label = WidgetCreator::getWindowHeader(ID_STATUS, message);
    layout->addWidget(label);
    label->setAutoscroll(true);
    label->setPos(0, getCenterY(label));
  }

  void ClientChessContext::startScan()
  {
    _state_handler = &ClientChessContext::handleScanInput;
    showStatus(STR_AP_SCANNING);
    _wifi.onConnectComplete(nullptr, nullptr);

    const uint32_t start_ms = millis();
    while (_wifi.isBusy())
    {
      if (millis() - start_ms > WIFI_WAIT_MS)
      {
        _wifi.disable();
        log_e("%s", WIFI_TIMEOUT_ERROR);
        openContext(new ChessContext());
        if (!_wifi.enable())
          log_e("%s", STR_FAIL);

        return;
      }

      delay(WIFI_POLL_MS);
    }

    _wifi.onScanComplete(onScanComplete, this);
    if (!_wifi.startScan())
      showStatus(STR_FAIL);
  }

  void ClientChessContext::handleScanInput()
  {
    if (_input.isPressed(BtnID::BTN_BACK))
      openContext(new ChessContext());
  }

  void ClientChessContext::showNetworkList()
  {
    _wifi.onScanComplete(nullptr, nullptr);
    const auto ssids = _wifi.getScanResult();
    if (ssids.empty())
    {
      showStatus(STR_AP_NOT_FOUND);
      return;
    }

    EmptyLayout* layout = WidgetCreator::getEmptyLayout();
    setLayout(layout);
    _menu = new FixedMenu(ID_NETWORK_LIST);
    layout->addWidget(_menu);
    _menu->setBackColor(COLOR_MAIN_BACK);
    _menu->setWidth(UI_WIDTH - DISPLAY_PADDING * 2);
    _menu->setHeight(UI_HEIGHT);
    _menu->setItemHeight(UI_HEIGHT / ITEMS_PER_PAGE - ROW_HEIGHT_REDUCTION);
    _menu->setPos(DISPLAY_PADDING, 0);
    _menu->setLooped(true);

    uint16_t id = 1;
    for (const String& ssid : ssids)
    {
      MenuItem* item = WidgetCreator::getMenuItem(id++);
      _menu->addItem(item);
      item->setLabel(WidgetCreator::getItemLabel(ssid));
    }

    _state_handler = &ClientChessContext::handleNetworkInput;
  }

  void ClientChessContext::handleNetworkInput()
  {
    if (_input.isPressed(BtnID::BTN_BACK))
    {
      openContext(new ChessContext());
    }
    else if (_input.isReleased(BtnID::BTN_OK))
    {
      const String ssid = _menu->getCurrItemText();
      if (_wifi.hasKnownSSID(ssid))
        connectToNetwork(ssid);
      else
        showPasswordDialog(ssid);
    }
    else if (_input.isReleased(BtnID::BTN_UP))
    {
      _menu->focusUp();
    }
    else if (_input.isReleased(BtnID::BTN_DOWN))
    {
      _menu->focusDown();
    }
  }

  void ClientChessContext::showPasswordDialog(const String& ssid)
  {
    EmptyLayout* layout = WidgetCreator::getEmptyLayout();
    setLayout(layout);
    _menu = nullptr;

    _network_title = WidgetCreator::getWindowHeader(ID_NETWORK_TITLE, ssid);
    layout->addWidget(_network_title);
    _network_title->setTextColor(THEME_TEXT_ACCENT);
    _network_title->setAutoscroll(true);

    _password = new TextBox(ID_PASSWORD);
    layout->addWidget(_password);
    _password->setHintColor(THEME_INPUT_HINT);
    _password->setHPadding(DIALOG_MARGIN);
    _password->setWidth(UI_WIDTH - 2 * DIALOG_MARGIN);
    _password->setHeight(FIELD_HEIGHT);
    _password->setBackColor(THEME_INPUT_BACK);
    _password->setTextColor(THEME_INPUT_TEXT);
    _password->setTextSize(FIELD_TEXT_SIZE);
    _password->setPos(DIALOG_MARGIN, _network_title->getHeight() + DIALOG_MARGIN);
    _password->setCornerRadius(FIELD_RADIUS);

    _keyboard = _input_keyboard.createDialog(ID_KEYBOARD);
    layout->addWidget(_keyboard);
    _keyboard->setPos(0, _password->getYPos() + _password->getHeight() + DIALOG_MARGIN);
    _state_handler = &ClientChessContext::handlePasswordInput;
  }

  void ClientChessContext::handlePasswordInput()
  {
    if (_input.isHolded(BtnID::BTN_UP))
    {
      _keyboard->focusUp();
    }
    else if (_input.isHolded(BtnID::BTN_DOWN))
    {
      _keyboard->focusDown();
    }
    else if (_input.isHolded(BtnID::BTN_LEFT))
    {
      _keyboard->focusLeft();
    }
    else if (_input.isHolded(BtnID::BTN_RIGHT))
    {
      _keyboard->focusRight();
    }
    else if (_input.isReleased(BtnID::BTN_OK))
    {
      _input_keyboard.press(*_keyboard, *_password);
    }
    else if (_input.isReleased(BtnID::BTN_BACK))
    {
      _password->removeLastChar();
    }
    else if (_input.isPressed(BtnID::BTN_OK))
    {
      const String& ssid = _network_title->getText();
      if (_wifi.saveSSID(ssid, _password->getText()))
        connectToNetwork(ssid);
      else
        showToast(STR_FAIL);
    }
    else if (_input.isPressed(BtnID::BTN_BACK))
    {
      startScan();
    }
  }

  void ClientChessContext::connectToNetwork(const String& ssid)
  {
    _wifi.onConnectComplete(onWifiConnect, this);
    if (!_wifi.tryConnectToKnown(ssid))
    {
      _wifi.onConnectComplete(nullptr, nullptr);
      showToast(STR_FAIL);
      return;
    }

    _state_handler = &ClientChessContext::handleWifiInput;
    showStatus(STR_AP_CONNECT);
  }

  void ClientChessContext::handleWifiInput()
  {
    if (_input.isPressed(BtnID::BTN_BACK))
      startScan();
  }

  void ClientChessContext::connectToServer()
  {
    _state_handler = &ClientChessContext::handleServerInput;
    subscribeClientHandlers();

    String client_name = SettingsManager::get(STR_PREF_NICKNAME, STR_CHESS_GAME_DIR);
    if (client_name.isEmpty())
      client_name = STR_DEF_NAME;

    const bool started = _client.connect(client_name, STR_CHESS_GAME_ID);
    showStatus(started ? STR_SERVER_CONNECT : STR_SERVER_CONNECT_ERR);
  }

  void ClientChessContext::handleServerInput()
  {
    if (!_input.isPressed(BtnID::BTN_BACK))
      return;

    _client.disconnect();
    unsubscribeClientHandlers();
    startScan();
  }

  void ClientChessContext::subscribeClientHandlers()
  {
    // TODO: Під час переходу між лобі та сценою задачі GameClient можуть прочитати
    // обробник і аргумент з різних підписок або звернутися до вже видаленої сцени.
    // У GameClient слід синхронізувати заміну пари й очікувати завершення активних
    // викликів перед знищенням їхнього отримувача без розриву з'єднання.
    _client.onConnect(onClientConnect, this);
    _client.onDisconnect(onClientDisconnect, this);
    _client.onGameStart(onGameStart, this);
    _client.onError(onClientError, this);
  }

  void ClientChessContext::unsubscribeClientHandlers()
  {
    _client.onConnect(nullptr, nullptr);
    _client.onDisconnect(nullptr, nullptr);
    _client.onGameStart(nullptr, nullptr);
    _client.onError(nullptr, nullptr);
  }

  void ClientChessContext::startGame()
  {
    unsubscribeClientHandlers();
    getLayout()->delWidgets();
    getLayout()->disable();
    _scene = new ClientChessScene(_stored_objs, _client);
    _state_handler = &ClientChessContext::handleGame;
  }

  void ClientChessContext::handleGame()
  {
    if (!_scene->isReleased())
    {
      _scene->update();
      return;
    }

    delete _scene;
    _scene = nullptr;
    if (_client.getStatus() != GameClient::STATUS_CONNECTED)
    {
      openContext(new ChessContext());
      return;
    }

    _state_handler = &ClientChessContext::handleServerInput;
    subscribeClientHandlers();
    showStatus(STR_WAITING_GAME);
  }

  void ClientChessContext::postServerStatus(const char* message)
  {
    const bool posted = post([this, message]()
                             {
      if (_state_handler == &ClientChessContext::handleServerInput)
        showStatus(message); });
    if (!posted)
      log_e("%s", POST_ERROR);
  }

  void ClientChessContext::onClientConnect(void* arg)
  {
    static_cast<ClientChessContext*>(arg)->postServerStatus(STR_WAITING_GAME);
  }

  void ClientChessContext::onClientDisconnect(void* arg)
  {
    static_cast<ClientChessContext*>(arg)->postServerStatus(STR_CLIENT_DISCONNECTED);
  }

  void ClientChessContext::onClientError(GameClient::Error error, void* arg)
  {
    const char* message = STR_ERR_UNKNOWN;
    switch (error)
    {
      case GameClient::ERR_INCORRECT_SERVER:
        message = STR_ERR_INCORRECT_SERVER;
        break;
      case GameClient::ERR_INCORRECT_NAME:
        message = STR_ERR_INCORRECT_NAME;
        break;
      case GameClient::ERR_ACCESS_DENIED:
        message = STR_ERR_ACCESS_DENIED;
        break;
      case GameClient::ERR_SERVER_BUSY:
        message = STR_ERR_SERVER_BUSY;
        break;
      default:
        break;
    }

    static_cast<ClientChessContext*>(arg)->postServerStatus(message);
  }

  void ClientChessContext::onGameStart(void* arg)
  {
    ClientChessContext* self = static_cast<ClientChessContext*>(arg);
    const bool posted = self->post([self]()
                                   {
      if (self->_state_handler == &ClientChessContext::handleServerInput &&
          self->_client.getStatus() == GameClient::STATUS_CONNECTED)
        self->startGame(); });
    if (!posted)
      log_e("%s", POST_ERROR);
  }

  void ClientChessContext::onScanComplete(void* arg)
  {
    ClientChessContext* self = static_cast<ClientChessContext*>(arg);
    const bool posted = self->post([self]()
                                   {
      if (self->_state_handler == &ClientChessContext::handleScanInput)
        self->showNetworkList(); });
    if (!posted)
      log_e("%s", POST_ERROR);
  }

  void ClientChessContext::onWifiConnect(void* arg, const String& ssid, wl_status_t status)
  {
    ClientChessContext* self = static_cast<ClientChessContext*>(arg);
    const bool posted = self->post([self, ssid, status]()
                                   {
      if (self->_state_handler != &ClientChessContext::handleWifiInput)
        return;

      _wifi.onConnectComplete(nullptr, nullptr);
      if (status == WL_CONNECTED)
      {
        self->connectToServer();
        return;
      }

      if (!_wifi.forgetSSID(ssid))
        self->showToast(STR_FAIL);

      self->showPasswordDialog(ssid); });
    if (!posted)
      log_e("%s", POST_ERROR);
  }
}  // namespace chess
