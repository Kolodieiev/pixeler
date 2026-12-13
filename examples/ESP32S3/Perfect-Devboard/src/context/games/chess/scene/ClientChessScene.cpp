#include "ClientChessScene.h"

#include "DataSubtypes.h"

namespace chess
{
  static constexpr bool ROTATE_EACH_TURN{false};
  static constexpr bool WHITE_SIDE{false};
  static constexpr char UNKNOWN_PACKET[] = "Невідомий підтип пакета: ";
  static constexpr char ACTION_LOST[] = "Не вдалося передати команду сервера шаховій сцені";

  ClientChessScene::ClientChessScene(DataStream& stored_objs, GameClient& client)
      : IChessScene(stored_objs, ROTATE_EACH_TURN, WHITE_SIDE),
        _client{client}
  {
    // TODO: GameClient змінює обробник та аргумент окремо від виклику. При переході
    // між лобі й партією задача може отримати чужий аргумент або знищену сцену.
    // Синхронізувати заміну пари в GameClient і чекати завершення активних викликів.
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
    if (__atomic_load_n(&_stop_requested, __ATOMIC_ACQUIRE))
    {
      stopGame();
      return;
    }

    IChessScene::update();
    (this->*_state_handler)();
  }

  void ClientChessScene::onTriggered(uint16_t)
  {
  }

  void ClientChessScene::requestStop(void* arg)
  {
    ClientChessScene* self = static_cast<ClientChessScene*>(arg);
    __atomic_store_n(&self->_stop_requested, true, __ATOMIC_RELEASE);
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
    // TODO: GameClient підтверджує пакет до передачі в чергу сцени. Якщо черга
    // переповнена, сервер не повторить хід і дошки розійдуться. Потрібне
    // підтвердження після прийняття команди або повторна синхронізація дошки.
    const bool posted = self->post([self, subtype]()
                                   { self->applyServerAction(subtype); });
    if (!posted)
      log_e("%s", ACTION_LOST);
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
        _state_handler = &ClientChessScene::handlePlayerInput;
        sendAction(SUBTYPE_MAIN_CLIENT);
        break;
    }
  }

  void ClientChessScene::handleObserverInput()
  {
    if (_input.isPressed(BtnID::BTN_BACK))
      stopGame();
  }

  void ClientChessScene::handlePlayerInput()
  {
    if (_input.isPressed(BtnID::BTN_BACK))
    {
      // TODO: Ручний вихід повертає клієнта в лобі без розриву з'єднання.
      // Сервер продовжує чекати ходу чорних. Узгодити окрему команду виходу
      // з партії або повне відключення клієнта з подальшим перепідключенням.
      stopGame();
      return;
    }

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
