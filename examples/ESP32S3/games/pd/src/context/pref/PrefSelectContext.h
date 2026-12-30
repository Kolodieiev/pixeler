#pragma once

#include "context/IContext.h"
#include "widget/menu/FixedMenu.h"
#include "widget/scrollbar/ScrollBar.h"

using namespace pixeler;

class PrefSelectContext : public IContext
{
public:
  PrefSelectContext();
  virtual ~PrefSelectContext() override {}

protected:
  virtual bool loop() override;
  virtual void update() override;

private:
  enum WidgetId : uint8_t
  {
    ID_MENU = 2,
    ID_SCROLLBAR,
    ID_TOGGLE,
    ID_ERR_LBL,
  };

  enum ItemID : uint8_t
  {
    ITEM_ID_BRIGHT = 1,
    ITEM_ID_WIFI_AUTOCONN,
    ITEM_ID_LED_GREET,
    ITEM_ID_WATCH,
    ITEM_ID_FILE_SERVER,
    ITEM_ID_WIFI_POWER,
  };

  enum Mode : uint8_t
  {
    MODE_NORMAL = 0,
    MODE_SD_UNCONN,
    MODE_USB_WAIT,
  };

  FixedMenu* _menu{nullptr};
  ScrollBar* _scrollbar{nullptr};
  Mode _mode{MODE_NORMAL};

  /**
   * @brief Додає пункт меню налаштувань.
   *
   * @param id Ідентифікатор пункту.
   * @param text Назва пункту.
   */
  void addMenuItem(uint16_t id, const char* text);

  /**
   * @brief Зберігає новий стан вибраного перемикача.
   *
   * @param key Назва налаштування.
   * @param subdir Каталог налаштування.
   */
  void toggleSetting(const char* key, const String& subdir);

  /** @brief Обробляє вибраний пункт меню. */
  void ok();

  /** @brief Показує повідомлення про відсутню карту пам'яті. */
  void showSDErrTmpl();

  /** @brief Показує екран очікування підключення USB-накопичувача. */
  void showUsbWaitTmpl();

  /** @brief Показує список налаштувань. */
  void showMainTmpl();
};
