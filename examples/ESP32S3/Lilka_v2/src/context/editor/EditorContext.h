#pragma once

#include "context/IContext.h"
#include "widget/keyboard/Keyboard.h"
#include "widget/menu/FixedMenu.h"
#include "widget/text/TextArea.h"

using namespace pixeler;

class EditorContext : public IContext
{
public:
  /**
   * @brief Створює редактор і завантажує файл.
   *
   * @param path Шлях до файлу без точки монтування.
   */
  explicit EditorContext(const String& path);
  virtual ~EditorContext() override;

  /**
   * @brief Перевіряє, чи вдалося завантажити файл.
   *
   * @return true Якщо файл завантажено.
   * @return false Якщо файл не вдалося завантажити.
   */
  bool isReady() const;

protected:
  virtual bool loop() override;
  virtual void update() override;

private:
  enum Mode : uint8_t
  {
    MODE_CURSOR,
    MODE_KEYBOARD,
    MODE_MENU
  };

  enum MenuPage : uint8_t
  {
    MENU_MAIN,
    MENU_COLORS,
    MENU_PALETTE
  };

  /**
   * @brief Показує або оновлює екранну клавіатуру.
   */
  void showKeyboard();

  /**
   * @brief Обробляє вибрану клавішу екранної клавіатури.
   */
  void keyboardClick();

  /**
   * @brief Показує меню збереження та виходу.
   *
   * @param exiting Чи було меню відкрито для виходу.
   */
  void showMenu(bool exiting);

  /**
   * @brief Закриває меню редактора.
   */
  void hideMenu();

  /**
   * @brief Показує список кольорів підсвітки.
   */
  void showColorMenu();

  /**
   * @brief Показує палітру для вибраного типу підсвітки.
   *
   * @param index Індекс типу підсвітки.
   */
  void showColorPalette(uint8_t index);

  /**
   * @brief Завантажує збережені кольори підсвітки.
   */
  void loadSyntaxColors();

  /**
   * @brief Застосовує колір до вибраного типу підсвітки.
   *
   * @param index Індекс типу підсвітки.
   * @param color Колір у форматі RGB565.
   */
  void applySyntaxColor(uint8_t index, uint16_t color);

  /**
   * @brief Показує довідку про комбінації клавіш.
   */
  void showShortcuts();

  /**
   * @brief Закриває довідку та повертає до меню.
   */
  void hideShortcuts();

  /**
   * @brief Зберігає текст у відкритий файл.
   *
   * @return true Якщо файл збережено.
   * @return false Якщо запис не вдався.
   */
  bool save();

private:
  String _path;
  IWidgetContainer* _editor_container{nullptr};
  TextArea* _editor{nullptr};
  Keyboard* _keyboard{nullptr};
  FixedMenu* _menu{nullptr};
  Notification* _shortcuts{nullptr};
  unsigned long _left_move_time{0};
  Mode _mode{MODE_CURSOR};
  MenuPage _menu_page{MENU_MAIN};
  uint8_t _color_index{0};
  uint8_t _chord_buttons{0};
  bool _left_active{false};
  bool _ok_active{false};
  bool _shortcut_used{false};
  bool _suppress_back{false};
  bool _ready{false};
  bool _dirty{false};
  bool _ukrainian{false};
  bool _uppercase{false};
  bool _symbols{false};
  bool _exiting{false};
  bool _crlf{false};
};
