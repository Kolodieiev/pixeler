#include "GameClient.h"

#include "manager/WiFiManager.h"

namespace pixeler
{
#ifndef GAME_SERVER_PORT
#define GAME_SERVER_PORT 7777
#endif  // #ifndef GAME_SERVER_PORT

#ifndef CLIENT_PACKS_QUEUE_SIZE
#define CLIENT_PACKS_QUEUE_SIZE 16
#endif  // #ifndef CLIENT_PACKS_QUEUE_SIZE

#ifndef GAME_CLIENT_PORT
#define GAME_CLIENT_PORT 3333
#endif  // #ifndef GAME_CLIENT_PORT

  static constexpr uint32_t MAX_PING_TIME{4000U};
  static constexpr uint8_t DATA_HANDLER{1U << 0};
  static constexpr uint8_t START_HANDLER{1U << 1};
  static constexpr uint8_t STOP_HANDLER{1U << 2};
  static constexpr uint8_t CONNECT_HANDLER{1U << 3};
  static constexpr uint8_t ERROR_HANDLER{1U << 4};
  static constexpr uint8_t DISCONNECT_HANDLER{1U << 5};

  GameClient::GameClient()
  {
    _udp_mutex = xSemaphoreCreateMutex();
    _disconnect_mutex = xSemaphoreCreateMutex();
    if (!_udp_mutex || !_disconnect_mutex)
    {
      log_e("Не вдалося створити м'ютекси клієнта");
      esp_restart();
    }

    // Виправлення помилки assert failed: tcpip_api_call (Invalid mbox)
    _wifi_was_enabled = _wifi.isEnabled();

    if (!_wifi_was_enabled)
      _wifi.enable();

    _client.onPacket(onPacket, this);
  }

  GameClient::~GameClient()
  {
    TaskHandle_t current_task = xTaskGetCurrentTaskHandle();
    if (current_task == _check_task_handler || current_task == _packet_task_handler)
    {
      log_e("Не можна знищити клієнт із його задачі");
      esp_restart();
    }

    disconnect();
    vSemaphoreDelete(_disconnect_mutex);
    vSemaphoreDelete(_udp_mutex);

    if (!_wifi_was_enabled)
      _wifi.disable();
  }

  bool GameClient::connect(const String& client_name, const String& game_ID, const String& host_IP)
  {
    TaskHandle_t current_task = xTaskGetCurrentTaskHandle();
    if (current_task == _check_task_handler || current_task == _packet_task_handler)
    {
      log_e("Не можна підключити клієнт із його задачі");
      return false;
    }

    if (client_name.isEmpty())
    {
      log_e("Не вказано ім'я клієнта");
      return false;
    }

    if (game_ID.isEmpty())
    {
      log_e("Не вказано game_ID");
      return false;
    }

    IPAddress server_ip;
    if (!server_ip.fromString(host_IP))
    {
      log_e("Некоректний IP сервера: %s", host_IP.c_str());
      return false;
    }

    if (!_wifi.isConnected())
    {
      log_e("%s", STR_ROUTER_NOT_CONNECTED);
      return false;
    }

    if (!__atomic_load_n(&_is_freed, __ATOMIC_ACQUIRE))
      finishDisconnect();

    xSemaphoreTake(_disconnect_mutex, portMAX_DELAY);
    if (!__atomic_load_n(&_is_freed, __ATOMIC_ACQUIRE))
    {
      xSemaphoreGive(_disconnect_mutex);
      log_e("Клієнт ще не завершив відключення");
      return false;
    }

    _server_ip = server_ip;
    _login = client_name;
    _game_id = game_ID;
    _last_packet_id = -1;

    log_i("Приєднання до сервера...");
    __atomic_store_n(&_status, STATUS_IDLE, __ATOMIC_RELEASE);
    portENTER_CRITICAL(&_activity_lock);
    _last_act_time = millis();
    portEXIT_CRITICAL(&_activity_lock);

    _packet_queue = xQueueCreate(CLIENT_PACKS_QUEUE_SIZE, sizeof(UdpPacket*));
    if (!_packet_queue)
    {
      log_e("Не вдалося створити _packet_queue");
      esp_restart();
    }

    _check_stopped = xSemaphoreCreateBinary();
    _packet_stopped = xSemaphoreCreateBinary();
    if (!_check_stopped || !_packet_stopped)
    {
      log_e("Не вдалося створити семафори завершення задач клієнта");
      esp_restart();
    }

    __atomic_store_n(&_is_freed, false, __ATOMIC_RELEASE);
    portENTER_CRITICAL(&_lifecycle_lock);
    __atomic_store_n(&_stop_requested, false, __ATOMIC_RELEASE);
    portEXIT_CRITICAL(&_lifecycle_lock);

    if (!_client.listen(GAME_CLIENT_PORT))
    {
      log_e("Не вдалося запустити UDP-клієнт");
      xSemaphoreGive(_disconnect_mutex);
      finishDisconnect();
      return false;
    }

    xTaskCreatePinnedToCore(checkConnectTask, "pingCl", (1024 / 2) * 7, this, 10, &_check_task_handler, 1);
    xTaskCreatePinnedToCore(packetHandlerTask, "packHndl", (1024 / 2) * 20, this, 10, &_packet_task_handler, 1);

    if (!_check_task_handler)
    {
      log_e("Не вдалося запустити checkConnectTask");
      esp_restart();
    }

    if (!_packet_task_handler)
    {
      log_e("Не вдалося запустити packetHandlerTask");
      esp_restart();
    }

    xSemaphoreGive(_disconnect_mutex);
    sendHandshake();

    return true;
  }

  void GameClient::requestStop()
  {
    portENTER_CRITICAL(&_lifecycle_lock);
    __atomic_store_n(&_stop_requested, true, __ATOMIC_RELEASE);
    __atomic_store_n(&_status, STATUS_DISCONNECTED, __ATOMIC_RELEASE);
    portEXIT_CRITICAL(&_lifecycle_lock);
  }

  void GameClient::disconnect()
  {
    TaskHandle_t current_task = xTaskGetCurrentTaskHandle();
    if (current_task == _check_task_handler || current_task == _packet_task_handler)
    {
      requestStop();
      if (current_task == _check_task_handler && _packet_task_handler)
      {
        UdpPacket* wake_packet = nullptr;
        xQueueSend(_packet_queue, &wake_packet, 0);
      }
      return;
    }

    finishDisconnect();
    onGameData(nullptr, nullptr);
    onGameStart(nullptr, nullptr);
    onGameStop(nullptr, nullptr);
    onConnect(nullptr, nullptr);
    onError(nullptr, nullptr);
    onDisconnect(nullptr, nullptr);
  }

  void GameClient::finishDisconnect()
  {
    xSemaphoreTake(_disconnect_mutex, portMAX_DELAY);
    if (__atomic_load_n(&_is_freed, __ATOMIC_ACQUIRE))
    {
      xSemaphoreGive(_disconnect_mutex);
      return;
    }

    requestStop();
    log_i("Від'єднано від сервера");

    while (true)
    {
      portENTER_CRITICAL(&_lifecycle_lock);
      const bool callbacks_finished = _active_callbacks == 0;
      portEXIT_CRITICAL(&_lifecycle_lock);
      if (callbacks_finished)
        break;
      delay(1);
    }

    if (_packet_task_handler)
    {
      UdpPacket* wake_packet = nullptr;
      xQueueSend(_packet_queue, &wake_packet, 0);
    }

    if (_check_task_handler)
    {
      xSemaphoreTake(_check_stopped, portMAX_DELAY);
      vTaskDelete(_check_task_handler);
      _check_task_handler = nullptr;
    }

    if (_packet_task_handler)
    {
      xSemaphoreTake(_packet_stopped, portMAX_DELAY);
      vTaskDelete(_packet_task_handler);
      _packet_task_handler = nullptr;
    }

    xSemaphoreTake(_udp_mutex, portMAX_DELAY);
    _client.close();
    xSemaphoreGive(_udp_mutex);

    if (_packet_queue)
    {
      UdpPacket* packet{nullptr};
      while (xQueueReceive(_packet_queue, &packet, 0) == pdPASS)
        delete packet;

      vQueueDelete(_packet_queue);
      _packet_queue = nullptr;
    }

    vSemaphoreDelete(_check_stopped);
    _check_stopped = nullptr;
    vSemaphoreDelete(_packet_stopped);
    _packet_stopped = nullptr;
    __atomic_store_n(&_is_freed, true, __ATOMIC_RELEASE);
    xSemaphoreGive(_disconnect_mutex);
  }
  // ------------------------------------------------------------------------------------------------------------------------------

  void GameClient::send(const UdpPacket& packet)
  {
    xSemaphoreTake(_udp_mutex, portMAX_DELAY);
    if (__atomic_load_n(&_stop_requested, __ATOMIC_ACQUIRE)) [[unlikely]]
    {
      xSemaphoreGive(_udp_mutex);
      log_e("Відсутнє з'єднання з сервером");
      return;
    }

    _client.writeTo(packet.raw(), packet.length(), _server_ip, GAME_SERVER_PORT);
    xSemaphoreGive(_udp_mutex);
  }

  void GameClient::send(UdpPacket::PacketType type, uint8_t subtype, size_t data_size, const void* data)
  {
    UdpPacket pack(data_size);
    pack.setType(type);
    pack.setSubtype(subtype);
    pack.write(data, data_size);

    send(pack);
  }

  void GameClient::sendAck(uint8_t packet_id)
  {
    UdpPacket pack(sizeof(packet_id));
    pack.setType(UdpPacket::TYPE_SERVICE_DATA);
    pack.setSubtype(UdpPacket::SUBTYPE_ACK);
    pack.setID(packet_id);

    send(pack);
  }

  GameClient::Status GameClient::getStatus() const
  {
    return __atomic_load_n(&_status, __ATOMIC_ACQUIRE);
  }

  void GameClient::deferPacket()
  {
    if (xTaskGetCurrentTaskHandle() == _packet_task_handler)
      _defer_ack = true;
  }

  // ------------------------------------------------------------------------------------------------------------------------------

  void GameClient::sendHandshake()
  {
    log_i("Рукостискання...");
    send(UdpPacket::TYPE_CONNECT, UdpPacket::SUBTYPE_HANDSHAKE, _game_id.length(), _game_id.c_str());
  }

  void GameClient::sendLogin()
  {
    log_i("Авторизація...");
    send(UdpPacket::TYPE_CONNECT, UdpPacket::SUBTYPE_LOGIN, _login.length(), _login.c_str());
  }

  // ------------------------------------------------------------------------------------------------------------------------------

  void GameClient::handlePacket(const UdpPacket& packet)
  {
    portENTER_CRITICAL(&_activity_lock);
    _last_act_time = millis();
    portEXIT_CRITICAL(&_activity_lock);

    if (packet.hasID() && _last_packet_id == packet.getID())
    {
      sendAck(packet.getID());
      return;
    }

    _defer_ack = false;
    switch (packet.getType())
    {
      case UdpPacket::TYPE_GAME_DATA:
        invokeDataHandler(packet);
        break;
      case UdpPacket::TYPE_SERVICE_DATA:
        handleServiceData(packet);
        break;
      case UdpPacket::TYPE_PING:
        handlePing();
        break;
      case UdpPacket::TYPE_CONNECT:
        handleConnect(packet);
        break;

      default:
        log_e("Неочікуваний тип пакета:");
#if CORE_DEBUG_LEVEL > 0
        packet.printToLog();
#endif  // CORE_DEBUG_LEVEL > 0
        return;
    }

    if (packet.hasID() && !_defer_ack)
    {
      _last_packet_id = packet.getID();
      sendAck(packet.getID());
    }
  }

  void GameClient::packetHandlerTask(void* arg)
  {
    GameClient* self{static_cast<GameClient*>(arg)};
    UdpPacket* packet{nullptr};
    uint32_t processed_count{0};

    while (!__atomic_load_n(&self->_stop_requested, __ATOMIC_ACQUIRE))
    {
      if (xQueueReceive(self->_packet_queue, &packet, portMAX_DELAY) == pdPASS)
      {
        if (!packet)
          break;

        if (__atomic_load_n(&self->_stop_requested, __ATOMIC_ACQUIRE))
        {
          delete packet;
          break;
        }

        self->handlePacket(*packet);
        delete packet;

        if ((++processed_count & 15) == 0)
          delay(1);
      }
    }

    xSemaphoreGive(self->_packet_stopped);
    vTaskSuspend(nullptr);
  }

  void GameClient::onPacket(void* arg, AsyncUDPPacket& packet)
  {
    GameClient& self = *static_cast<GameClient*>(arg);
    portENTER_CRITICAL(&self._lifecycle_lock);
    if (__atomic_load_n(&self._stop_requested, __ATOMIC_ACQUIRE))
    {
      portEXIT_CRITICAL(&self._lifecycle_lock);
      return;
    }
    ++self._active_callbacks;
    portEXIT_CRITICAL(&self._lifecycle_lock);

    self.handleIncomingPacket(packet);

    portENTER_CRITICAL(&self._lifecycle_lock);
    --self._active_callbacks;
    portEXIT_CRITICAL(&self._lifecycle_lock);
  }

  void GameClient::handleIncomingPacket(AsyncUDPPacket& packet)
  {
    size_t packet_len = packet.length();
    if (packet_len > MAX_PACKET_SIZE || packet_len < PACKET_EXTRA_SIZE) [[unlikely]]
    {
      log_e("Некоректний розмір пакета: %zu", packet_len);
      return;
    }

    UdpPacket* pack = new UdpPacket(packet);

    if (xQueueSend(_packet_queue, &pack, 0) != pdPASS) [[unlikely]]
    {
      log_e("Черга packet_queue переповнена");
      delete pack;
    }
  }

  // ------------------------------------------------------------------------------------------------------------------------------

  void GameClient::handleConnect(const UdpPacket& packet)
  {
    uint8_t subtype = packet.getSubtype();
    if (subtype == UdpPacket::SUBTYPE_HANDSHAKE)
    {
      portENTER_CRITICAL(&_lifecycle_lock);
      if (__atomic_load_n(&_stop_requested, __ATOMIC_ACQUIRE))
      {
        portEXIT_CRITICAL(&_lifecycle_lock);
        return;
      }
      __atomic_store_n(&_status, STATUS_IDLE, __ATOMIC_RELEASE);
      portEXIT_CRITICAL(&_lifecycle_lock);
      sendLogin();
      log_i("Сервер гри розпізнано");
      return;
    }

    if (subtype == UdpPacket::SUBTYPE_ACCESS_GRANTED)
    {
      portENTER_CRITICAL(&_lifecycle_lock);
      if (__atomic_load_n(&_stop_requested, __ATOMIC_ACQUIRE))
      {
        portEXIT_CRITICAL(&_lifecycle_lock);
        return;
      }
      __atomic_store_n(&_status, STATUS_CONNECTED, __ATOMIC_RELEASE);
      portEXIT_CRITICAL(&_lifecycle_lock);
      invokeConnectHandler();
      log_i("Приєднано до сервера");
      return;
    }

    switch (subtype)
    {
      case UdpPacket::SUBTYPE_INCORRECT_SERVER:
        log_i("Некоректний сервер гри");
        invokeErrorHandler(ERR_INCORRECT_SERVER);
        break;

      case UdpPacket::SUBTYPE_ACCESS_DENIED:
        log_i("Приєднання відхилено сервером");
        invokeErrorHandler(ERR_ACCESS_DENIED);
        break;

      case UdpPacket::SUBTYPE_INCORRECT_NAME:
        log_i("Некоректне ім'я клієнта");
        invokeErrorHandler(ERR_INCORRECT_NAME);
        break;

      case UdpPacket::SUBTYPE_BUSY:
        log_i("Сервер зайнятий");
        invokeErrorHandler(ERR_SERVER_BUSY);
        break;

      default:
        log_e("Некоректний підтип пакета підключення: %u", subtype);
        break;
    }

    disconnect();
  }

  void GameClient::handlePing()
  {
    UdpPacket packet;
    packet.setType(UdpPacket::TYPE_PING);

    send(packet);
  }

  void GameClient::handleServiceData(const UdpPacket& packet)
  {
    uint8_t subtype = packet.getSubtype();
    switch (subtype)
    {
      case UdpPacket::SUBTYPE_START_GAME:
        handleGameStart(packet);
        break;

      case UdpPacket::SUBTYPE_STOP_GAME:
        handleGameStop(packet);
        break;

      default:
        log_e("Некоректний підтип сервісних даних: %u", subtype);
        break;
    }
  }

  // ------------------------------------------------------------------------------------------------------------------------------

  void GameClient::handleCheckConnect()
  {
    portENTER_CRITICAL(&_activity_lock);
    const unsigned long last_act_time = _last_act_time;
    portEXIT_CRITICAL(&_activity_lock);

    if (static_cast<int32_t>(millis() - last_act_time) > static_cast<int32_t>(MAX_PING_TIME)) [[unlikely]]
    {
      log_i("З'єднання з сервером втрачено");
      invokeDisconnectHandler();
      disconnect();
    }
  }

  void GameClient::checkConnectTask(void* arg)
  {
    GameClient* self = static_cast<GameClient*>(arg);

    while (!__atomic_load_n(&self->_stop_requested, __ATOMIC_ACQUIRE))
    {
      self->handleCheckConnect();
      if (__atomic_load_n(&self->_stop_requested, __ATOMIC_ACQUIRE))
        break;

      delay(2000);
    }

    xSemaphoreGive(self->_check_stopped);
    vTaskSuspend(nullptr);
  }

  // ------------------------------------------------------------------------------------------------------------------------------

  GameClient::HandlerGuard::HandlerGuard(GameClient& client, uint8_t mask)
      : client{client}, mask{mask}
  {
    portENTER_CRITICAL(&client._lifecycle_lock);
    if (__atomic_load_n(&client._stop_requested, __ATOMIC_ACQUIRE) || (client._changing_handlers & mask))
      this->mask = 0;
    else
      client._active_handlers |= mask;
    portEXIT_CRITICAL(&client._lifecycle_lock);
  }

  GameClient::HandlerGuard::~HandlerGuard()
  {
    if (!mask)
      return;

    portENTER_CRITICAL(&client._lifecycle_lock);
    client._active_handlers &= ~mask;
    portEXIT_CRITICAL(&client._lifecycle_lock);
  }

  void GameClient::invokeDataHandler(const UdpPacket& packet)
  {
    HandlerGuard guard(*this, DATA_HANDLER);
    if (!guard.mask || !_data_handler)
    {
      _defer_ack = true;
      return;
    }

    _data_handler(packet, _data_arg);
  }

  void GameClient::invokeConnectHandler()
  {
    HandlerGuard guard(*this, CONNECT_HANDLER);
    if (!guard.mask)
      return;

    if (!_connect_handler)
    {
      log_e("Не встановлено обробник підключення до сервера");
      return;
    }

    log_i("Викликаю connect_handler");
    _connect_handler(_connect_arg);
  }

  void GameClient::invokeDisconnectHandler()
  {
    HandlerGuard guard(*this, DISCONNECT_HANDLER);
    if (!guard.mask)
      return;

    if (!_disconnect_handler)
    {
      log_e("Не встановлено обробник відключення від сервера");
      return;
    }

    log_i("Викликаю disconnect_handler");
    _disconnect_handler(_disconnect_arg);
  }

  void GameClient::invokeErrorHandler(Error error)
  {
    HandlerGuard guard(*this, ERROR_HANDLER);
    if (!guard.mask)
      return;

    if (!_error_handler)
    {
      log_e("Не встановлено обробник помилок клієнта");
      return;
    }

    log_i("Викликаю error_handler");
    _error_handler(error, _error_arg);
  }

  // ------------------------------------------------------------------------------------------------------------------------------

  void GameClient::handleGameStart(const UdpPacket& packet)
  {
    HandlerGuard guard(*this, START_HANDLER);
    if (!guard.mask)
      return;

    if (!_start_handler)
    {
      log_e("Не встановлено обробник запуску гри");
      return;
    }

    log_i("Викликаю start_handler");
    _start_handler(_start_arg);
  }

  void GameClient::handleGameStop(const UdpPacket& packet)
  {
    HandlerGuard guard(*this, STOP_HANDLER);
    if (!guard.mask)
      return;

    if (!_stop_handler)
    {
      log_e("Не встановлено обробник зупинки гри");
      return;
    }

    log_i("Викликаю stop_handler");
    _stop_handler(_stop_arg);
  }

  // ------------------------------------------------------------------------------------------------------------------------------

  template <typename Handler>
  void GameClient::replaceHandler(uint8_t mask, Handler& slot, void*& slot_arg, Handler& handler, void* arg)
  {
    TaskHandle_t current_task = xTaskGetCurrentTaskHandle();
    if (current_task == _check_task_handler || current_task == _packet_task_handler)
    {
      log_e("Не можна змінювати підписки із задачі клієнта");
      esp_restart();
    }

    bool reserved = false;
    while (true)
    {
      portENTER_CRITICAL(&_lifecycle_lock);
      if (!(_changing_handlers & mask))
      {
        _changing_handlers |= mask;
        reserved = true;
      }
      const bool ready = reserved && !(_active_handlers & mask);
      portEXIT_CRITICAL(&_lifecycle_lock);
      if (ready)
        break;

      delay(1);
    }

    slot.swap(handler);
    slot_arg = slot ? arg : nullptr;

    portENTER_CRITICAL(&_lifecycle_lock);
    _changing_handlers &= ~mask;
    portEXIT_CRITICAL(&_lifecycle_lock);
  }

  void GameClient::onGameData(DataHandler handler, void* arg)
  {
    replaceHandler(DATA_HANDLER, _data_handler, _data_arg, handler, arg);
  }

  void GameClient::onGameStart(GameStartHandler handler, void* arg)
  {
    replaceHandler(START_HANDLER, _start_handler, _start_arg, handler, arg);
  }

  void GameClient::onGameStop(GameStopHandler handler, void* arg)
  {
    replaceHandler(STOP_HANDLER, _stop_handler, _stop_arg, handler, arg);
  }

  void GameClient::onConnect(ConnectHandler handler, void* arg)
  {
    replaceHandler(CONNECT_HANDLER, _connect_handler, _connect_arg, handler, arg);
  }

  void GameClient::onError(ErrorHandler handler, void* arg)
  {
    replaceHandler(ERROR_HANDLER, _error_handler, _error_arg, handler, arg);
  }

  void GameClient::onDisconnect(DisconnectHandler handler, void* arg)
  {
    replaceHandler(DISCONNECT_HANDLER, _disconnect_handler, _disconnect_arg, handler, arg);
  }
}  // namespace pixeler
