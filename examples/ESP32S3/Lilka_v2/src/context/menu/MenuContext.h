#pragma once

#include "context/IContext.h"
#include "widget/menu/FixedMenu.h"
#include "widget/scrollbar/ScrollBar.h"

using namespace pixeler;

class MenuContext : public IContext
{
public:
  MenuContext();
  virtual ~MenuContext() override;

protected:
  virtual bool loop() override;
  virtual void update() override;

private:
  enum WidgetID : uint8_t
  {
    ID_MENU = 1,
    ID_SCROLLBAR,
  };

  enum ItemID : uint8_t
  {
    ID_ITEM_FILES = 1,
    ID_ITEM_MP3,
    ID_ITEM_GAMES,
    ID_ITEM_READER,
    ID_ITEM_WIFI,
    ID_ITEM_PREF_SEL,
    ID_ITEM_FIRMWARE,
    ID_ITEM_MAP,
    ID_ITEM_APPS,
    ID_ITEM_SYNTH,
  };

  FixedMenu* _menu;
  ScrollBar* _scrollbar;

  static uint8_t _last_sel_item_pos;

  /**
   * @brief Додає пункт головного меню з піктограмою.
   *
   * @param id Ідентифікатор пункту.
   * @param text Назва пункту.
   * @param icon Зображення піктограми RGB565.
   */
  void addMenuItem(uint16_t id, const char* text, const uint16_t* icon);

  /** @brief Переміщує фокус меню вгору. */
  void up();

  /** @brief Переміщує фокус меню вниз. */
  void down();

  /** @brief Відкриває вибраний розділ. */
  void ok();
};
