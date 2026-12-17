#include "ClientChessScene.h"

#include "DataSubtypes.h"

namespace chess
{
  static constexpr bool ROTATE_EACH_TURN{false};
  static constexpr bool WHITE_SIDE{false};
  static constexpr char UNKNOWN_PACKET[] = "Невідомий підтип пакета: ";

  ClientChessScene::ClientChessScene(DataStream& stored_objs, GameClient& client)
      : IChessScene(stored_objs, ROTATE_EACH_TURN, WHITE_SIDE),
        _client{client}
  {
    _client.onDisconnect(requestStop, this);
    _client.onGameData(onGameData, this);
    // Повторний старт уже активної партії не потребує дій: GameClient сам надсилає ACK.
    _client.onGameStart([](void*) {}, this);
    _client.onGameStop(requestStop, this);
  }

  ClientChessScene::~ClientChessScene()
  {
    stopGame();
  }

  void ClientChessScene::update()
  {
    if (_stop_requested)
    {
      stopGame();
      return;
    }

    if (_input.isPressed(BtnID::BTN_BACK))
    {
      stopGame();
      _client.disconnect();
      return;
    }

    IChessScene::update();
    if (_is_player)
      handlePlayerInput();
  }

  void ClientChessScene::onTriggered(uint16_t)
  {
  }

  void ClientChessScene::requestStop(void* arg)
  {
    ClientChessScene* self = static_cast<ClientChessScene*>(arg);
    self->_stop_requested = true;
  }

  void ClientChessScene::stopGame()
  {
    if (_is_released)
      return;

    _client.onDisconnect(nullptr, nullptr);
    _client.onGameData(nullptr, nullptr);
    _client.onGameStart(nullptr, nullptr);
    _client.onGameStop(nullptr, nullptr);
    _is_released = true;
  }

  void ClientChessScene::onGameData(const UdpPacket& packet, void* arg)
  {
    const uint8_t subtype = packet.getSubtype();
    if (subtype > SUBTYPE_MAIN_CLIENT)
    {
      log_e("%s%u", UNKNOWN_PACKET, static_cast<unsigned>(subtype));
      return;
    }

    ClientChessScene* self = static_cast<ClientChessScene*>(arg);
    const bool posted = self->post([self, subtype]()
                                   { self->applyServerAction(subtype); });
    if (!posted)
      self->_client.deferPacket();
  }

  void ClientChessScene::applyServerAction(uint8_t subtype)
  {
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
      case SUBTYPE_MAIN_CLIENT:
        _is_player = true;
        sendAction(SUBTYPE_MAIN_CLIENT);
        break;
    }
  }

  void ClientChessScene::handlePlayerInput()
  {
    if (_board.isWhiteTurn())
      return;

    if (_input.isHolded(BtnID::BTN_UP))
      sendAction(SUBTYPE_MOVE_D);
    else if (_input.isHolded(BtnID::BTN_DOWN))
      sendAction(SUBTYPE_MOVE_U);
    else if (_input.isHolded(BtnID::BTN_RIGHT))
      sendAction(SUBTYPE_MOVE_L);
    else if (_input.isHolded(BtnID::BTN_LEFT))
      sendAction(SUBTYPE_MOVE_R);
    else if (_input.isReleased(BtnID::BTN_OK))
      sendAction(SUBTYPE_MOVE_OK);
    else if (_input.isReleased(BtnID::BTN_BACK))
      sendAction(SUBTYPE_CLEAR_SELECT);
  }

  void ClientChessScene::sendAction(uint8_t subtype)
  {
    _client.send(UdpPacket::TYPE_GAME_DATA, subtype);
  }
}  // namespace chess
