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
  /**
   * @brief Створює порожній контейнер на весь екран.
   *
   * @return Новий контейнер.
   */
  static EmptyLayout* getEmptyLayout();

  /**
   * @brief Створює підпис пункту меню з прокручуванням у фокусі.
   *
   * @param text Текст підпису.
   * @param font_ptr Шрифт.
   * @param text_size Масштаб тексту.
   * @return Новий підпис.
   */
  static Label* getItemLabel(const String& text, const uint8_t* font_ptr = font_unifont, uint8_t text_size = 1);

  /**
   * @brief Створює пункт меню з підсвічуванням у фокусі.
   *
   * @param id Ідентифікатор пункту.
   * @return Новий пункт меню.
   */
  static MenuItem* getMenuItem(uint16_t id = 1);

  /**
   * @brief Створює іконку каталогу для пункту меню.
   *
   * @return Image* Нова іконка, яку бере у власність пункт меню.
   */
  static Image* getFolderIcon();

  /**
   * @brief Створює меню з динамічним завантаженням пунктів.
   *
   * @param id Ідентифікатор меню.
   * @return Нове меню.
   */
  static DynamicMenu* getDynamicMenu(uint16_t id);

  /**
   * @brief Створює повноекранне повідомлення про стан.
   *
   * @param id Ідентифікатор віджета.
   * @param text Текст повідомлення.
   * @param text_size Масштаб тексту.
   * @return Нове повідомлення.
   */
  static Label* getStatusMsgLable(uint16_t id, const String& text, uint8_t text_size = 1);

  /**
   * @brief Створює клавіатуру з малими англійськими літерами.
   *
   * @param id Ідентифікатор віджета.
   * @return Нова клавіатура.
   */
  static Keyboard* getStandardEnKeyboard(uint16_t id);

  /**
   * @brief Створює клавіатуру з великими англійськими літерами.
   *
   * @param id Ідентифікатор віджета.
   * @return Нова клавіатура.
   */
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

  /**
   * @brief Створює центрований заголовок на ширину екрана.
   *
   * @param id Ідентифікатор віджета.
   * @param text Текст заголовка.
   * @return Новий заголовок.
   */
  static Label* getWindowHeader(uint16_t id, const String& text);

  /**
   * @brief Створює контекстне меню з циклічною навігацією.
   *
   * @param id Ідентифікатор меню.
   * @return Нове контекстне меню.
   */
  static FixedMenu* getContextMenu(uint16_t id);
};
