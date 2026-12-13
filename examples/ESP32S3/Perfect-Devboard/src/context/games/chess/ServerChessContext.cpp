#include "ServerChessContext.h"

#include "../../WidgetCreator.h"
#include "ChessContext.h"
#include "manager/SettingsManager.h"
#include "scene/ServerChessScene.h"

namespace chess
{
  static constexpr uint16_t ID_CLIENT_LIST{1};
  static constexpr uint16_t ID_JOIN_TITLE{2};
  static constexpr uint16_t ID_CLIENT_NAME{3};
  static constexpr uint16_t ID_ACCEPT_HINT{4};
  static constexpr uint16_t ID_REJECT_HINT{5};
  static constexpr uint16_t ID_EMPTY_MESSAGE{6};
  static constexpr uint16_t ID_CONTEXT_MENU{7};
  static constexpr uint16_t ID_TOGGLE_LOBBY{1};
  static constexpr uint16_t ID_START_GAME{2};
  static constexpr uint16_t ID_KICK_CLIENT{3};
  static constexpr uint8_t MAX_CLIENTS{3};
  static constexpr uint8_t ITEMS_PER_PAGE{4};
  static constexpr uint8_t ROW_HEIGHT_REDUCTION{2};
  static constexpr uint8_t MENU_VERTICAL_PADDING{4};
  static constexpr uint8_t MENU_RIGHT_MARGIN{1};
  static constexpr uint8_t MENU_BOTTOM_MARGIN{42};
  static constexpr uint8_t JOIN_TITLE_HEIGHT{20};
  static constexpr uint8_t JOIN_LINE_GAP{5};
  static constexpr uint32_t POST_TIMEOUT_MS{500};
  static constexpr char POST_ERROR[] = "Не вдалося передати подію шахового сервера в інтерфейс";

  ServerChessContext::ServerChessContext()
  {
    showLobby();

    String server_name = SettingsManager::get(STR_PREF_SERVER_SSID, STR_CHESS_GAME_DIR);
    if (server_name.isEmpty())
      server_name = STR_DEF_SSID;

    String password = SettingsManager::get(STR_PREF_SERVER_PWD, STR_CHESS_GAME_DIR);
    if (password.isEmpty())
      password = STR_DEF_PWD;

    subscribeServerHandlers();
    if (!_server.begin(STR_CHESS_GAME_ID, server_name, password, MAX_CLIENTS))
    {
      _state_handler = &ServerChessContext::handleServerError;
      showToast(STR_FAIL);
      return;
    }

    // TODO: GameServer::open змінює _is_open, поки задача обробки пакетів читає
    // його в handleHandshake. Щоб уникнути гонки під час входу, синхронізувати
    // всі читання й записи стану лобі в GameServer одним м'ютексом або атомарно.
    _server.open();
  }

  ServerChessContext::~ServerChessContext()
  {
    delete _scene;
    _server.stop();
  }

  bool ServerChessContext::loop()
  {
    return true;
  }

  void ServerChessContext::update()
  {
    (this->*_state_handler)();
  }

  void ServerChessContext::handleServerError()
  {
    if (_input.isPressed(BtnID::BTN_BACK))
      openContext(new ChessContext());
  }

  void ServerChessContext::showLobby()
  {
    EmptyLayout* layout = WidgetCreator::getEmptyLayout();
    setLayout(layout);
    _clients_menu = nullptr;
    _context_menu = nullptr;
    _joining_player = nullptr;
    _state_handler = &ServerChessContext::handleLobbyInput;

    // TODO: getClients повертає живий контейнер. Під час обходу задачі сервера
    // можуть видалити сесію або змінити таблицю, зробивши ітератор недійсним.
    // Додати в GameServer знімок імен прийнятих активних клієнтів під _sessions_mutex
    // та будувати меню зі знімка після звільнення м'ютекса.
    const auto& clients = *_server.getClients();
    if (clients.empty())
    {
      Label* message = WidgetCreator::getWindowHeader(ID_EMPTY_MESSAGE, STR_MISSING_CLIENTS);
      layout->addWidget(message);
      message->setAutoscroll(true);
      message->setPos(0, getCenterY(message));
      return;
    }

    _clients_menu = new FixedMenu(ID_CLIENT_LIST);
    layout->addWidget(_clients_menu);
    _clients_menu->setBackColor(COLOR_MAIN_BACK);
    _clients_menu->setWidth(UI_WIDTH - DISPLAY_PADDING * 2);
    _clients_menu->setHeight(UI_HEIGHT);
    _clients_menu->setItemHeight(UI_HEIGHT / ITEMS_PER_PAGE - ROW_HEIGHT_REDUCTION);
    _clients_menu->setPos(DISPLAY_PADDING, 0);
    _clients_menu->setLooped(true);

    uint16_t id = 1;
    for (const auto& client : clients)
    {
      MenuItem* item = WidgetCreator::getMenuItem(id++);
      _clients_menu->addItem(item);
      item->setLabel(WidgetCreator::getItemLabel(client.second.getName()));
    }
  }

  void ServerChessContext::handleLobbyInput()
  {
    if (_input.isPressed(BtnID::BTN_BACK))
    {
      openContext(new ChessContext());
    }
    else if (_input.isPressed(BtnID::BTN_OK))
    {
      showContextMenu();
    }
    else if (_input.isReleased(BtnID::BTN_UP))
    {
      if (_clients_menu)
        _clients_menu->focusUp();
    }
    else if (_input.isReleased(BtnID::BTN_DOWN))
    {
      if (_clients_menu)
        _clients_menu->focusDown();
    }
  }

  void ServerChessContext::showContextMenu()
  {
    _context_menu = WidgetCreator::getContextMenu(ID_CONTEXT_MENU);
    getLayout()->addWidget(_context_menu);
    addMenuAction(ID_TOGGLE_LOBBY, _server.isOpen() ? STR_CLOSE_LOBBY : STR_OPEN_LOBBY);

    if (_clients_menu)
    {
      _clients_menu->disable();
      addMenuAction(ID_START_GAME, STR_START_GAME);
      addMenuAction(ID_KICK_CLIENT, STR_KICK_CLIENT);
    }

    _context_menu->setHeight(_context_menu->getSize() * _context_menu->getItemHeight() + MENU_VERTICAL_PADDING);
    _context_menu->setPos(UI_WIDTH - _context_menu->getWidth() - MENU_RIGHT_MARGIN,
                          UI_HEIGHT - _context_menu->getHeight() - MENU_BOTTOM_MARGIN);
    _state_handler = &ServerChessContext::handleContextMenuInput;
  }

  void ServerChessContext::addMenuAction(uint16_t id, const char* text)
  {
    MenuItem* item = WidgetCreator::getMenuItem(id);
    _context_menu->addItem(item);
    item->setLabel(WidgetCreator::getItemLabel(text, font_10x20));
  }

  void ServerChessContext::hideContextMenu()
  {
    getLayout()->delWidgetByID(ID_CONTEXT_MENU);
    _context_menu = nullptr;
    if (_clients_menu)
      _clients_menu->enable();

    _state_handler = &ServerChessContext::handleLobbyInput;
  }

  void ServerChessContext::handleContextMenuInput()
  {
    if (_input.isReleased(BtnID::BTN_BACK))
    {
      hideContextMenu();
    }
    else if (_input.isReleased(BtnID::BTN_OK))
    {
      switch (_context_menu->getCurrItemID())
      {
        case ID_TOGGLE_LOBBY:
          _server.toggle();
          hideContextMenu();
          break;

        case ID_START_GAME:
          startGame();
          break;

        case ID_KICK_CLIENT:
          _server.removeSession(_clients_menu->getCurrItemText());
          break;
      }
    }
    else if (_input.isReleased(BtnID::BTN_UP))
    {
      _context_menu->focusUp();
    }
    else if (_input.isReleased(BtnID::BTN_DOWN))
    {
      _context_menu->focusDown();
    }
  }

  void ServerChessContext::showJoinRequest(const String& client_name)
  {
    EmptyLayout* layout = WidgetCreator::getEmptyLayout();
    setLayout(layout);
    _clients_menu = nullptr;
    _context_menu = nullptr;

    Label* title = new Label(ID_JOIN_TITLE);
    layout->addWidget(title);
    title->setTextColor(THEME_TEXT);
    title->setText(STR_WANTS_TO_JOIN);
    title->setBackColor(COLOR_MAIN_BACK);
    title->setGravity(IWidget::GRAVITY_CENTER);
    title->setWidth(UI_WIDTH);
    title->setHeight(JOIN_TITLE_HEIGHT);
    title->setAutoscroll(true);

    _joining_player = title->clone(ID_CLIENT_NAME);
    layout->addWidget(_joining_player);
    _joining_player->setText(client_name);
    _joining_player->setPos(0, title->getBottomYPos() + JOIN_LINE_GAP);
    _joining_player->setFont(font_inr24);
    _joining_player->setTextColor(THEME_SUCCESS);

    Label* accept = title->clone(ID_ACCEPT_HINT);
    layout->addWidget(accept);
    accept->setText(STR_ACCEPT_WAY);
    accept->setPos(0, _joining_player->getBottomYPos() + JOIN_LINE_GAP);

    Label* reject = title->clone(ID_REJECT_HINT);
    layout->addWidget(reject);
    reject->setText(STR_REJECT_WAY);
    reject->setPos(0, accept->getBottomYPos() + JOIN_LINE_GAP);
    _state_handler = &ServerChessContext::handleJoinInput;
  }

  void ServerChessContext::handleJoinInput()
  {
    const bool rejected = _input.isReleased(BtnID::BTN_BACK);
    if (!rejected && !_input.isReleased(BtnID::BTN_OK))
      return;

    _server.resolveJoin(_joining_player->getText(), !rejected);
    showLobby();
  }

  void ServerChessContext::onJoinRequest(const String& client_name, void* arg)
  {
    ServerChessContext* self = static_cast<ServerChessContext*>(arg);
    const bool posted = self->post(
        [self, client_name]()
        {
          if (self->_server.isOpen())
            self->showJoinRequest(client_name);
        },
        POST_TIMEOUT_MS);
    if (!posted)
    {
      log_e("%s", POST_ERROR);
      self->_server.resolveJoin(client_name, false);
    }
  }

  void ServerChessContext::onDisconnect(const IPAddress&, void* arg)
  {
    ServerChessContext* self = static_cast<ServerChessContext*>(arg);
    const bool posted = self->post(
        [self]()
        {
          if (self->_state_handler == &ServerChessContext::handleLobbyInput ||
              self->_state_handler == &ServerChessContext::handleContextMenuInput)
            self->showLobby();
        },
        POST_TIMEOUT_MS);
    if (!posted)
      log_e("%s", POST_ERROR);
  }

  void ServerChessContext::subscribeServerHandlers()
  {
    // TODO: Під час переходу між сценою та лобі задачі GameServer можуть викликати
    // обробник з аргументом іншої підписки або звернутися до вже видаленої сцени.
    // Синхронізувати заміну пари в GameServer і дочекатися активних викликів
    // перед знищенням отримувача без зупинки сервера.
    _server.onAccept(onJoinRequest, this);
    _server.onDisconnect(onDisconnect, this);
  }

  void ServerChessContext::startGame()
  {
    const bool was_open = _server.isOpen();
    _server.close();
    const IPAddress main_ip = _server.getClientIP(_clients_menu->getCurrItemText());
    if (main_ip == IPAddress())
    {
      if (was_open)
        _server.open();

      showLobby();
      showToast(STR_FAIL);
      return;
    }

    _server.onAccept(nullptr, nullptr);
    _server.onDisconnect(nullptr, nullptr);
    getLayout()->delWidgets();
    getLayout()->disable();
    _clients_menu = nullptr;
    _context_menu = nullptr;
    _scene = new ServerChessScene(_stored_objs, _server, main_ip);
    _state_handler = &ServerChessContext::handleGame;
  }

  void ServerChessContext::handleGame()
  {
    if (!_scene->isReleased())
    {
      _scene->update();
      return;
    }

    delete _scene;
    _scene = nullptr;
    subscribeServerHandlers();
    showLobby();
    _server.open();
  }
}  // namespace chess
