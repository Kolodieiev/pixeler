#pragma once
#include <IPAddress.h>

#include "UdpPacket.h"
#include "defines.h"

namespace pixeler
{
  class ClientSession
  {
  public:
    /**
     * @brief Створює новий об'єкт сесії клієнта.
     *
     * @param remote_IP Віддалена IP-адреса клієнта
     * @param port Порт клієнта
     */
    ClientSession(IPAddress remote_IP, uint16_t port);

    ClientSession(ClientSession&& other) noexcept;
    ClientSession& operator=(ClientSession&& other) noexcept;

    ClientSession(const ClientSession&) = delete;
    ClientSession& operator=(const ClientSession&) = delete;

    /**
     * @brief Повертає віддалену IP-адресу клієнта.
     *
     * @return IPAddress
     */
    IPAddress getIP() const;

    /**
     * @brief Повертає порт клієнта.
     *
     * @return uint16_t
     */
    uint16_t getPort() const;

    /**
     * @brief Повертає поточний стан підключення.
     *
     * @return true - якщо клієнт відповів на ping-пакет протягом останніх 3 сек. false - інакше
     */
    bool isConnected() const;

    /**
     * @brief Перевіряє чи потрібно оновити з'єднання з клієнтом,
     * на підставі того наскільки давно клієнт відповідав через цю сесію.
     *
     * @return true - Якщо клієнт не звертався до сервера понад 2 сек.
     * false - Інакше
     */
    bool needsPing() const;

    /**
     * @brief Повертає ім'я клієнта.
     *
     * @return String
     */
    String getName() const;

    /**
     * @brief Порівнює ім'я клієнта з переданим рядком.
     *
     * @param name Рядок, з яким буде порівняно ім'я клієнта
     * @return true - якщо рядок побайтово ідентичний з ім'ям клієнта. false - інакше
     */
    bool hasName(const String& name) const;

    /**
     * @brief Порівнює клінтські сесії на основі віддаленої IP-адреси.
     *
     * @param session
     * @return true - якщо віддалені IP-адреси сесії збігаються. false - інакше
     */
    bool is(const ClientSession& session) const;

    /**
     * @brief Порівнює клінтські сесії на основі віддаленої IP-адреси.
     *
     * @param remote_ip Віддалена IP-адреса іншої сесії
     * @return true - якщо віддалені IP-адреси сесії збігаються. false - інакше
     */
    bool is(const IPAddress& remote_ip) const;

  private:
    friend class GameServer;

    /**
     * @brief Встановлює прапор, який вказує, що клієнта з цією сесією було авторизовано на сервері.
     *
     */
    void accept();

    /**
     * @brief Повертає стан прапора, який вказує чи було авторизовано клієнта з цією сесією на сервері.
     *
     * @return true - якщо клієнт авторизований на сервері. false - інакше
     */
    bool isAccepted() const;

    /**
     * @brief Продовжує підключення сесії.
     *
     */
    void prolong();

    /**
     * @brief Встановлює ім'я клієнта з цією сесією.
     *
     * @param name
     */
    void setName(const String& name);

  protected:
    ClientSession() {}

  protected:
    IPAddress _remote_IP;
    String _name;
    unsigned long _last_act_time{0};
    uint16_t _port{0};
    bool _is_accepted{false};
    bool _in_use{false};
    bool _is_removed{false};
  };
}  // namespace pixeler
