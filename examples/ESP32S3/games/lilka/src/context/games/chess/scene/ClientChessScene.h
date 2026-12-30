#pragma once

#include <atomic>

#include "IChessScene.h"
#include "lib/game/online/GameClient.h"

namespace chess
{
  class ClientChessScene : public IChessScene
  {
  public:
    /**
     * @brief Відкриває партію в режимі спостерігача до призначення гравця сервером.
     *
     * @param[in,out] stored_objs Буфер обміну даними між сценами.
     * @param[in,out] client Підключений клієнт шахового сервера.
     */
    explicit ClientChessScene(DataStream& stored_objs, GameClient& client);

    /** @brief Відписує сцену від подій клієнта. */
    ~ClientChessScene() override;

    /** @brief Оновлює дошку. Ручний вихід відключає клієнта, завершення сервером повертає в лобі. */
    void update() override;

  protected:
    /**
     * @brief Ігнорує тригери, яких немає в мережевій партії.
     *
     * @param id Ідентифікатор тригера.
     */
    void onTriggered(uint16_t id) override;

  private:
    /** @brief Відписує клієнта від подій партії та завершує сцену. */
    void stopGame();

    /**
     * @brief Сигналізує про завершення партії або розрив з'єднання незалежно від черги сцени.
     *
     * @param arg Вказівник на клієнтську сцену.
     */
    static void requestStop(void* arg);

    /**
     * @brief Передає команду сервера задачі сцени.
     *
     * @param packet Пакет ігрових даних.
     * @param arg Вказівник на клієнтську сцену.
     */
    static void onGameData(const UdpPacket& packet, void* arg);

    /**
     * @brief Застосовує команду сервера до дошки або підтверджує роль гравця.
     *
     * @param subtype Підтип ігрового пакета.
     */
    void applyServerAction(uint8_t subtype);

    /** @brief Передає команди гравця з урахуванням повороту дошки. */
    void handlePlayerInput();

    /**
     * @brief Надсилає ігрову команду серверу.
     *
     * @param subtype Підтип ігрового пакета.
     */
    void sendAction(uint8_t subtype);

    GameClient& _client;
    bool _is_player{false};
    std::atomic<bool> _stop_requested{false};
  };
}  // namespace chess
