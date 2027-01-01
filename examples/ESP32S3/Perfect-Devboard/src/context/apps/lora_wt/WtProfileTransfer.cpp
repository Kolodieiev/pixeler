#include "WtProfileTransfer.h"

#include <WiFi.h>
#include <WiFiClient.h>
#include <esp_random.h>

#include <cstdio>

#include "manager/WiFiManager.h"

static constexpr char SHARE_AP_SSID[] = "PixelerWT";
static constexpr char SHARE_AP_HOST[] = "192.168.4.1";
static constexpr uint16_t SHARE_AP_PORT{80u};
static constexpr uint32_t WIFI_CONNECT_TIMEOUT_MS{15000u};
static constexpr uint32_t HTTP_READ_TIMEOUT_MS{5000u};
static constexpr size_t MAX_PROFILE_HTTP_SIZE{1024u};
static constexpr uint32_t RX_TASK_STACK{6144u};
static constexpr UBaseType_t RX_TASK_PRIO{4u};

using namespace pixeler;

WtProfileTransfer::~WtProfileTransfer()
{
  stop();
}

bool WtProfileTransfer::startShare(const String& profile_path)
{
  stop();

  // Генеруємо 8-цифровий пароль для зручного диктування та швидкого введення
  char pwd_buf[12];
  const uint32_t part1 = esp_random() % 10000u;
  const uint32_t part2 = esp_random() % 10000u;
  snprintf(pwd_buf, sizeof(pwd_buf), "%04lu%04lu",
           static_cast<unsigned long>(part1),
           static_cast<unsigned long>(part2));
  _share_pwd = pwd_buf;

  // Вимикаємо поточне з'єднання, щоб FileServer гарантовано створив власну AP
  if (_wifi.isEnabled() || _wifi.isConnected() || _wifi.isApEnabled())
  {
    _wifi.disable();
    delay(50);
  }

  _file_server.setSSID(SHARE_AP_SSID);
  _file_server.setPWD(_share_pwd.c_str());

  if (!_file_server.begin(profile_path.c_str(), FileServer::SERVER_MODE_SEND_FILE))
  {
    _share_pwd.clear();
    return false;
  }

  _wifi.setPower(WiFiManager::WIFI_POWER_MIN);
  return true;
}

void WtProfileTransfer::stop()
{
  _cancel_requested.store(true);

  if (_file_server.isWorking())
    _file_server.stop();

  while (_rx_task_running.load())
    delay(10);

  if (_wifi.isEnabled() || _wifi.isConnected() || _wifi.isApEnabled())
    _wifi.disable();

  _rx_state.store(RX_IDLE);
  _cancel_requested.store(false);
}

bool WtProfileTransfer::startReceive(const String& password)
{
  stop();

  if (password.length() < 8u)
  {
    _last_error = "Пароль < 8 символів";
    _rx_state.store(RX_FAILED);
    return false;
  }

  _rx_pwd = password;
  _last_error.clear();
  _cancel_requested.store(false);
  _rx_state.store(RX_CONNECTING);
  _rx_task_running.store(true);

  const BaseType_t res = xTaskCreatePinnedToCore(
      receiveTask, "wtRxProfile", RX_TASK_STACK, this, RX_TASK_PRIO, nullptr, 0);

  if (res != pdPASS)
  {
    _rx_task_running.store(false);
    _last_error = "Помилка запуску задачі";
    _rx_state.store(RX_FAILED);
    return false;
  }

  return true;
}

bool WtProfileTransfer::isSharing() const
{
  return _file_server.isWorking();
}

WtProfileTransfer::ReceiveState WtProfileTransfer::getReceiveState() const
{
  return _rx_state.load();
}

const char* WtProfileTransfer::getApSsid()
{
  return SHARE_AP_SSID;
}

const String& WtProfileTransfer::getSharePassword() const
{
  return _share_pwd;
}

const String& WtProfileTransfer::getLastError() const
{
  return _last_error;
}

const WtProfile& WtProfileTransfer::getReceivedProfile() const
{
  return _received_profile;
}

void WtProfileTransfer::receiveTask(void* arg)
{
  WtProfileTransfer* self = static_cast<WtProfileTransfer*>(arg);
  self->runReceive();
  self->_rx_task_running.store(false);
  vTaskDelete(nullptr);
}

void WtProfileTransfer::runReceive()
{
  if (_wifi.isEnabled() || _wifi.isConnected() || _wifi.isApEnabled())
  {
    _wifi.disable();
    delay(50);
  }

  if (!WiFi.mode(WIFI_STA))
  {
    _last_error = "Помилка WiFi STA";
    _rx_state.store(RX_FAILED);
    return;
  }

  _wifi.setPower(WiFiManager::WIFI_POWER_MIN);
  WiFi.begin(SHARE_AP_SSID, _rx_pwd.c_str());

  const uint32_t conn_start = millis();
  while (!_cancel_requested.load() && WiFi.status() != WL_CONNECTED)
  {
    if ((millis() - conn_start) >= WIFI_CONNECT_TIMEOUT_MS)
    {
      _wifi.disable();
      _last_error = "Таймаут підключення";
      _rx_state.store(RX_FAILED);
      return;
    }

    delay(100);
  }

  if (_cancel_requested.load())
  {
    _wifi.disable();
    _rx_state.store(RX_IDLE);
    return;
  }

  _rx_state.store(RX_DOWNLOADING);

  const IPAddress gw = WiFi.gatewayIP();
  const String host = (gw != IPAddress(0, 0, 0, 0)) ? gw.toString() : String(SHARE_AP_HOST);

  WiFiClient client;
  bool connected{false};
  for (uint8_t attempt{0u}; attempt < 3u && !_cancel_requested.load(); ++attempt)
  {
    if (client.connect(host.c_str(), SHARE_AP_PORT, 1500))
    {
      connected = true;
      break;
    }

    delay(200);
  }

  if (_cancel_requested.load())
  {
    client.stop();
    _wifi.disable();
    _rx_state.store(RX_IDLE);
    return;
  }

  if (!connected)
  {
    _wifi.disable();
    _last_error = "Сервер недоступний";
    _rx_state.store(RX_FAILED);
    return;
  }

  client.print("GET / HTTP/1.1\r\nHost: ");
  client.print(host);
  client.print("\r\nConnection: close\r\n\r\n");

  String response;
  response.reserve(512u);
  const uint32_t read_start = millis();

  while (!_cancel_requested.load() && (client.connected() || client.available()))
  {
    while (client.available() && response.length() < MAX_PROFILE_HTTP_SIZE + 512u)
      response += static_cast<char>(client.read());

    if ((millis() - read_start) >= HTTP_READ_TIMEOUT_MS)
      break;

    delay(10);
  }

  client.stop();
  _wifi.disable();

  if (_cancel_requested.load())
  {
    _rx_state.store(RX_IDLE);
    return;
  }

  const int header_end = response.indexOf("\r\n\r\n");
  const int first_line_end = response.indexOf("\r\n");
  if (header_end < 0 || first_line_end < 0 ||
      response.substring(0u, static_cast<unsigned int>(first_line_end)).indexOf(" 200 ") < 0)
  {
    _last_error = "Невірна відповідь сервера";
    _rx_state.store(RX_FAILED);
    return;
  }

  const String body = response.substring(static_cast<unsigned int>(header_end + 4));
  WtProfile parsed{};
  if (!WtProfileStore::deserialize(body, parsed))
  {
    _last_error = "Пошкоджений файл профілю";
    _rx_state.store(RX_FAILED);
    return;
  }

  _received_profile = parsed;
  _rx_state.store(RX_SUCCESS);
}
