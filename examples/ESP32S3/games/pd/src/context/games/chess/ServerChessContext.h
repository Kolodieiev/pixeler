#pragma once

#include "IChessGameContext.h"
#include "lib/game/online/GameServer.h"
#include "widget/menu/FixedMenu.h"
#include "widget/text/Label.h"

namespace chess
{
  class ServerChessContext : public IChessGameContext
  {
  public:
    /** @brief Створює лобі та запускає шаховий сервер. */
    ServerChessContext();

    /** @brief Звільняє сцену та зупиняє задачі сервера. */
    ~ServerChessContext() override;

  protected:
    /**
     * @brief Дозволяє оновлення серверного контексту.
     *
     * @return Завжди true, оскільки всі стани потребують оновлення.
     */
    bool loop() override;

    /** @brief Викликає обробник поточного стану. */
    void update() override;

  private:
    using StateHandler = void (ServerChessContext::*)();

    /** @brief Дозволяє повернутися до меню після помилки запуску сервера. */
    void handleServerError();

    /** @brief Показує список гравців або повідомлення про порожнє лобі. */
    void showLobby();

    /** @brief Обробляє вибір гравця, відкриття меню дій та вихід. */
    void handleLobbyInput();

    /** @brief Показує доступні дії з лобі та вибраним гравцем. */
    void showContextMenu();

    /**
     * @brief Додає дію до контекстного меню.
     *
     * @param id Ідентифікатор дії.
     * @param text Назва дії.
     */
    void addMenuAction(uint16_t id, const char* text);

    /** @brief Закриває меню дій і відновлює навігацію списком. */
    void hideContextMenu();

    /** @brief Обробляє навігацію та вибір дії в контекстному меню. */
    void handleContextMenuInput();

    /**
     * @brief Показує запит на вступ до лобі.
     *
     * @param client_name Ім'я гравця, який надіслав запит.
     */
    void showJoinRequest(const String& client_name);

    /** @brief Приймає чи відхиляє запит і повертає до лобі. */
    void handleJoinInput();

    /**
     * @brief Передає запит на вступ задачі інтерфейсу.
     *
     * @param client_name Ім'я гравця, який надіслав запит.
     * @param arg Вказівник на серверний контекст.
     */
    static void onJoinRequest(const String& client_name, void* arg);

    /**
     * @brief Планує оновлення списку після відключення гравця.
     *
     * @param client_ip Адреса відключеного клієнта.
     * @param arg Вказівник на серверний контекст.
     */
    static void onDisconnect(const IPAddress& client_ip, void* arg);

    /** @brief Підписує лобі на запити та відключення гравців. */
    void subscribeServerHandlers();

    /** @brief Перевіряє вибраного суперника та передає сервер ігровій сцені. */
    void startGame();

    /** @brief Оновлює партію або повертає до лобі після її завершення. */
    void handleGame();

    pixeler::GameServer _server;
    StateHandler _state_handler{&ServerChessContext::handleLobbyInput};
    pixeler::FixedMenu* _clients_menu{nullptr};
    pixeler::FixedMenu* _context_menu{nullptr};
    pixeler::Label* _joining_player{nullptr};
  };
}  // namespace chess
