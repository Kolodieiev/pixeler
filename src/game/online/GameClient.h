#pragma once
#include <AsyncUDP.h>

#include <atomic>

#include "UdpPacket.h"
#include "defines.h"

namespace pixeler
{
  class GameClient
  {
  public:
    /**
     * @brief Перечислення, що містить значення станів клієнта.
     *
     */
    enum Status : uint8_t
    {
      STATUS_IDLE = 0,      // В очікуванні.
      STATUS_CONNECTED,     // Приєднано до сервера.
      STATUS_DISCONNECTED,  // З'єднання з сервером втрачено.
    };

    /**
     * @brief Перечислення, що містить значення помилок клієнта.
     *
     */
    enum Error : uint8_t
    {
      ERR_INCORRECT_SERVER = 0,  // Некоректний сервер.
      ERR_INCORRECT_NAME,        // Некоректний нікнейм.
      ERR_ACCESS_DENIED,         // Відмовлено в авторизації.
      ERR_SERVER_BUSY,           // Сервер зайнятий обробкою інших запитів.
    };

    /**
     * @brief Тип обробника, який може бути викликано клієнтом у разі втрати зв'язку з сервером.
     *
     */
    using DisconnectHandler = std::function<void(void* arg)>;

    /**
     * @brief Тип обробника, який може бути викликано клієнтом після встановлення зв'язку з сервером.
     *
     */
    using ConnectHandler = std::function<void(void* arg)>;

    /**
     * @brief Тип обробника, який може бути викликано клієнтом після отримання пакета даних від сервера.
     *
     */
    using DataHandler = std::function<void(const UdpPacket& packet, void* arg)>;

    /**
     * @brief Тип обробника, який може бути викликано клієнтом після отримання повідомлення про помилку.
     *
     */
    using ErrorHandler = std::function<void(GameClient::Error error, void* arg)>;

    /**
     * @brief Тип обробника, який може бути викликано клієнтом у разі отримання пакета початку гри.
     *
     */
    using GameStartHandler = std::function<void(void* arg)>;

    /**
     * @brief Тип обробника, який може бути викликано клієнтом у разі отримання пакета завершення гри.
     *
     */
    using GameStopHandler = std::function<void(void* arg)>;

    GameClient();
    ~GameClient();

    /**
     * @brief Запускає процедуру підключення до сервера.
     * При повторному підключенні завершує попередній сеанс зі збереженням підписок.
     * Не може викликатися із задач клієнта або їхніх обробників.
     *
     * @param client_name Ім'я клієнта
     * @param game_ID Ідентифікатор ігрового сервера
     * @param host_IP IP-адреса сервера
     * @return true - Якщо процедуру підключення запущено успішно. false - інакше
     */
    bool connect(const String& client_name, const String& game_ID, const String& host_IP = "192.168.4.1");

    /**
     * @brief Із задачі власника чекає завершення обробників, звільняє ресурси
     * та скидає всі підписки, навіть до connect(). Модуль WiFi не вимикається.
     * Із обробника лише запитує зупинку. Для повного відключення викличте
     * disconnect() повторно із задачі власника після повернення з обробника.
     * Не виконуйте підключення, відключення та зміну підписок з різних задач одночасно.
     *
     */
    void disconnect();

    /**
     * @brief Формує та надсилає пакет на сервер, з яким встановлено з'єднання.
     *
     * @param type Тип пакета
     * @param subtype Підтип основго типу пакета
     * @param data_size Розмір даних
     * @param data Дані пакета
     */
    void send(UdpPacket::PacketType type, uint8_t subtype, size_t data_size = 0, const void* data = nullptr);

    /**
     * @brief Повертає поточний статус клієнта.
     *
     * @return Status
     */
    Status getStatus() const;

    /**
     * @brief Відкладає підтвердження поточного пакета з ID, якщо обробник не зміг прийняти подію.
     * Викликайте безпосередньо з обробника пакета, наприклад при відмові post().
     * Клієнт не надішле ACK і знову викличе обробник при повторній доставці сервером.
     * Не викликайте після застосування команди. Поза задачею пакетів не має дії.
     */
    void deferPacket();

    /**
     * @brief Встановлює обробник, який буде викликано після отримання пакета даних від сервера.
     * Посилання на пакет дійсне лише під час виклику. ACK надсилається після повернення
     * з обробника, якщо він не викликав deferPacket(). Без обробника ігрові дані не підтверджуються.
     *
     * Правила для всіх шести підписок клієнта:
     * - Встановлюйте обробники до connect() або під час роботи із задачі власника.
     *   Для відписки передайте (nullptr, nullptr).
     * - Заміна чекає завершення попереднього виклику цієї події. Поки підписка
     *   змінюється, нові події цього типу пропускаються.
     * - Перед знищенням отримувача скиньте всі його підписки. Відписка не скасовує
     *   завдань, які обробник уже передав через post().
     * - Не чекайте в обробнику задачу, яка відписується. Зміна підписок або
     *   знищення клієнта з його обробника призведе до перезапуску пристрою.
     * - onDisconnect() може виконуватися паралельно з обробниками пакетів.
     *
     * @param handler Обробник у задачі пакетів або nullptr для синхронної відписки.
     * @param arg Аргумент обробника без передачі права власності.
     */
    void onGameData(DataHandler handler, void* arg);

    /**
     * @brief Встановлює обробник, який буде викликано після отримання пакета з командою початку гри.
     * Правила синхронної відписки див. onGameData().
     *
     * @param handler Обробник події отримання пакета початку гри
     * @param arg Аргумент, який буде передано обробнику
     */
    void onGameStart(GameStartHandler handler, void* arg);

    /**
     * @brief Встановлює обробник, який буде викликано після отримання пакета з командою зупинки гри.
     * Для завершення сцени передайте запит її задачі. Не відписуйтеся в обробнику.
     * Правила синхронної відписки див. onGameData().
     *
     * @param handler Обробник події отримання пакета зупинки гри
     * @param arg Аргумент, який буде передано обробнику
     */
    void onGameStop(GameStopHandler handler, void* arg);

    /**
     * @brief Встановлює обробник, який буде викликано після встановлення з'єднання з сервером.
     * Правила синхронної відписки див. onGameData().
     *
     * @param handler Обробник події встановлення з'єднання з сервером
     * @param arg Аргумент, який буде передано обробнику
     */
    void onConnect(ConnectHandler handler, void* arg);

    /**
     * @brief Встановлює обробник, який буде викликано після отримання повідомлення про помилку.
     * Правила синхронної відписки див. onGameData().
     *
     * @param handler Обробник події отримання помилки
     * @param arg Аргумент, який буде передано обробнику
     */
    void onError(ErrorHandler handler, void* arg);

    /**
     * @brief Встановлює обробник, який буде викликано після втрати з'єднання з сервером.
     * Виконується в задачі перевірки зв'язку. Правила синхронної відписки див. onGameData().
     *
     * @param handler Обробник події втрати з'єднання з сервером
     * @param arg Аргумент, який буде передано обробнику
     */
    void onDisconnect(DisconnectHandler handler, void* arg);

  protected:
    /** @brief Завершує сеанс із зовнішньої задачі, зберігаючи підписки для перепідключення. */
    void finishDisconnect();

    /**
     * @brief Чекає завершення виклику та замінює обробник разом із його аргументом.
     *
     * @param mask Біт підписки.
     * @param[in,out] slot Поле обробника.
     * @param[out] slot_arg Поле аргументу підписки.
     * @param[in,out] handler Новий обробник, який отримає попереднє значення після обміну.
     * @param arg Аргумент нового обробника.
     */
    template <typename Handler>
    void replaceHandler(uint8_t mask, Handler& slot, void*& slot_arg, Handler& handler, void* arg);

    struct HandlerGuard
    {
      /**
       * @brief Реєструє виклик, якщо клієнт не зупиняється і підписка не змінюється.
       * Кожну подію обробляє одна задача, тому для активного виклику достатньо одного біта.
       * Нуль у полі mask означає, що читати обробник не можна.
       *
       * @param[in,out] client Клієнт, який викликає обробник.
       * @param mask Біт підписки.
       */
      HandlerGuard(GameClient& client, uint8_t mask);
      
      /** @brief Позначає виклик завершеним. */
      ~HandlerGuard();
      HandlerGuard(const HandlerGuard&) = delete;
      HandlerGuard& operator=(const HandlerGuard&) = delete;

      GameClient& client;
      uint8_t mask;
    };

    void requestStop();
    void send(const UdpPacket& packet);
    void sendAck(uint8_t packet_id = 0);
    //
    void sendHandshake();
    void sendLogin();
    //
    void handlePacket(const UdpPacket& packet);
    void handleIncomingPacket(AsyncUDPPacket& packet);
    static void packetHandlerTask(void* arg);
    //
    static void onPacket(void* arg, AsyncUDPPacket& packet);
    //
    void handleCheckConnect();
    static void checkConnectTask(void* arg);
    //
    void handleConnect(const UdpPacket& packet);
    void handlePing();
    void handleServiceData(const UdpPacket& packet);
    //
    void invokeDataHandler(const UdpPacket& packet);
    void invokeConnectHandler();
    void invokeDisconnectHandler();
    void invokeErrorHandler(Error error);

    void handleGameStart(const UdpPacket& packet);
    void handleGameStop(const UdpPacket& packet);

  protected:
    AsyncUDP _client;
    IPAddress _server_ip;

    ConnectHandler _connect_handler{nullptr};
    DisconnectHandler _disconnect_handler{nullptr};
    DataHandler _data_handler{nullptr};
    ErrorHandler _error_handler{nullptr};
    GameStartHandler _start_handler{nullptr};
    GameStopHandler _stop_handler{nullptr};

    String _login;
    String _game_id;

    mutable SemaphoreHandle_t _udp_mutex{nullptr};
    SemaphoreHandle_t _disconnect_mutex{nullptr};
    SemaphoreHandle_t _check_stopped{nullptr};
    SemaphoreHandle_t _packet_stopped{nullptr};
    portMUX_TYPE _activity_lock = portMUX_INITIALIZER_UNLOCKED;
    portMUX_TYPE _lifecycle_lock = portMUX_INITIALIZER_UNLOCKED;

    QueueHandle_t _packet_queue{nullptr};

    TaskHandle_t _check_task_handler{nullptr};
    TaskHandle_t _packet_task_handler{nullptr};

    void* _connect_arg{nullptr};
    void* _disconnect_arg{nullptr};
    void* _data_arg{nullptr};
    void* _error_arg{nullptr};
    void* _start_arg{nullptr};
    void* _stop_arg{nullptr};

    unsigned long _last_act_time{0};
    uint32_t _active_callbacks{0};

    int16_t _last_packet_id{-1};
    bool _defer_ack{false};

    std::atomic<Status> _status{STATUS_DISCONNECTED};
    uint8_t _active_handlers{0};
    uint8_t _changing_handlers{0};

    std::atomic<bool> _is_freed{true};
    std::atomic<bool> _stop_requested{true};
    bool _wifi_was_enabled{false};
  };
}  // namespace pixeler
