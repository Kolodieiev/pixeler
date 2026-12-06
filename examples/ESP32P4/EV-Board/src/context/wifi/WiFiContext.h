#pragma once

#include <memory>
#include <vector>

#include "context/IContext.h"
#include "manager/WiFiManager.h"
#include "widget/keyboard/Keyboard.h"
#include "widget/menu/FixedMenu.h"
#include "widget/text/TextBox.h"

class WiFiContext : public pixeler::IContext
{
public:
  /**
   * @brief Відкриває сенсорний інтерфейс керування Wi-Fi.
   */
  WiFiContext();

  /**
   * @brief Звільняє ресурси контексту.
   */
  ~WiFiContext() override;

protected:
  /**
   * @brief Перевіряє завершення мережевих операцій.
   *
   * @return true, щоб продовжити обробку інтерфейсу; false, щоб її пропустити.
   */
  bool loop() override;

  /**
   * @brief Обробляє дотики й жести.
   */
  void update() override;

private:
  struct ScanEvent
  {
    /**
     * @brief Створює захист callback для контексту.
     *
     * @param context Контекст, який оброблятиме завершення.
     */
    explicit ScanEvent(WiFiContext* context) : mutex{xSemaphoreCreateMutex()}, owner{context} {}

    /**
     * @brief Звільняє захист після завершення всіх callback.
     */
    ~ScanEvent()
    {
      if (mutex)
        vSemaphoreDelete(mutex);
    }

    SemaphoreHandle_t mutex;
    WiFiContext* owner;
  };

  enum class Mode : uint8_t
  {
    MAIN,
    PASSWORD,
    ACTIONS
  };

  enum class Operation : uint8_t
  {
    NONE,
    SCAN,
    CONNECT
  };

  enum WidgetId : uint16_t
  {
    ID_MENU = 1,
    ID_PASSWORD,
    ID_KEYBOARD,
    ID_CAPS,
    ID_SYMBOLS,
    ID_BACKSPACE,
    ID_CONNECT,
    ID_SPACE
  };

  enum ItemId : uint16_t
  {
    ID_WIFI = 1,
    ID_CURRENT,
    ID_DISCONNECT,
    ID_FORGET,
    ID_NETWORK_FIRST = 16
  };

  /**
   * @brief Відображає список мереж і стан Wi-Fi.
   */
  void showMain();

  /**
   * @brief Відображає введення пароля для вибраної мережі.
   */
  void showPassword();

  /**
   * @brief Створює клавіатуру відповідно до вибраного регістру.
   */
  void showKeyboard();

  /**
   * @brief Відображає дії для вибраної мережі.
   */
  void showActions();

  /**
   * @brief Запускає сканування доступних мереж.
   */
  void startScan();

  /**
   * @brief Обробляє подію завершення або тайм-аут сканування в потоці контексту.
   *
   * @param event Стан відповідної операції.
   * @param timed_out Чи завершилося очікування за тайм-аутом.
   */
  void finishScan(const std::shared_ptr<ScanEvent>& event, bool timed_out);

  /**
   * @brief Запускає підключення до вибраної мережі.
   *
   * @param password Пароль або порожній рядок для відкритої мережі.
   * @param save_password Чи зберігати пароль після успішного підключення.
   */
  void connect(const String& password, bool save_password);

  /**
   * @brief Обробляє натискання на елемент поточного екрана.
   */
  void handleTouch();

  std::vector<String> _networks;
  String _selected_ssid;
  String _pending_password;
  std::shared_ptr<ScanEvent> _scan_event;
  pixeler::FixedMenu* _menu{nullptr};
  pixeler::FixedMenu* _actions{nullptr};
  pixeler::Keyboard* _keyboard{nullptr};
  pixeler::TextBox* _password{nullptr};
  uint32_t _operation_started{0};
  Mode _mode{Mode::MAIN};
  Operation _operation{Operation::NONE};
  bool _uppercase{false};
  bool _symbols{false};
  bool _save_password{false};
  bool _ignore_release{false};
};
