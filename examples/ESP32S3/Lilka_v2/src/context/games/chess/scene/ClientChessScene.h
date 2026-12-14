#pragma once
#include <atomic>

#include "IChessScene.h"
#include "game/online/GameClient.h"

namespace chess
{
  class ClientChessScene : public IChessScene
  {
  public:
    explicit ClientChessScene(DataStream& stored_objs, GameClient& client);
    virtual ~ClientChessScene();

    virtual void update() override;

  protected:
    virtual void onTriggered(uint16_t id) override;

  private:
    using StateHandler = void (ClientChessScene::*)();

    void subscribeClientHandlers();
    void unsubscribeClientHandlers();

    void startGame();
    void stopGame();

    /**
     * @brief Передає завершення партії задачі сцени для синхронної відписки.
     *
     * @param arg Вказівник на сцену.
     */
    static void requestStop(void* arg);
    static void onDataHandler(const UdpPacket& packet, void* arg);
    static void onGameStartHandler(void* arg);

    void handleGameInput();
    void sendAction(uint8_t subtype);

  private:
    GameClient& _client;

    StateHandler _state_handler{nullptr};

    bool _is_observer{true};
    std::atomic<bool> _stop_requested{false};
  };
}  // namespace chess
