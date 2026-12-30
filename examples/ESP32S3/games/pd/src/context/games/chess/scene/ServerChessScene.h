#pragma once

#include <atomic>

#include "IChessScene.h"
#include "lib/game/online/GameServer.h"

namespace chess
{
  class ServerChessScene : public IChessScene
  {
  public:
    /**
     * @brief Запускає мережеву партію та очікує готовності суперника.
     *
     * @param[in,out] stored_objs Буфер обміну даними між сценами.
     * @param[in,out] server Сервер із підключеними учасниками партії.
     * @param main_client_ip Адреса гравця, який керує чорними фігурами.
     */
    explicit ServerChessScene(DataStream& stored_objs, GameServer& server, const IPAddress& main_client_ip);

    /** @brief Завершує активну партію перед знищенням сцени. */
    ~ServerChessScene() override;

    /** @brief Оновлює дошку, перевіряє готовність суперника та обробляє стан партії. */
    void update() override;

  protected:
    /**
     * @brief Ігнорує тригери, яких немає в мережевій партії.
     *
     * @param id Ідентифікатор тригера.
     */
    void onTriggered(uint16_t id) override;

  private:
    using StateHandler = void (ServerChessScene::*)();

    /** @brief Відписує сцену від подій та повідомляє учасників про завершення партії. */
    void stopGame();

    /**
     * @brief Сигналізує про втрату з'єднання з основним гравцем.
     *
     * @param client_ip Адреса відключеного клієнта.
     * @param arg Вказівник на серверну сцену.
     */
    static void onDisconnect(const IPAddress& client_ip, void* arg);

    /**
     * @brief Перевіряє відправника й передає команду задачі сцени.
     *
     * @param session Сесія відправника.
     * @param packet Пакет ігрових даних.
     * @param arg Вказівник на серверну сцену.
     */
    static void onGameData(const ClientSession& session, const UdpPacket& packet, void* arg);

    /** @brief Очікує підтвердження запуску та готовності клієнтської сцени. */
    void waitForOpponent();

    /** @brief Обробляє введення гравця, який керує білими фігурами. */
    void handleGameInput();

    /**
     * @brief Застосовує команду до дошки лише після успішної розсилки.
     *
     * @param subtype Підтип команди гравця.
     */
    void broadcastAction(uint8_t subtype);

    GameServer& _server;
    const IPAddress _MAIN_CLIENT_IP;
    StateHandler _state_handler{&ServerChessScene::waitForOpponent};
    std::atomic<bool> _opponent_ready{false};
    std::atomic<bool> _opponent_disconnected{false};
  };
}  // namespace chess
