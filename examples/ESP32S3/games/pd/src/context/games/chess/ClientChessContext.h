#pragma once

#include "../../KeyboardAdapter.h"
#include "IChessGameContext.h"
#include "lib/game/online/GameClient.h"
#include "manager/WiFiManager.h"
#include "widget/menu/FixedMenu.h"
#include "widget/text/Label.h"

namespace chess
{
  class ClientChessContext : public IChessGameContext
  {
  public:
    /** @brief Запускає пошук мереж для підключення до шахового сервера. */
    ClientChessContext();

    /** @brief Відписується від подій Wi-Fi, зупиняє клієнта та звільняє сцену. */
    ~ClientChessContext() override;

  protected:
    /**
     * @brief Дозволяє оновлення клієнта.
     *
     * @return Завжди true, оскільки всі стани потребують оновлення.
     */
    bool loop() override;

    /** @brief Викликає обробник поточного стану. */
    void update() override;

  private:
    using StateHandler = void (ClientChessContext::*)();

    /**
     * @brief Показує повідомлення по центру екрана.
     *
     * @param message Текст повідомлення.
     */
    void showStatus(const char* message);

    /** @brief Очікує звільнення модуля Wi-Fi та запускає пошук мереж. */
    void startScan();

    /** @brief Обробляє вихід з екрана пошуку. */
    void handleScanInput();

    /** @brief Показує знайдені мережі або повідомлення про їх відсутність. */
    void showNetworkList();

    /** @brief Обробляє навігацію та вибір мережі. */
    void handleNetworkInput();

    /**
     * @brief Відкриває діалог введення пароля.
     *
     * @param ssid Назва мережі.
     */
    void showPasswordDialog(const String& ssid);

    /** @brief Обробляє введення пароля, підтвердження та скасування. */
    void handlePasswordInput();

    /**
     * @brief Запускає підключення зі збереженим паролем.
     *
     * @param ssid Назва мережі.
     */
    void connectToNetwork(const String& ssid);

    /** @brief Обробляє скасування підключення до Wi-Fi. */
    void handleWifiInput();

    /** @brief Підключає клієнта до сервера з налаштованим нікнеймом. */
    void connectToServer();

    /** @brief Обробляє скасування підключення до сервера та вихід із лобі. */
    void handleServerInput();

    /** @brief Передає обробку подій клієнта контексту. */
    void subscribeClientHandlers();

    /** @brief Відписує контекст від подій клієнта. */
    void unsubscribeClientHandlers();

    /** @brief Передає керування клієнтом ігровій сцені. */
    void startGame();

    /** @brief Оновлює партію або повертає гравця до лобі чи меню шахів. */
    void handleGame();

    /**
     * @brief Передає в інтерфейс повідомлення поточного сеансу сервера.
     *
     * @param message Текст зі статичним часом життя.
     */
    void postServerStatus(const char* message);

    /**
     * @brief Повідомляє про вхід до лобі.
     *
     * @param arg Вказівник на контекст клієнта.
     */
    static void onClientConnect(void* arg);

    /**
     * @brief Повідомляє про розрив з'єднання.
     *
     * @param arg Вказівник на контекст клієнта.
     */
    static void onClientDisconnect(void* arg);

    /**
     * @brief Передає повідомлення про помилку сервера.
     *
     * @param error Код помилки клієнта.
     * @param arg Вказівник на контекст клієнта.
     */
    static void onClientError(pixeler::GameClient::Error error, void* arg);

    /**
     * @brief Передає запуск партії задачі інтерфейсу.
     *
     * @param arg Вказівник на контекст клієнта.
     */
    static void onGameStart(void* arg);

    /**
     * @brief Передає результати сканування задачі інтерфейсу.
     *
     * @param arg Вказівник на контекст клієнта.
     */
    static void onScanComplete(void* arg);

    /**
     * @brief Передає результат підключення до Wi-Fi задачі інтерфейсу.
     *
     * @param arg Вказівник на контекст клієнта.
     * @param ssid Назва мережі.
     * @param status Результат підключення.
     */
    static void onWifiConnect(void* arg, const String& ssid, wl_status_t status);

    pixeler::GameClient _client;
    StateHandler _state_handler{&ClientChessContext::handleScanInput};
    pixeler::FixedMenu* _menu{nullptr};
    pixeler::Label* _network_title{nullptr};
    pixeler::TextBox* _password{nullptr};
    pixeler::Keyboard* _keyboard{nullptr};
    KeyboardAdapter _input_keyboard;
  };
}  // namespace chess
