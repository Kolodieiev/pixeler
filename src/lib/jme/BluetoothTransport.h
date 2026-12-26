#pragma once

#include "config/config.hpp"

#if JME_ENABLED

#include <AsyncUDP.h>

#include <memory>
#include <vector>

#include "defines.h"

namespace pixeler::jme
{
  class BluetoothTransport
  {
  public:
    enum class State : uint8_t
    {
      CLOSED,
      LISTENING,
      INQUIRY,
      INQUIRY_COMPLETE,
      SEARCHING,
      SERVICE_FOUND,
      SERVICE_NOT_FOUND,
      CONNECTING,
      CONNECTED,
      FAILED
    };

    BluetoothTransport();
    ~BluetoothTransport();
    BluetoothTransport(const BluetoothTransport&) = delete;
    BluetoothTransport& operator=(const BluetoothTransport&) = delete;

    /**
     * @brief Починає приймати один сеанс указаного сервісу в уже налаштованій мережі.
     *
     * @param service 16 байтів UUID сервісу.
     * @param device 6 байтів віртуальної адреси пристрою.
     * @param receive_mtu Максимальний розмір отриманого пакета.
     * @param transmit_mtu Максимальний розмір надісланого пакета.
     * @param transmit_required Чи розмір передачі явно задано в URL.
     * @return true після запуску UDP, false за помилки ресурсів або мережі.
     */
    bool listen(const uint8_t* service, const uint8_t* device, uint16_t receive_mtu, uint16_t transmit_mtu,
                bool transmit_required);

    /**
     * @brief Обмежує серверну сесію адресою клієнта, допущеного власником лобі.
     * Це обмеження не замінює перевірку доступу до Wi-Fi-мережі.
     *
     * @param address Адреса допущеного клієнта.
     * @return true якщо обмеження встановлено, false якщо сервер не очікує клієнта або адреса порожня.
     */
    bool limitPeer(const IPAddress& address);

    /**
     * @brief Асинхронно шукає сервери JME у вже підключеній мережі.
     *
     * @return true після запуску UDP, false за помилки ресурсів або мережі.
     */
    bool inquire();

    /**
     * @brief Забирає наступну знайдену адресу пристрою та сервера.
     *
     * @param[out] device Буфер на 6 байтів віртуальної адреси.
     * @param[out] address IP-адреса сервера.
     * @return true якщо знайдено наступний пристрій, false якщо нових результатів немає.
     */
    bool nextDevice(uint8_t* device, IPAddress& address);

    /**
     * @brief Починає асинхронне встановлення сеансу в уже підключеній мережі.
     * UUID та ідентифікатор сеансу не є автентифікацією або шифруванням.
     *
     * @param address Адреса сервера.
     * @param service 16 байтів UUID сервісу або nullptr для PSM 1001 прийнятого лобі.
     * @param wait_for_peer Чи очікувати відкриття сервісу до закриття каналу або втрати лобі.
     * @param receive_mtu Максимальний розмір отриманого пакета.
     * @param transmit_mtu Максимальний розмір надісланого пакета.
     * @param transmit_required Чи розмір передачі явно задано в URL.
     * @return true після запуску UDP, false за помилки ресурсів або мережі.
     */
    bool connect(const IPAddress& address, const uint8_t* service, bool wait_for_peer,
                 uint16_t receive_mtu, uint16_t transmit_mtu, bool transmit_required);

    /**
     * @brief Асинхронно перевіряє UUID сервісу віддаленого сервера в підключеній мережі.
     *
     * @param address Адреса сервера.
     * @param service 16 байтів UUID сервісу.
     * @return true після запуску пошуку, false за помилки ресурсів або мережі.
     */
    bool search(const IPAddress& address, const uint8_t* service);

    /**
     * @brief Обробляє отримані пакети, підтвердження та часові обмеження.
     * Усі методи сеансу викликаються з однієї задачі власника.
     */
    void update();

    /** @brief Завершує канал і знову приймає клієнта з чинними обмеженнями сервера. */
    void resumeListening();

    /** @brief Повідомляє іншу сторону про закриття та звільняє ресурси. */
    void close();

    /**
     * @brief Надсилає один пакет, якщо попередній уже підтверджено.
     *
     * @param data Байти пакета.
     * @param length Кількість байтів.
     * @return true якщо пакет прийнято до передачі, false якщо сеанс не готовий або пакет завеликий.
     */
    bool send(const uint8_t* data, uint16_t length);

    /**
     * @brief Забирає один отриманий пакет; надлишок, що не вмістився, відкидається.
     *
     * @param[out] data Буфер отримувача.
     * @param capacity Розмір буфера.
     * @param[out] length Кількість записаних байтів.
     * @return true якщо пакет був доступний, false якщо пакетів немає.
     */
    bool receive(uint8_t* data, uint16_t capacity, uint16_t& length);

    /**
     * @brief Повертає стан транспортного сеансу.
     *
     * @return Поточний стан.
     */
    State getState() const;

    /**
     * @brief Перевіряє наявність отриманого пакета.
     *
     * @return true якщо пакет очікує читання, false якщо буфер порожній.
     */
    bool isReady() const;

    /**
     * @brief Перевіряє, чи очікується підтвердження надісланого пакета.
     *
     * @return true під час очікування ACK, false якщо можна надіслати наступний пакет.
     */
    bool isSendPending() const;

    /**
     * @brief Повертає номер останньої передачі в цьому сеансі.
     *
     * @return Номер пакета, який отримав останній успішний виклик send().
     */
    uint32_t getSendSequence() const;

    /**
     * @brief Перевіряє UUID протоколу L2CAP у пошуковому запиті.
     *
     * @param uuid Повний 16-байтовий UUID.
     * @return true для UUID L2CAP, false для іншого UUID.
     */
    static bool isL2capUuid(const uint8_t* uuid);

    /**
     * @brief Повертає узгоджений максимальний розмір отриманого пакета.
     *
     * @return Розмір у байтах.
     */
    uint16_t getReceiveMtu() const;

    /**
     * @brief Повертає узгоджений максимальний розмір надісланого пакета.
     *
     * @return Розмір у байтах.
     */
    uint16_t getTransmitMtu() const;

  private:
    struct Packet;
    struct Peer
    {
      IPAddress address;
      uint8_t device[6];
    };

    /**
     * @brief Копіює UDP-пакет до черги без виклику VM із мережевої задачі.
     *
     * @param arg Транспортний сеанс.
     * @param packet Отриманий пакет.
     */
    static void onPacket(void* arg, AsyncUDPPacket& packet);

    /**
     * @brief Виділяє ресурси та запускає UDP-порт.
     *
     * @param port Локальний UDP-порт.
     * @param service UUID сервісу або nullptr для прямого підключення.
     * @return true після запуску, false за помилки.
     */
    bool begin(uint16_t port, const uint8_t* service);

    /**
     * @brief Обробляє один пакет у задачі власника.
     *
     * @param[in,out] received Отриманий пакет, який можна перенести в чергу читання.
     */
    void handlePacket(std::unique_ptr<Packet>& received);

    /**
     * @brief Надсилає службовий або ігровий пакет поточному учаснику.
     *
     * @param type Тип пакета.
     * @param sequence Номер пакета.
     * @param data Дані або nullptr для порожнього пакета.
     * @param length Кількість байтів даних.
     * @return true якщо UDP прийняв пакет, false за помилки відправлення.
     */
    bool sendFrame(uint8_t type, uint32_t sequence, const uint8_t* data, uint16_t length);

    /** @brief Надсилає запит встановлення з'єднання з параметрами MTU за потреби. */
    void sendHello();

    /** @brief Повторює відповідь на запит встановлення з'єднання. */
    void sendWelcome();

    AsyncUDP _udp;
    std::unique_ptr<uint8_t[]> _send_buffer;
    std::vector<std::unique_ptr<Packet>> _received_packets;
    std::unique_ptr<uint8_t[]> _wire_buffer;
    QueueHandle_t _queue{nullptr};
    portMUX_TYPE _callback_lock = portMUX_INITIALIZER_UNLOCKED;
    IPAddress _peer;
    IPAddress _allowed_peer;
    std::vector<Peer> _devices;
    uint8_t _service[16]{};
    uint8_t _device[6]{};
    uint32_t _session{0};
    uint32_t _retired_session{0};
    uint32_t _send_sequence{0};
    uint32_t _receive_sequence{0};
    uint32_t _last_send_ms{0};
    uint32_t _last_receive_ms{0};
    uint32_t _last_ping_ms{0};
    uint32_t _inquiry_start_ms{0};
    uint32_t _next_device{0};
    uint32_t _active_callbacks{0};
    uint16_t _peer_port{0};
    uint16_t _send_length{0};
    uint16_t _requested_receive_mtu{512};
    uint16_t _requested_transmit_mtu{512};
    uint16_t _receive_mtu{512};
    uint16_t _transmit_mtu{512};
    uint8_t _retries{0};
    State _state{State::CLOSED};
    bool _send_pending{false};
    bool _received_any{false};
    bool _wait_for_peer{false};
    bool _direct_connect{false};
    bool _peer_limited{false};
    bool _closing{true};
    bool _extended_welcome{false};
    bool _transmit_required{false};
  };
}  // namespace pixeler::jme

#endif  // JME_ENABLED
