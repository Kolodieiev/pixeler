/**
 * @file WtProfileTransfer.h
 * @brief Обмін файлами профілів рації через Wi-Fi на мінімальній потужності (FileServer + HTTP-клієнт).
 */
#pragma once

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <atomic>

#include "WtProfile.h"
#include "lib/server/file/FileServer.h"

class WtProfileTransfer
{
public:
  enum ReceiveState : uint8_t
  {
    RX_IDLE = 0,
    RX_CONNECTING,
    RX_DOWNLOADING,
    RX_SUCCESS,
    RX_FAILED
  };

  WtProfileTransfer() = default;
  ~WtProfileTransfer();

  WtProfileTransfer(const WtProfileTransfer&) = delete;
  WtProfileTransfer& operator=(const WtProfileTransfer&) = delete;
  WtProfileTransfer(WtProfileTransfer&&) = delete;
  WtProfileTransfer& operator=(WtProfileTransfer&&) = delete;

  /**
   * @brief Запускає захищену точку доступу на мінімальній потужності Wi-Fi та роздає файл профілю.
   *
   * @param profile_path Шлях до файлу профілю на SD без точки монтування.
   * @return true - Якщо сервер роздачі успішно запущено.
   * @return false - Інакше.
   */
  bool startShare(const String& profile_path);

  /**
   * @brief Зупиняє роздачу або отримання файлу та вимикає Wi-Fi.
   */
  void stop();

  /**
   * @brief Запускає фонове підключення до точки доступу іншої плати та завантаження профілю.
   *
   * @param password Пароль точки доступу.
   * @return true - Якщо фонову задачу успішно запущено.
   * @return false - Інакше.
   */
  bool startReceive(const String& password);

  /**
   * @brief Повертає поточний стан роздачі файлу.
   *
   * @return true - Якщо сервер роздачі активний.
   * @return false - Інакше.
   */
  bool isSharing() const;

  /**
   * @brief Повертає поточний стан фонового отримання профілю.
   *
   * @return Значення ReceiveState.
   */
  ReceiveState getReceiveState() const;

  /**
   * @brief Повертає SSID точки доступу для обміну профілями.
   *
   * @return Рядок SSID.
   */
  static const char* getApSsid();

  /**
   * @brief Повертає згенерований пароль активної точки доступу.
   *
   * @return Пароль точки доступу.
   */
  const String& getSharePassword() const;

  /**
   * @brief Повертає текст помилки останньої спроби отримання профілю.
   *
   * @return Текст помилки.
   */
  const String& getLastError() const;

  /**
   * @brief Повертає завантажений профіль (дійсний при RX_SUCCESS).
   *
   * @return Завантажений профіль.
   */
  const WtProfile& getReceivedProfile() const;

private:
  static void receiveTask(void* arg);
  void runReceive();

  pixeler::FileServer _file_server;
  WtProfile _received_profile;
  String _share_pwd;
  String _rx_pwd;
  String _last_error;

  std::atomic<ReceiveState> _rx_state{RX_IDLE};
  std::atomic<bool> _rx_task_running{false};
  std::atomic<bool> _cancel_requested{false};
};
