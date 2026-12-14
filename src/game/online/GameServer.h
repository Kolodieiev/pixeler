#pragma once
#include <AsyncUDP.h>

#include <atomic>
#include <unordered_map>
#include <vector>

#include "AckTracker.h"
#include "ClientSession.h"
#include "UdpPacket.h"
#include "defines.h"

namespace pixeler
{
  class GameServer
  {
  public:
    /**
     * @brief Тип обробника, який може бути викликано сервером у разі отримання нового запиту на авторизацію від клієнта.
     *
     */
    using AcceptHandler = std::function<void(const String& name, void* arg)>;

    /**
     * @brief Тип обробника, який може бути викликано сервером у разі втрати з'єднання з одним із клієнтів.
     *
     */
    using DisconnectHandler = std::function<void(const IPAddress& client_ip, void* arg)>;

    /**
     * @brief Тип обробника, який може бути викликано сервером у разі отримання пакета даних від одного із клієнтів.
     *
     */
    using DataHandler = std::function<void(const ClientSession& session, const UdpPacket& packet, void* arg)>;

    GameServer();
    ~GameServer();

    /**
     * @brief Запускає сервер з вказаними параметрами.
     * Самостійно вмикає WiFi модуль, якщо is_local == true.
     * Інакше очікує, що з'єднання з точкою доступу вже встановлено.
     *
     * @param game_ID Ідентифікатор сервера гри
     * @param server_name Ім'я сервера, яке буде встановлено як ім'я точки доступу
     * @param pwd Пароль точки доступу
     * @param max_clients Максимальна кількість клієнтів від 1 до 10 включно
     * @param is_local Встановлює прапор, який вказує, чи буде сервер запущено на власній точці доступу(true), або ж в мережі іншого маршрутизатора(false)
     * @param wifi_chan Канал WiFi
     * @return true - Якщо сервер успішно запущено. false - інакше
     */
    bool begin(const String& game_ID, const String& server_name, const String& pwd, uint8_t max_clients = 1, bool is_local = true, uint8_t wifi_chan = 6);

    /**
     * @brief Зупиняє сервер, чекає завершення обробників і скидає всі підписки.
     * Скидає підписки навіть до begin(). Перед повторним запуском встановіть їх заново.
     * Зупиняйте сервер із задачі власника, коли інші зовнішні задачі вже не викликають
     * його методи. Виклик stop() або знищення сервера з його обробника перезапускає пристрій.
     *
     */
    void stop();

    /**
     * @brief Вмикає можливість авторизації клієнтів, якщо на сервері доступні вільні слоти.
     *
     */
    void open();

    /**
     * @brief Вимикає можливість авторизації нових клієнтів.
     *
     */
    void close();

    /**
     * @brief Змінює стан сервера(закритий/відкритий) на протилежний.
     *
     */
    void toggle();

    /**
     * @brief Повертає значення прапора, який вказує на поточний стан можливості авторизації клієнтів на сервері.
     *
     * @return true - Якщо авторизація відкрита. false - інакше
     */
    bool isOpen() const;

    /**
     * @brief Повертає значення, яке вказує чи заповнено усі слоти сервера.
     *
     * @return true - Якщо усі слоти заповнено клієнтами
     * @return false - Якщо лишаються вільні слоти
     */
    bool isFull() const;

    /**
     * @brief Повертає віддалену IP-адресу клієнта по його імені.
     *
     * @param client_name Ім'я клієнта
     * @return IPAddress - Віддалена IP-адреса клієнта.
     * Або 0 якщо клієнт з таким іменем не авторизований
     */
    IPAddress getClientIP(const String& client_name);

    /**
     * @brief Видаляє сеанс клієнта з сервера за вказаним ім'ям.
     * Якщо клієнт був підтверджений, після його видалення буде викликано onDisconnect.
     *
     * @param client_name Рядок, що містить ім'я клієнта
     */
    void removeSession(const String& client_name);

    /**
     * @brief Видаляє сеанс клієнта з сервера за вказаною віддаленою ip-адресою.
     * Якщо клієнт був підтверджений, після його видалення буде викликано onDisconnect.
     *
     * @param remote_ip Віддалена ip-адреса клієнта
     */
    void removeSession(const IPAddress& remote_ip);

    /**
     * @brief Підтверджує або відхиляє приєднання клієнта в залежності від результату його схвалення.
     *
     * @param client_name Ім'я клієнта
     * @param is_accepted Результат схвалення
     */
    void resolveJoin(const String& client_name, bool is_accepted);

    /**
     * @brief Формує та надсилає всім авторизованим клієнтам повідомлення про початок гри.
     *
     */
    void broadcastStartGame();

    /**
     * @brief Формує та надсилає всім авторизованим клієнтам повідомлення про завершення гри.
     *
     */
    void broadcastStopGame();

    /**
     * @brief Формує та надсилає пакет усім підключеним клієнтам.
     *
     * @param type Тип пакета
     * @param subtype Підтип основго типу пакета
     * @param data_size Розмір даних
     * @param data Дані, що будуть додані до пакета
     */
    bool broadcast(UdpPacket::PacketType type, uint8_t subtype = 0, size_t data_size = 0, const void* data = nullptr);

    /**
     * @brief Формує та надсилає пакет за вказаною сесією клієнта.
     *
     * @param session Вказівник на клієнтську сесію
     * @param type Тип пакета
     * @param subtype Підтип основго типу пакета
     * @param data_size Розмір даних
     * @param data Дані, що будуть додані до пакета
     */
    bool send(const ClientSession& session, UdpPacket::PacketType type, uint8_t subtype = 0, size_t data_size = 0, const void* data = nullptr);

    /**
     * @brief Формує та надсилає пакет за вказаною віддаленою IP-адресою клієнта.
     *
     * @param remote_ip Віддалена IP-адреса клієнта
     * @param type Тип пакета
     * @param subtype Підтип основго типу пакета
     * @param data_size Розмір даних
     * @param data Дані, що будуть додані до пакета
     */
    bool send(const IPAddress& remote_ip, UdpPacket::PacketType type, uint8_t subtype = 0, size_t data_size = 0, const void* data = nullptr);

    /**
     * @brief Повторно надсилає останній пакет клієнтам, які не надіслали ACK-пакет.
     * Можна викликати щокадру: повтори обмежено інтервалом у 50 мс.
     * Видаляє всіх клієнтів, які не надіслали ACK, за відповідну кількість запитів.
     * Якщо клієнт був підтверджений, після його видалення буде викликано onDisconnect.
     *
     */
    void requestAcks();

    /**
     * @brief Перевіряє, чи всі клієнти надіслали ACK на попередній пакет.
     *
     * @return true - Якщо всі клієнти відповіли на попередній пакет.
     * false - Інакше
     */
    bool isAllAcked() const;

    /**
     * @brief Встановлює обробник запиту на авторизацію. Без обробника сервер відхиляє запит.
     *
     * Правила для onAccept(), onDisconnect() та onGameData():
     * - Підписку можна встановити до begin(). Для відписки передайте (nullptr, nullptr).
     * - Заміна або відписка чекає завершення всіх викликів попереднього обробника
     *   цієї події. Під час заміни нові події цього типу обробляються як без підписки.
     * - Перед знищенням отримувача скиньте всі його підписки. Відписка не скасовує
     *   роботу, яку обробник сам передав в іншу чергу, наприклад через post().
     * - Обробники можуть виконуватися паралельно або вкладено. Не чекайте в них
     *   задачу, яка відписується. Зміна будь-якої підписки цього сервера або stop()
     *   з його обробника призведе до перезапуску пристрою.
     * - Посилання на дані події дійсні лише під час виклику. Для відкладеної
     *   обробки скопіюйте потрібні дані.
     *
     * @param handler Обробник у задачі пакетів або nullptr для синхронної відписки.
     * @param arg Аргумент обробника. Сервер не володіє об'єктом за цим вказівником.
     */
    void onAccept(AcceptHandler handler, void* arg);

    /**
     * @brief Встановлює обробник відключення авторизованого клієнта.
     * Виконується в задачі, яка видалила сесію, зокрема всередині removeSession()
     * або requestAcks(). Навіть post() може виконатися одразу в цій самій задачі.
     * Перед знищенням отримувача відпишіться поза обробником. Правила див. onAccept().
     *
     * @param handler Обробник або nullptr для синхронної відписки.
     * @param arg Аргумент обробника без передачі права власності.
     */
    void onDisconnect(DisconnectHandler handler, void* arg);

    /**
     * @brief Встановлює обробник ігрових даних авторизованого клієнта.
     * Не зберігайте посилання на сесію та пакет після повернення з обробника.
     * Перед знищенням отримувача відпишіться поза обробником. Правила див. onAccept().
     *
     * @param handler Обробник у задачі пакетів або nullptr для синхронної відписки.
     * @param arg Аргумент обробника без передачі права власності.
     */
    void onGameData(DataHandler handler, void* arg);

    /**
     * @brief Копіює імена авторизованих клієнтів під м'ютексом сесій.
     *
     * @return Незалежний знімок імен активних клієнтів або порожній список до запуску сервера.
     */
    std::vector<String> getClientNames() const;

    /**
     * @brief Повертає вказівник на список клієнтів. Для побудови меню використовуйте getClientNames().
     * Під час взаємодії зі списком, асинхронність не забезпечується.
     *
     * @return const std::unordered_map<uint32_t, ClientSession>*
     */
    const std::unordered_map<uint32_t, ClientSession>* getClients() const;

    /**
     * @brief Повертає локальну ip-адресу сервера.
     *
     * @return String
     */
    String getServerIP() const;

    /**
     * @brief Повертає ім'я сервера.
     *
     * @return String
     */
    String getName() const;

  protected:
    /** @brief Закриває лобі й видаляє непідтверджені сесії під уже взятим м'ютексом сесій. */
    void closeUnsafe();

    ClientSession* findSession(const IPAddress& remote_ip);
    ClientSession* findSession(const String& name);

    const ClientSession* findSession(const IPAddress& remote_ip) const;
    const ClientSession* findSession(const String& name) const;

    ClientSession* findSessionUnsafe(const IPAddress& remote_ip);

    bool removeSessionUnsafe(const IPAddress& remote_ip);
    //
    void handlePacket(const UdpPacket& packet);
    void handleIncomingPacket(AsyncUDPPacket& packet);
    static void packetHandlerTask(void* arg);
    //
    static void onPacket(void* arg, AsyncUDPPacket& packet);
    //
    void handleHandshake(const UdpPacket& packet);
    void handleLogin(const UdpPacket& packet);
    bool openSession(const UdpPacket& packet);
    //
    void sendNameRespMsg(const IPAddress& remote_ip, uint16_t port, const String& client_name, bool result);
    void sendIncorrectName(const IPAddress& remote_ip, uint16_t port);
    void sendBusy(const UdpPacket& packet);
    //
    void invokeDataHandler(const ClientSession& session, const UdpPacket& packet);
    void handleAck(const UdpPacket& packet);
    void invokeDisconnectHandler(const IPAddress& remote_ip);
    void invokeAcceptHandler(const IPAddress& remote_ip, uint16_t port, const String& client_name);
    //
    void pingClients();
    static void pingClientsTask(void* arg);
    //
  protected:
    bool broadcast(UdpPacket&& packet);
    bool broadcastGameEvent(uint8_t subtype);
    bool send(const IPAddress& remote_ip, UdpPacket&& packet);
    bool send(const ClientSession& session, UdpPacket&& packet);
    void sendUnacked(const UdpPacket& packet, const IPAddress& remote_ip);
    void sendUnacked(const UdpPacket& packet, const IPAddress& remote_ip, uint16_t port);
    void sendUnackedUnsafe(const UdpPacket& packet, const IPAddress& remote_ip);
    void sendUnackedUnsafe(const UdpPacket& packet, const IPAddress& remote_ip, uint16_t port);

  protected:
    struct CallbackContext
    {
      /**
       * @brief Реєструє виклик до виходу з області видимості. Якщо task == nullptr,
       * сервер зупиняється або підписка змінюється і читати обробник не можна.
       *
       * @param[in,out] server Сервер, який відстежує виклик.
       * @param handler Адреса поля обробника або nullptr для вхідного UDP-пакета.
       */
      CallbackContext(GameServer& server, const void* handler);

      /** @brief Вилучає активний виклик зі списку сервера. */
      ~CallbackContext();

      CallbackContext(const CallbackContext&) = delete;
      CallbackContext& operator=(const CallbackContext&) = delete;

      GameServer& server;
      const void* handler;
      TaskHandle_t task;
      CallbackContext* next{nullptr};
    };

    /** @brief Перезапускає пристрій, якщо задача збирається чекати завершення власного виклику. */
    void ensureOutsideCallback();

    /**
     * @brief Закриває доступ до підписки, чекає її активні виклики та замінює пару обробник–аргумент.
     *
     * @param[in,out] slot Поле обробника, адреса якого визначає підписку.
     * @param[out] slot_arg Поле аргументу підписки.
     * @param[in,out] handler Новий обробник, який отримає попереднє значення після обміну.
     * @param arg Аргумент нового обробника.
     */
    template <typename Handler>
    void replaceHandler(Handler& slot, void*& slot_arg, Handler& handler, void* arg);

    AsyncUDP _server;
    UdpPacket _last_packet;
    std::unordered_map<uint32_t, ClientSession> _sessions;
    AckTracker _ack_tracker;

    AcceptHandler _accept_handler{nullptr};
    DisconnectHandler _disconnect_handler{nullptr};
    DataHandler _data_handler{nullptr};

    String _server_name;
    String _game_id;
    String _server_ip;

    TaskHandle_t _ping_task_handler{nullptr};
    TaskHandle_t _packet_task_handler{nullptr};

    mutable SemaphoreHandle_t _sessions_mutex{nullptr};
    mutable SemaphoreHandle_t _udp_mutex{nullptr};
    SemaphoreHandle_t _ping_stopped{nullptr};
    SemaphoreHandle_t _packet_stopped{nullptr};

    QueueHandle_t _packet_queue{nullptr};
    portMUX_TYPE _lifecycle_lock = portMUX_INITIALIZER_UNLOCKED;
    CallbackContext* _callbacks{nullptr};
    const void* _changing_handler{nullptr};

    void* _accept_arg{nullptr};
    void* _disconnect_arg{nullptr};
    void* _data_arg{nullptr};

    uint32_t _last_send_ms{0};
    uint8_t _last_packet_id{0};
    uint8_t _resend_counter{0};

    uint8_t _max_clients{1};
    uint8_t _accepted_sessions_num{0};

    bool _is_open{false};
    std::atomic<bool> _is_freed{true};
    bool _is_busy{false};
    bool _wifi_was_enabled{false};
  };
}  // namespace pixeler
