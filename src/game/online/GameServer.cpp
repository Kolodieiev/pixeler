#include "GameServer.h"

#include <algorithm>

#include "manager/WiFiManager.h"
#include "util/MutexGuard.h"

namespace pixeler
{
  static const uint8_t MAX_RESEND_COUNT{20};
  static const uint8_t MAX_CLIENT_NAME_LEN{40};
  static constexpr uint32_t ACK_RETRY_INTERVAL{50U};

#ifndef GAME_SERVER_PORT
#define GAME_SERVER_PORT 7777
#endif  // #ifndef GAME_SERVER_PORT

#ifndef SERVER_PACKS_QUEUE_SIZE
#define SERVER_PACKS_QUEUE_SIZE 32
#endif  // #ifndef SERVER_PACKS_QUEUE_SIZE

  GameServer::GameServer()
  {
    // Виправлення помилки assert failed: tcpip_api_call (Invalid mbox)
    _wifi_was_enabled = _wifi.isEnabled();

    if (!_wifi_was_enabled)
      _wifi.enable();
  }

  GameServer::~GameServer()
  {
    stop();

    if (!_wifi_was_enabled)
      _wifi.disable();
    else
      _wifi.enable();
  }

  // ------------------------------------------------------------------------------------------------------------------------------

  bool GameServer::begin(const String& game_ID, const String& server_name, const String& pwd, uint8_t max_connection, bool is_local, uint8_t wifi_chan)
  {
    if (!__atomic_load_n(&_is_freed, __ATOMIC_ACQUIRE))
    {
      log_e("Сервер вже запущено");
      return false;
    }

    _game_id = game_ID;
    _max_clients = std::clamp<uint8_t>(max_connection, 1, MAX_WIFI_CONNECTION);
    _ack_tracker.init(_max_clients);
    _last_packet_id = 0;
    _resend_counter = 0;
    _accepted_sessions_num = 0;
    _is_open = false;
    _is_busy = false;

    if (is_local)
    {
      String serv_name{server_name};
      String password{pwd};
      if (!_wifi.createAP(serv_name, password, MAX_WIFI_CONNECTION, wifi_chan))
        return false;
    }
    else if (!_wifi.isConnected())
    {
      log_e("%s", STR_ROUTER_NOT_CONNECTED);
      return false;
    }

    _server_ip = "http://";
    _server_ip += _wifi.getIP();

    log_i("Game server address: %s", _server_ip.c_str());

    _server_name = server_name;

    _sessions_mutex = xSemaphoreCreateMutex();
    _udp_mutex = xSemaphoreCreateMutex();

    if (!_sessions_mutex)
    {
      log_e("Не вдалося створити _sessions_mutex");
      esp_restart();
    }

    if (!_udp_mutex)
    {
      log_e("Не вдалося створити _udp_mutex");
      esp_restart();
    }

    _packet_queue = xQueueCreate(SERVER_PACKS_QUEUE_SIZE, sizeof(UdpPacket*));

    if (!_packet_queue)
    {
      log_e("Не вдалося створити _packet_queue");
      esp_restart();
    }

    _ping_stopped = xSemaphoreCreateBinary();
    _packet_stopped = xSemaphoreCreateBinary();
    if (!_ping_stopped || !_packet_stopped)
    {
      log_e("Не вдалося створити семафори завершення задач");
      esp_restart();
    }

    __atomic_store_n(&_is_freed, false, __ATOMIC_RELEASE);

    _server.onPacket(onPacket, this);
    if (!_server.listen(GAME_SERVER_PORT))
    {
      log_e("Не вдалося запустити UDP-сервер");
      stop();
      return false;
    }

    xTaskCreatePinnedToCore(pingClientsTask, "pingCl", (1024 / 2) * 7, this, 10, &_ping_task_handler, 1);
    xTaskCreatePinnedToCore(packetHandlerTask, "packHndl", (1024 / 2) * 20, this, 10, &_packet_task_handler, 1);

    if (!_ping_task_handler)
    {
      log_e("Не вдалося запустити pingClientsTask");
      esp_restart();
    }

    if (!_packet_task_handler)
    {
      log_e("Не вдалося запустити packetHandlerTask");
      esp_restart();
    }

    return true;
  }

  void GameServer::ensureOutsideCallback()
  {
    TaskHandle_t current_task = xTaskGetCurrentTaskHandle();
    bool in_callback = false;
    portENTER_CRITICAL(&_lifecycle_lock);
    for (CallbackContext* context = _callbacks; context; context = context->next)
    {
      if (context->task == current_task)
      {
        in_callback = true;
        break;
      }
    }
    portEXIT_CRITICAL(&_lifecycle_lock);

    if (in_callback)
    {
      log_e("Не можна змінювати підписки або зупиняти сервер із його обробника");
      esp_restart();
    }
  }

  void GameServer::stop()
  {
    ensureOutsideCallback();
    TaskHandle_t current_task = xTaskGetCurrentTaskHandle();
    if (current_task == _ping_task_handler || current_task == _packet_task_handler)
    {
      log_e("Не можна зупинити сервер із його задачі");
      esp_restart();
    }

    portENTER_CRITICAL(&_lifecycle_lock);
    const bool was_freed = __atomic_load_n(&_is_freed, __ATOMIC_ACQUIRE);
    __atomic_store_n(&_is_freed, true, __ATOMIC_RELEASE);
    portEXIT_CRITICAL(&_lifecycle_lock);

    if (!was_freed)
      _server.onPacket([](AsyncUDPPacket& packet) {});

    while (true)
    {
      portENTER_CRITICAL(&_lifecycle_lock);
      const bool callbacks_finished = _callbacks == nullptr;
      portEXIT_CRITICAL(&_lifecycle_lock);
      if (callbacks_finished)
        break;

      delay(1);
    }

    _accept_handler = nullptr;
    _disconnect_handler = nullptr;
    _data_handler = nullptr;
    _accept_arg = nullptr;
    _disconnect_arg = nullptr;
    _data_arg = nullptr;
    if (was_freed)
      return;

    if (_ping_task_handler)
    {
      xSemaphoreTake(_ping_stopped, portMAX_DELAY);
      _ping_task_handler = nullptr;
    }

    if (_packet_task_handler)
    {
      UdpPacket* wake_packet = nullptr;
      xQueueSend(_packet_queue, &wake_packet, 0);
      xSemaphoreTake(_packet_stopped, portMAX_DELAY);
      _packet_task_handler = nullptr;
    }

    _server.close();
    _sessions.clear();
    _is_open = false;
    _is_busy = false;
    _accepted_sessions_num = 0;
    _resend_counter = 0;

    if (_sessions_mutex)
    {
      vSemaphoreDelete(_sessions_mutex);
      _sessions_mutex = nullptr;
    }

    if (_packet_queue)
    {
      UdpPacket* packet{nullptr};
      while (xQueueReceive(_packet_queue, &packet, 0) == pdPASS)
        delete packet;

      vQueueDelete(_packet_queue);
      _packet_queue = nullptr;
    }

    if (_udp_mutex)
    {
      vSemaphoreDelete(_udp_mutex);
      _udp_mutex = nullptr;
    }

    vSemaphoreDelete(_ping_stopped);
    _ping_stopped = nullptr;
    vSemaphoreDelete(_packet_stopped);
    _packet_stopped = nullptr;

    _wifi.disable();
  }
  // ------------------------------------------------------------------------------------------------------------------------------

  void GameServer::open()
  {
    if (!_sessions_mutex)
      return;

    MutexGuard sess_lock(_sessions_mutex);
    _is_open = true;
    log_i("Сервер відкрито");
  }

  void GameServer::close()
  {
    if (!_sessions_mutex)
      return;

    MutexGuard sess_lock(_sessions_mutex);
    if (_is_open)
      closeUnsafe();
  }

  void GameServer::closeUnsafe()
  {
    _is_open = false;
    _is_busy = false;

    for (auto it = _sessions.begin(), last_it = _sessions.end(); it != last_it;)
    {
      if (!it->second._is_removed && !it->second.isAccepted())
      {
        const IPAddress remote_ip = it->second.getIP();
        ++it;
        removeSessionUnsafe(remote_ip);
      }
      else
      {
        ++it;
      }
    }

    log_i("Сервер закрито");
  }

  void GameServer::toggle()
  {
    if (!_sessions_mutex)
      return;

    MutexGuard sess_lock(_sessions_mutex);
    if (_is_open)
      closeUnsafe();
    else
      _is_open = true;
  }

  bool GameServer::isOpen() const
  {
    if (!_sessions_mutex)
      return false;

    MutexGuard sess_lock(_sessions_mutex);
    return _is_open;
  }

  bool GameServer::isFull() const
  {
    if (!_sessions_mutex)
      return false;

    MutexGuard sess_lock(_sessions_mutex);
    return _accepted_sessions_num >= _max_clients;
  }

  void GameServer::broadcastStartGame()
  {
    close();
    if (broadcastGameEvent(UdpPacket::SUBTYPE_START_GAME))
      log_i("Повідомлення про ПОЧАТОК гри розіслано");
  }

  void GameServer::broadcastStopGame()
  {
    if (broadcastGameEvent(UdpPacket::SUBTYPE_STOP_GAME))
      log_i("Повідомлення про ЗАВЕРШЕННЯ гри розіслано");
  }

  // ------------------------------------------------------------------------------------------------------------------------------

  bool GameServer::broadcastGameEvent(uint8_t subtype)
  {
    while (!__atomic_load_n(&_is_freed, __ATOMIC_ACQUIRE))
    {
      if (broadcast(UdpPacket::TYPE_SERVICE_DATA, subtype))
        return true;

      requestAcks();
      delay(ACK_RETRY_INTERVAL);
    }

    return false;
  }

  bool GameServer::broadcast(UdpPacket::PacketType type, uint8_t subtype, size_t data_size, const void* data)
  {
    UdpPacket pack(data_size);
    pack.setType(type);
    pack.setSubtype(subtype);
    pack.write(data, data_size);

    return broadcast(std::move(pack));
  }

  bool GameServer::broadcast(UdpPacket&& packet)
  {
    MutexGuard sess_lock(_sessions_mutex);

    if (!_ack_tracker.isAllAcked())
      return false;

    _last_packet = std::move(packet);
    _last_packet.setID(++_last_packet_id);
    _resend_counter = 0;
    _last_send_ms = millis();

    _ack_tracker.resetAllAcks();

    MutexGuard udp_lock(_udp_mutex);
    for (auto it = _sessions.begin(), last_it = _sessions.end(); it != last_it; ++it)
    {
      if (!it->second._is_removed && it->second.isAccepted())
        _server.writeTo(_last_packet.raw(), _last_packet.length(), it->second.getIP(), it->second.getPort());
    }

    return true;
  }

  bool GameServer::send(const ClientSession& session, UdpPacket::PacketType type, uint8_t subtype, size_t data_size, const void* data)
  {
    UdpPacket pack(data_size);
    pack.setType(type);
    pack.setSubtype(subtype);
    pack.write(data, data_size);

    return send(session, std::move(pack));
  }

  bool GameServer::send(const IPAddress& remote_ip, UdpPacket::PacketType type, uint8_t subtype, size_t data_size, const void* data)
  {
    UdpPacket pack(data_size);
    pack.setType(type);
    pack.setSubtype(subtype);
    pack.write(data, data_size);

    return send(remote_ip, std::move(pack));
  }

  bool GameServer::send(const IPAddress& remote_ip, UdpPacket&& packet)
  {
    MutexGuard sess_lock(_sessions_mutex);

    ClientSession* session = findSessionUnsafe(remote_ip);
    if (!session || !session->isAccepted())
      return false;

    if (!_ack_tracker.isAllAcked())
      return false;

    _last_packet = std::move(packet);
    _last_packet.setID(++_last_packet_id);
    _resend_counter = 0;
    _last_send_ms = millis();

    _ack_tracker.resetAck(remote_ip);

    MutexGuard udp_lock(_udp_mutex);
    _server.writeTo(_last_packet.raw(), _last_packet.length(), remote_ip, session->getPort());

    return true;
  }

  bool GameServer::send(const ClientSession& session, UdpPacket&& packet)
  {
    MutexGuard sess_lock(_sessions_mutex);

    if (session._is_removed || !session.isAccepted())
      return false;

    if (!_ack_tracker.isAllAcked())
      return false;

    _last_packet = std::move(packet);
    _last_packet.setID(++_last_packet_id);
    _resend_counter = 0;
    _last_send_ms = millis();

    _ack_tracker.resetAck(session.getIP());

    MutexGuard udp_lock(_udp_mutex);
    _server.writeTo(_last_packet.raw(), _last_packet.length(), session.getIP(), session.getPort());

    return true;
  }

  void GameServer::requestAcks()
  {
    std::vector<IPAddress> clients;
    size_t disconnected_count = 0;

    {
      MutexGuard sess_lock(_sessions_mutex);

      const uint32_t now = millis();
      if (_ack_tracker.isAllAcked() || now - _last_send_ms < ACK_RETRY_INTERVAL)
        return;

      clients = _ack_tracker.getUnackedClients();
      if (_resend_counter < MAX_RESEND_COUNT)
      {
        _last_send_ms = now;
        ++_resend_counter;

        MutexGuard udp_lock(_udp_mutex);

        for (const auto& client_ip : clients)
          sendUnackedUnsafe(_last_packet, client_ip);

        return;
      }

      for (const auto& client_ip : clients)
      {
        if (removeSessionUnsafe(client_ip))
          clients[disconnected_count++] = client_ip;
      }

      _resend_counter = 0;
    }

    for (size_t i = 0; i < disconnected_count; ++i)
      invokeDisconnectHandler(clients[i]);
  }

  bool GameServer::isAllAcked() const
  {
    MutexGuard sess_lock(_sessions_mutex);
    return _ack_tracker.isAllAcked();
  }

  void GameServer::sendUnacked(const UdpPacket& packet, const IPAddress& remote_ip)
  {
    uint16_t port = 0;

    {
      MutexGuard sess_lock(_sessions_mutex);
      ClientSession* session = findSessionUnsafe(remote_ip);
      if (!session)
        return;

      port = session->getPort();
    }

    sendUnacked(packet, remote_ip, port);
  }

  void GameServer::sendUnacked(const UdpPacket& packet, const IPAddress& remote_ip, uint16_t port)
  {
    xSemaphoreTake(_udp_mutex, portMAX_DELAY);
    sendUnackedUnsafe(packet, remote_ip, port);
    xSemaphoreGive(_udp_mutex);
  }

  void GameServer::sendUnackedUnsafe(const UdpPacket& packet, const IPAddress& remote_ip)
  {
    ClientSession* session = findSessionUnsafe(remote_ip);
    if (session)
      sendUnackedUnsafe(packet, remote_ip, session->getPort());
  }

  void GameServer::sendUnackedUnsafe(const UdpPacket& packet, const IPAddress& remote_ip, uint16_t port)
  {
    _server.writeTo(packet.raw(), packet.length(), remote_ip, port);
  }

  // ------------------------------------------------------------------------------------------------------------------------------

  IPAddress GameServer::getClientIP(const String& client_name)
  {
    MutexGuard sess_lock(_sessions_mutex);

    for (auto it = _sessions.begin(), last_it = _sessions.end(); it != last_it; ++it)
    {
      if (!it->second._is_removed && it->second.isAccepted() && it->second.hasName(client_name))
      {
        IPAddress ip = it->second.getIP();
        return ip;
      }
    }

    return IPAddress();
  }

  void GameServer::removeSession(const String& client_name)
  {
    IPAddress remote_ip;
    bool is_removed = false;

    {
      MutexGuard sess_lock(_sessions_mutex);

      for (auto it = _sessions.begin(), last_it = _sessions.end(); it != last_it; ++it)
      {
        if (!it->second._is_removed && it->second.isAccepted() && it->second.hasName(client_name))
        {
          remote_ip = it->second.getIP();
          is_removed = removeSessionUnsafe(remote_ip);
          break;
        }
      }
    }

    if (is_removed)
      invokeDisconnectHandler(remote_ip);
  }

  void GameServer::removeSession(const IPAddress& remote_ip)
  {
    bool is_accepted = false;

    {
      MutexGuard sess_lock(_sessions_mutex);
      is_accepted = removeSessionUnsafe(remote_ip);
    }

    if (is_accepted)
      invokeDisconnectHandler(remote_ip);
  }

  bool GameServer::removeSessionUnsafe(const IPAddress& remote_ip)
  {
    auto it = _sessions.find(remote_ip);
    if (it == _sessions.end() || it->second._is_removed)
      return false;

    bool is_accepted = false;

    if (it->second.isAccepted())
    {
      _ack_tracker.removeClient(it->second.getIP());
      --_accepted_sessions_num;
      is_accepted = true;
    }
    else if (!it->second.getName().isEmpty())
    {
      _is_busy = false;
    }

    if (it->second._in_use)
      it->second._is_removed = true;
    else
      _sessions.erase(it);
    return is_accepted;
  }

  // ------------------------------------------------------------------------------------------------------------------------------

  ClientSession* GameServer::findSessionUnsafe(const IPAddress& remote_ip)
  {
    auto it = _sessions.find(remote_ip);
    if (it != _sessions.end() && !it->second._is_removed)
      return &it->second;

    return nullptr;
  }

  ClientSession* GameServer::findSession(const String& name)
  {
    MutexGuard sess_lock(_sessions_mutex);

    for (auto it = _sessions.begin(), last_it = _sessions.end(); it != last_it; ++it)
      if (!it->second._is_removed && it->second.hasName(name))
        return &it->second;

    return nullptr;
  }

  ClientSession* GameServer::findSession(const IPAddress& remote_ip)
  {
    MutexGuard sess_lock(_sessions_mutex);
    return findSessionUnsafe(remote_ip);
  }

  const ClientSession* GameServer::findSession(const IPAddress& remote_ip) const
  {
    return const_cast<GameServer*>(this)->findSession(remote_ip);
  }

  const ClientSession* GameServer::findSession(const String& name) const
  {
    return const_cast<GameServer*>(this)->findSession(name);
  }

  // ------------------------------------------------------------------------------------------------------------------------------

  void GameServer::sendBusy(const UdpPacket& packet)
  {
    log_i("Сервер зайнятий");

    UdpPacket resp_packet;
    resp_packet.setType(UdpPacket::TYPE_CONNECT);
    resp_packet.setSubtype(UdpPacket::SUBTYPE_BUSY);

    sendUnacked(resp_packet, packet.getIP(), packet.getPort());
  }

  bool GameServer::openSession(const UdpPacket& packet)
  {
    MutexGuard sess_lock(_sessions_mutex);

    if (_is_open && _accepted_sessions_num < _max_clients)
    {
      auto it = _sessions.find(packet.getIP());
      if (it != _sessions.end())
        return !it->second._is_removed;

      if (_sessions.size() >= _max_clients)
        return false;

      _sessions.try_emplace(packet.getIP(), packet.getIP(), packet.getPort());
      return true;
    }
    else
    {
      log_e("Клієнт відхилений через закриття сервера");
      return false;
    }
  }

  void GameServer::handleHandshake(const UdpPacket& packet)
  {
    if (packet.getSubtype() != UdpPacket::SUBTYPE_HANDSHAKE)
      return;

    UdpPacket resp_packet;
    resp_packet.setType(UdpPacket::TYPE_CONNECT);

    if (packet.getDataLen() == _game_id.length() && packet.isDataEquals(_game_id.c_str(), _game_id.length()))
    {
      if (openSession(packet))
      {
        resp_packet.setSubtype(UdpPacket::SUBTYPE_HANDSHAKE);
        log_i("Відкрито сеанс для IP: %s", packet.getIP().toString().c_str());
      }
      else
      {
        sendBusy(packet);
        return;
      }
    }
    else
    {
      resp_packet.setSubtype(UdpPacket::SUBTYPE_INCORRECT_SERVER);
      log_i("Невдала спроба приєднатися ігровим клієнтом [%s] до [%s]", packet.dataToString().c_str(), _game_id.c_str());
    }

    sendUnacked(resp_packet, packet.getIP(), packet.getPort());
  }

  void GameServer::sendNameRespMsg(const IPAddress& remote_ip, uint16_t port, const String& client_name, bool result)
  {
    UdpPacket resp_packet;
    resp_packet.setType(UdpPacket::TYPE_CONNECT);

    if (!result)
    {
      resp_packet.setSubtype(UdpPacket::SUBTYPE_ACCESS_DENIED);
      log_i("Авторизацію відхилено: %s", client_name.c_str());
    }
    else
    {
      resp_packet.setSubtype(UdpPacket::SUBTYPE_ACCESS_GRANTED);
      log_i("Авторизовано: %s", client_name.c_str());
    }

    sendUnacked(resp_packet, remote_ip, port);
  }

  void GameServer::sendIncorrectName(const IPAddress& remote_ip, uint16_t port)
  {
    log_i("Некоректне ім'я клієнта");

    UdpPacket resp_packet;
    resp_packet.setType(UdpPacket::TYPE_CONNECT);
    resp_packet.setSubtype(UdpPacket::SUBTYPE_INCORRECT_NAME);

    sendUnacked(resp_packet, remote_ip, port);
  }

  void GameServer::handleLogin(const UdpPacket& packet)
  {
    if (packet.getSubtype() != UdpPacket::SUBTYPE_LOGIN)
      return;

    enum LoginAction : uint8_t
    {
      ACTION_NONE = 0,
      ACTION_ALREADY_ACCEPTED,
      ACTION_BUSY,
      ACTION_INCORRECT_NAME,
      ACTION_ACCEPT,
    };

    IPAddress remote_ip = packet.getIP();
    uint16_t port = 0;
    String client_name = packet.dataToString();
    LoginAction action = ACTION_NONE;

    {
      MutexGuard sess_lock(_sessions_mutex);

      ClientSession* session = findSessionUnsafe(remote_ip);
      if (!session)
        return;

      port = session->getPort();

      if (session->isAccepted())
      {
        client_name = session->getName();
        action = ACTION_ALREADY_ACCEPTED;
      }
      else if (!_is_open || _accepted_sessions_num >= _max_clients || _is_busy)
      {
        removeSessionUnsafe(remote_ip);
        action = ACTION_BUSY;
      }
      else
      {
        bool name_invalid = client_name.isEmpty() ||
            client_name.length() > MAX_CLIENT_NAME_LEN ||
            client_name.equals(_server_name);

        if (!name_invalid)
        {
          for (auto it = _sessions.begin(), last_it = _sessions.end(); it != last_it; ++it)
          {
            if (!it->second._is_removed && it->second.hasName(client_name))
            {
              name_invalid = true;
              break;
            }
          }
        }

        if (name_invalid)
        {
          removeSessionUnsafe(remote_ip);
          action = ACTION_INCORRECT_NAME;
        }
        else
        {
          /* Якщо сервер вже приймає рішення щодо авторизації клієнта,
           * інші клієнти не повинні переривати розгляд поточного рішення. */
          _is_busy = true;
          session->setName(client_name);
          action = ACTION_ACCEPT;
        }
      }
    }

    switch (action)
    {
      case ACTION_ALREADY_ACCEPTED:
        /* Помилкова повторна авторизація вже авторизованого клієнта.
         * Мусить дочекатися видалення з сервера через 3 сек,
         * якщо відключився випадково самостійно. */
        sendNameRespMsg(remote_ip, port, client_name, false);
        break;

      case ACTION_BUSY:
        sendBusy(packet);
        break;

      case ACTION_INCORRECT_NAME:
        sendIncorrectName(remote_ip, port);
        break;

      case ACTION_ACCEPT:
        log_i("Запит авторизації");
        invokeAcceptHandler(remote_ip, port, client_name);
        break;

      default:
        break;
    }
  }

  // ------------------------------------------------------------------------------------------------------------------------------

  void GameServer::handlePacket(const UdpPacket& packet)
  {
    UdpPacket::PacketType type = packet.getType();
    ClientSession* session = nullptr;
    bool unauthorized = false;

    {
      MutexGuard sess_lock(_sessions_mutex);
      session = findSessionUnsafe(packet.getIP());
      if (session)
      {
        session->prolong();
        if (type == UdpPacket::TYPE_GAME_DATA)
        {
          if (session->isAccepted())
            session->_in_use = true;
          else
          {
            removeSessionUnsafe(packet.getIP());
            unauthorized = true;
          }
        }
      }
    }

    if (unauthorized) [[unlikely]]
    {
      log_e("Неавторизовані ігрові дані");
      return;
    }

    if (!session) [[unlikely]]
    {
      if (type == UdpPacket::TYPE_CONNECT)
        handleHandshake(packet);
      else
        log_i("Проігноровано пакет без сесії");

      return;
    }

    switch (type)
    {
      case UdpPacket::TYPE_GAME_DATA:
        invokeDataHandler(*session, packet);
        {
          MutexGuard sess_lock(_sessions_mutex);
          session->_in_use = false;
          if (session->_is_removed)
            _sessions.erase(packet.getIP());
        }
        break;

      case UdpPacket::TYPE_CONNECT:
        handleLogin(packet);
        break;

      default:
        if (type != UdpPacket::TYPE_PING)
        {
          log_e("Неочікуваний пакет:");

#if CORE_DEBUG_LEVEL > 0
          packet.printToLog();
#endif  // CORE_DEBUG_LEVEL > 0
        }
        break;
    }
  }

  void GameServer::packetHandlerTask(void* arg)
  {
    GameServer* self{static_cast<GameServer*>(arg)};
    UdpPacket* packet{nullptr};
    uint32_t processed_count{0};

    while (!__atomic_load_n(&self->_is_freed, __ATOMIC_ACQUIRE))
    {
      if (xQueueReceive(self->_packet_queue, &packet, portMAX_DELAY) == pdPASS)
      {
        if (!packet)
          break;

        if (__atomic_load_n(&self->_is_freed, __ATOMIC_ACQUIRE))
        {
          delete packet;
          break;
        }

        self->handlePacket(*packet);
        delete packet;

        if ((++processed_count & 31) == 0)
          delay(1);
      }
    }

    xSemaphoreGive(self->_packet_stopped);
    vTaskDelete(nullptr);
  }

  GameServer::CallbackContext::CallbackContext(GameServer& server, const void* handler)
      : server{server}, handler{handler}, task{xTaskGetCurrentTaskHandle()}
  {
    portENTER_CRITICAL(&server._lifecycle_lock);
    if (__atomic_load_n(&server._is_freed, __ATOMIC_ACQUIRE) || (handler && handler == server._changing_handler))
    {
      task = nullptr;
    }
    else
    {
      next = server._callbacks;
      server._callbacks = this;
    }
    portEXIT_CRITICAL(&server._lifecycle_lock);
  }

  GameServer::CallbackContext::~CallbackContext()
  {
    if (!task)
      return;

    portENTER_CRITICAL(&server._lifecycle_lock);
    CallbackContext** current = &server._callbacks;
    while (*current != this)
      current = &(*current)->next;

    *current = next;
    portEXIT_CRITICAL(&server._lifecycle_lock);
  }

  void GameServer::onPacket(void* arg, AsyncUDPPacket& packet)
  {
    GameServer& self = *static_cast<GameServer*>(arg);
    CallbackContext context(self, nullptr);
    if (context.task)
      self.handleIncomingPacket(packet);
  }

  void GameServer::handleIncomingPacket(AsyncUDPPacket& packet)
  {
    size_t packet_len = packet.length();
    if (packet_len > MAX_PACKET_SIZE || packet_len < PACKET_EXTRA_SIZE) [[unlikely]]
    {
      log_e("Некоректний розмір пакета: %zu", packet_len);
      return;
    }

    if (!isAllAcked())
    {
      UdpPacket pack(packet);
      if (pack.getType() == UdpPacket::TYPE_SERVICE_DATA && pack.getSubtype() == UdpPacket::SUBTYPE_ACK)
        handleAck(pack);

      return;
    }

    UdpPacket* pack = new UdpPacket(packet);
    if (pack->getType() == UdpPacket::TYPE_SERVICE_DATA && pack->getSubtype() == UdpPacket::SUBTYPE_ACK) [[unlikely]]
    {
      delete pack;
      return;
    }

    if (xQueueSend(_packet_queue, &pack, 0) != pdPASS) [[unlikely]]
    {
      log_e("Черга packet_queue переповнена");
      delete pack;
    }
  }
  // ------------------------------------------------------------------------------------------------------------------------------

  void GameServer::pingClients()
  {
    IPAddress disconnect_buf[MAX_WIFI_CONNECTION];
    size_t disconnect_count = 0;

    {
      MutexGuard sess_lock(_sessions_mutex);

      for (auto it = _sessions.begin(); it != _sessions.end();)
      {
        auto& session = it->second;

        if (session._is_removed)
        {
          ++it;
        }
        else if (!session.isConnected())
        {
          const IPAddress remote_ip = session.getIP();
          if (session.isAccepted())
            log_i("Клієнт від'єднався: %s", session.getName().c_str());

          ++it;
          if (removeSessionUnsafe(remote_ip) && disconnect_count < MAX_WIFI_CONNECTION)
            disconnect_buf[disconnect_count++] = remote_ip;
        }
        else
        {
          if (session.needsPing())
          {
            UdpPacket packet;
            packet.setType(UdpPacket::TYPE_PING);
            sendUnacked(packet, session.getIP(), session.getPort());
          }
          ++it;
        }
      }
    }

    for (size_t i = 0; i < disconnect_count; ++i)
      invokeDisconnectHandler(disconnect_buf[i]);
  }

  void GameServer::pingClientsTask(void* arg)
  {
    GameServer* self = static_cast<GameServer*>(arg);

    while (!__atomic_load_n(&self->_is_freed, __ATOMIC_ACQUIRE))
    {
      self->pingClients();
      delay(1000);
    }

    xSemaphoreGive(self->_ping_stopped);
    vTaskDelete(nullptr);
  }

  void GameServer::resolveJoin(const String& client_name, bool is_accepted)
  {
    IPAddress remote_ip;
    uint16_t port = 0;
    bool found = false;

    {
      MutexGuard sess_lock(_sessions_mutex);

      _is_busy = false;

      for (auto it = _sessions.begin(), last_it = _sessions.end(); it != last_it; ++it)
      {
        if (!it->second._is_removed && !it->second.isAccepted() && it->second.hasName(client_name))
        {
          remote_ip = it->second.getIP();
          port = it->second.getPort();
          found = true;

          if (!is_accepted || _accepted_sessions_num >= _max_clients || !_ack_tracker.addClient(remote_ip))
          {
            is_accepted = false;
            removeSessionUnsafe(remote_ip);
          }
          else
          {
            it->second.accept();
            ++_accepted_sessions_num;
          }
          break;
        }
      }
    }

    if (!found)
      return;

    UdpPacket resp_packet;
    resp_packet.setType(UdpPacket::TYPE_CONNECT);

    if (!is_accepted)
    {
      resp_packet.setSubtype(UdpPacket::SUBTYPE_ACCESS_DENIED);
      log_i("Авторизацію відхилено: %s", client_name.c_str());
    }
    else
    {
      resp_packet.setSubtype(UdpPacket::SUBTYPE_ACCESS_GRANTED);
      log_i("Авторизовано: %s", client_name.c_str());
    }

    sendUnacked(resp_packet, remote_ip, port);
  }

  // ------------------------------------------------------------------------------------------------------------------------------

  void GameServer::invokeAcceptHandler(const IPAddress& remote_ip, uint16_t port, const String& client_name)
  {
    CallbackContext context(*this, &_accept_handler);
    if (!context.task || !_accept_handler)
    {
      log_e("Не додано обробник підключення клієнтів");
      sendNameRespMsg(remote_ip, port, client_name, false);
      removeSession(remote_ip);
      return;
    }

    _accept_handler(client_name, _accept_arg);
  }

  void GameServer::invokeDisconnectHandler(const IPAddress& remote_ip)
  {
    CallbackContext context(*this, &_disconnect_handler);
    if (!context.task || !_disconnect_handler)
    {
      log_e("Не встановлено обробник відключення клієнтів");
      return;
    }

    _disconnect_handler(remote_ip, _disconnect_arg);
  }

  void GameServer::invokeDataHandler(const ClientSession& session, const UdpPacket& packet)
  {
    CallbackContext context(*this, &_data_handler);
    if (!context.task || !_data_handler) [[unlikely]]
    {
      log_e("Не встановлено обробник клієнтських даних");
      return;
    }

    _data_handler(session, packet, _data_arg);
  }

  void GameServer::handleAck(const UdpPacket& packet)
  {
    if (packet.getDataLen() < 1)
    {
      log_e("Відсутній ack-ID");
      removeSession(packet.getIP());
      return;
    }

    MutexGuard sess_lock(_sessions_mutex);

    if (_ack_tracker.isAllAcked())
      return;

    uint8_t id = packet.getID();
    if (id != _last_packet_id) [[unlikely]]
    {
      log_e("Некоректний ACK. Надіслано %u, повернуто %u", _last_packet_id, id);
      return;
    }

    ClientSession* session = findSessionUnsafe(packet.getIP());
    if (session)
      session->prolong();

    _ack_tracker.setAck(packet.getIP());
  }

  // ------------------------------------------------------------------------------------------------------------------------------

  template <typename Handler>
  void GameServer::replaceHandler(Handler& slot, void*& slot_arg, Handler& handler, void* arg)
  {
    ensureOutsideCallback();
    bool reserved = false;
    while (true)
    {
      portENTER_CRITICAL(&_lifecycle_lock);
      if (!_changing_handler)
      {
        _changing_handler = &slot;
        reserved = true;
      }

      CallbackContext* active = _callbacks;
      while (active && active->handler != &slot)
        active = active->next;

      const bool ready = reserved && !active;
      portEXIT_CRITICAL(&_lifecycle_lock);
      if (ready)
        break;

      delay(1);
    }

    slot.swap(handler);
    slot_arg = slot ? arg : nullptr;

    portENTER_CRITICAL(&_lifecycle_lock);
    _changing_handler = nullptr;
    portEXIT_CRITICAL(&_lifecycle_lock);
  }

  void GameServer::onAccept(AcceptHandler handler, void* arg)
  {
    replaceHandler(_accept_handler, _accept_arg, handler, arg);
  }

  void GameServer::onDisconnect(DisconnectHandler handler, void* arg)
  {
    replaceHandler(_disconnect_handler, _disconnect_arg, handler, arg);
  }

  void GameServer::onGameData(DataHandler handler, void* arg)
  {
    replaceHandler(_data_handler, _data_arg, handler, arg);
  }

  std::vector<String> GameServer::getClientNames() const
  {
    std::vector<String> names;
    if (!_sessions_mutex)
      return names;

    MutexGuard sess_lock(_sessions_mutex);
    names.reserve(_accepted_sessions_num);
    for (const auto& entry : _sessions)
    {
      const ClientSession& session = entry.second;
      if (!session._is_removed && session.isAccepted() && session.isConnected())
        names.push_back(session.getName());
    }

    return names;
  }

  const std::unordered_map<uint32_t, ClientSession>* GameServer::getClients() const
  {
    return &_sessions;
  }

  String GameServer::getServerIP() const
  {
    return _server_ip;
  }

  String GameServer::getName() const
  {
    return _server_name;
  }
}  // namespace pixeler
