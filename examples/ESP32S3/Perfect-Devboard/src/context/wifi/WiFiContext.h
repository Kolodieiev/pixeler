#pragma once

#include "../InputKeyboard.h"
#include "context/IContext.h"
#include "manager/WiFiManager.h"
#include "widget/menu/FixedMenu.h"
#include "widget/text/Label.h"
#include "widget/text/TextBox.h"

using namespace pixeler;

class WiFiContext : public IContext
{
public:
  WiFiContext();
  ~WiFiContext() override = default;

protected:
  bool loop() override;
  void update() override;

private:
  enum WidgetId : uint8_t
  {
    ID_MAIN_MENU = 1,
    ID_CTX_MENU,
    ID_ERR_LBL,
    ID_PWD_TXT,
    ID_KEYBOARD
  };

  using StateHandler = void (WiFiContext::*)();
  enum class Action : uint8_t
  {
    NONE,
    UP,
    DOWN,
    LEFT,
    RIGHT,
    SELECT,
    CONFIRM,
    TOGGLE_CASE,
    BACK,
    EXIT
  };

  /**
   * @brief Опитує кнопки в порядку пріоритету.
   *
   * @return Перша активна дія або Action::NONE.
   */
  Action readAction();

  /** @brief Обробляє список мереж. */
  void handleMain();

  /** @brief Обробляє дії контекстного меню. */
  void handleMenu();

  /** @brief Обробляє введення пароля. */
  void handlePassword();

  /** @brief Обробляє вихід з екрана помилки SD. */
  void handleStorageError();

  enum ItemId : uint8_t
  {
    ID_ITEM_WIFI_STATE = 1,
    ID_ITEM_IP,
    ID_ITEM_DISCONN,
    ID_ITEM_FORGET,
    ID_ITEM_CUR_NET  // Повинен бути завжди останнім в перечисленні
  };
  //
  void showSDErrTmpl();
  void showMainTmpl();
  void showEnterPwdTmpl();
  void showContextMenuTmpl();
  void hideContextMenu();
  //
  void addCurrSSIDItem();
  //

  /**
   * @brief Перемикає модуль Wi-Fi та оновлює список мереж.
   */
  void toggleWiFi();

  /**
   * @brief Виконує вибрану дію контекстного меню мережі.
   */
  void handleContextSelection();

  /** @brief Виконує вибір у списку мереж. */
  void selectNetwork();

  /** @brief Відписує контекст від подій і повертає головне меню. */
  void leaveWiFi();

  void savePressed();
  //
  void scanSSIDs();

  /**
   * @brief Очищує список мереж, зберігаючи перемикач стану Wi-Fi.
   */
  void clearSSIDList();

  void updateSSIDList(bool without_scanning = false);
  void connectToSSID(const String& ssid);
  /**
   * @brief Обробляє результат підключення в задачі інтерфейсу.
   *
   * @param ssid Назва мережі, до якої виконувалося підключення.
   * @param status Результат спроби підключення.
   * @param password Новий пароль; nullptr, якщо використовувався збережений пароль.
   */
  void handleConnectionResult(const String& ssid, wl_status_t status, const String* password);

  static void scanCompleteHandler(void* arg);
  static void connDoneHandler(void* arg, const String& ssid, wl_status_t conn_status);

private:
  String _sel_ssid;
  std::vector<String> _ssids;

  FixedMenu* _main_menu;
  FixedMenu* _context_menu;
  TextBox* _pwd_txt;
  Keyboard* _keyboard;

  StateHandler _state_handler{&WiFiContext::handleMain};
  bool _scan_list_pending{false};

  InputKeyboard _input_keyboard;
};
