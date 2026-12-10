/*
 * Генератор віджетів.
 * Використовується тут для часткового очищення файлів вікон від однотипного коду.
 */

#pragma once

#include "driver/graphics/DisplayWrapper.h"
#include "resources/ch32_pins_def.h"
#include "resources/colors.h"
#include "resources/kb_btn_id.h"
#include "resources/strings.h"
#include "resources/ui_const.h"
#include "widget/image/Image.h"
#include "widget/keyboard/Keyboard.h"
#include "widget/layout/EmptyLayout.h"
#include "widget/menu/DynamicMenu.h"
#include "widget/menu/FixedMenu.h"
#include "widget/menu/item/MenuItem.h"
#include "widget/text/Label.h"

using namespace pixeler;

class WidgetCreator
{
public:
  static EmptyLayout* getEmptyLayout();
  static Label* getItemLabel(const String& text, const uint8_t* font_ptr = font_unifont, uint8_t text_size = 1);
  static MenuItem* getMenuItem(uint16_t id = 1);
  /**
   * @brief Створює іконку каталогу для пункту меню.
   *
   * @return Image* Нова іконка, яку бере у власність пункт меню.
   */
  static Image* getFolderIcon();
  static DynamicMenu* getDynamicMenu(uint16_t id);
  static Label* getStatusMsgLable(uint16_t id, const String& text, uint8_t text_size = 1);
  static Keyboard* getStandardEnKeyboard(uint16_t id);
  static Keyboard* getCapsdEnKeyboard(uint16_t id);
  /**
   * @brief Створює клавіатуру для редагування тексту.
   *
   * @param id Ідентифікатор віджета.
   * @param ukrainian Чи використовувати українську розкладку.
   * @param uppercase Чи використовувати верхній регістр.
   * @param symbols Чи показувати сторінку символів.
   * @return Keyboard* Створена клавіатура.
   */
  static Keyboard* getEditorKeyboard(uint16_t id, bool ukrainian, bool uppercase, bool symbols);
  static Label* getWindowHeader(uint16_t id, const String& text);
  static FixedMenu* getContextMenu(uint16_t id);
};
