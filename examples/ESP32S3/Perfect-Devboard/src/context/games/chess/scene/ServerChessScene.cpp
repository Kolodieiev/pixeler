#include "ServerChessScene.h"

#include "DataSubtypes.h"

namespace chess
{
  static constexpr bool ROTATE_EACH_TURN{false};
  static constexpr bool WHITE_SIDE{true};
  static constexpr char UNKNOWN_PACKET[] = "Невідомий підтип пакета: ";
  static constexpr char OBSERVER_ACTION[] = "Спостерігач надіслав ігрову команду";
  static constexpr char POST_ERROR[] = "Не вдалося передати подію клієнта шаховій сцені";

  ServerChessScene::ServerChessScene(DataStream& stored_objs, GameServer& server, const IPAddress& main_client_ip)
      : IChessScene(stored_objs, ROTATE_EACH_TURN, WHITE_SIDE),
        _server{server},
        _MAIN_CLIENT_IP{main_client_ip}
  {
    // TODO: GameServer змінює обробник та аргумент окремо від виклику. При переході
    // між лобі й партією задача може отримати чужий аргумент або знищену сцену.
    // Синхронізувати заміну пари в GameServer і чекати завершення активних викликів.
    _server.onGameData(onGameData, this);
    _server.onDisconnect(onDisconnect, this);
    _server.broadcastStartGame();
  }

  ServerChessScene::~ServerChessScene()
  {
    stopGame();
  }

  void ServerChessScene::update()
  {
    IChessScene::update();
    _server.requestAcks();
    if (__atomic_load_n(&_opponent_disconnected, __ATOMIC_ACQUIRE) || _input.isPressed(BtnID::BTN_BACK))
    {
      stopGame();
      return;
    }

    (this->*_state_handler)();
  }

  void ServerChessScene::onTriggered(uint16_t)
  {
  }

  void ServerChessScene::stopGame()
  {
    if (_is_released)
      return;

    _server.onGameData(nullptr, nullptr);
    _server.onDisconnect(nullptr, nullptr);
    _server.broadcastStopGame();
    _is_released = true;
  }

  void ServerChessScene::onDisconnect(const IPAddress& client_ip, void* arg)
  {
    ServerChessScene* self = static_cast<ServerChessScene*>(arg);
    if (client_ip == self->_MAIN_CLIENT_IP)
      __atomic_store_n(&self->_opponent_disconnected, true, __ATOMIC_RELEASE);
  }

  void ServerChessScene::onGameData(const ClientSession& session, const UdpPacket& packet, void* arg)
  {
    ServerChessScene* self = static_cast<ServerChessScene*>(arg);
    const IPAddress ip = session.getIP();
    if (ip != self->_MAIN_CLIENT_IP)
    {
      log_e("%s [%s]", OBSERVER_ACTION, session.getName().c_str());
      if (!self->post([self, ip]()
                      { self->_server.removeSession(ip); }))
        log_e("%s", POST_ERROR);

      return;
    }

    const uint8_t subtype = packet.getSubtype();
    if (subtype == SUBTYPE_MAIN_CLIENT)
    {
      __atomic_store_n(&self->_opponent_ready, true, __ATOMIC_RELEASE);
      return;
    }

    if (subtype > SUBTYPE_CLEAR_SELECT)
    {
      log_e("%s%u", UNKNOWN_PACKET, static_cast<unsigned>(subtype));
      return;
    }

    const bool posted = self->post(
        [self, subtype]()
        {
          if (!self->_board.isWhiteTurn())
            self->broadcastAction(subtype);
        });
    if (!posted)
      log_e("%s", POST_ERROR);
  }

  void ServerChessScene::waitForOpponent()
  {
    // TODO: Поки клієнт завантажує сцену, дошка вже видима, але хід заблоковано.
    // Узгодити показ індикатора очікування в SceneUI до переходу в handleGameInput.
    if (!_server.isAllAcked())
      return;

    // ACK підтверджує доставку пакета, але лише відповідь суперника означає готовність сцени.
    if (!__atomic_load_n(&_opponent_ready, __ATOMIC_ACQUIRE))
    {
      if (!_server.send(_MAIN_CLIENT_IP, UdpPacket::TYPE_GAME_DATA, SUBTYPE_MAIN_CLIENT))
        stopGame();

      return;
    }

    _state_handler = &ServerChessScene::handleGameInput;
  }

  void ServerChessScene::handleGameInput()
  {
    if (!_board.isWhiteTurn())
      return;

    if (_input.isHolded(BtnID::BTN_UP))
      broadcastAction(SUBTYPE_MOVE_U);
    else if (_input.isHolded(BtnID::BTN_DOWN))
      broadcastAction(SUBTYPE_MOVE_D);
    else if (_input.isHolded(BtnID::BTN_RIGHT))
      broadcastAction(SUBTYPE_MOVE_R);
    else if (_input.isHolded(BtnID::BTN_LEFT))
      broadcastAction(SUBTYPE_MOVE_L);
    else if (_input.isReleased(BtnID::BTN_OK))
      broadcastAction(SUBTYPE_MOVE_OK);
    else if (_input.isReleased(BtnID::BTN_BACK))
      broadcastAction(SUBTYPE_CLEAR_SELECT);
  }

  void ServerChessScene::broadcastAction(uint8_t subtype)
  {
    if (!_server.broadcast(UdpPacket::TYPE_GAME_DATA, subtype))
      return;

    switch (subtype)
    {
      case SUBTYPE_MOVE_U:
        moveCursorUp();
        break;
      case SUBTYPE_MOVE_D:
        moveCursorDown();
        break;
      case SUBTYPE_MOVE_L:
        moveCursorLeft();
        break;
      case SUBTYPE_MOVE_R:
        moveCursorRight();
        break;
      case SUBTYPE_MOVE_OK:
        handleOkClick();
        break;
      case SUBTYPE_CLEAR_SELECT:
        clearCurrSelect();
        break;
    }
  }
}  // namespace chess
