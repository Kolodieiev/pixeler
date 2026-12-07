/**
 * @file EditorContext.h
 * @brief Повноекранний контекст текстового редактора на базі віджета TextArea
 */
#pragma once

#include "context/IContext.h"
#include "widget/text/TextArea.h"
#include "widget/keyboard/Keyboard.h"
#include "widget/menu/FixedMenu.h"

using namespace pixeler;

class EditorContext : public IContext
{
public:
  EditorContext();
  /**
   * @brief Відкриває файл у редакторі.
   *
   * @param path Шлях до файлу без точки монтування.
   */
  explicit EditorContext(const String& path);
  virtual ~EditorContext() override;
  /**
   * @brief Перевіряє результат завантаження файлу.
   *
   * @return true Якщо файл завантажено.
   * @return false Якщо файл не вдалося завантажити.
   */
  bool isReady() const;

protected:
  virtual bool loop() override;
  virtual void update() override;

private:
  enum WidgetID : uint8_t
  {
    ID_TEXTAREA = 1,
    ID_KEYBOARD,
    ID_MENU,
  };

  enum CursorAction : uint8_t
  {
    CUR_LEFT = 0,
    CUR_RIGHT,
    CUR_UP,
    CUR_DOWN,
    CUR_START,
    CUR_END,
  };

  struct Utf8Char
  {
    char bytes[5];
  };

#if defined(KEYBOARD_SUPPORT) && !defined(CONFIG_IDF_TARGET_ESP32)
  static void keyPressedHandler(const EspUsbHostKeyboardEvent& event, void* arg);
#endif

  /**
   * @brief Переміщує курсор у заданому напрямку з урахуванням стану виділення.
   *
   * @param action Напрямок або цільова позиція курсора.
   * @param select Якщо true — вмикає/утримує режим виділення, інакше скидає виділення.
   */
  void handleCursorMove(CursorAction action, bool select);

  /**
   * @brief Перемикає розкладку клавіатури між EN та UA.
   */
  void toggleKeyboardLayout();

  /**
   * @brief Виділяє весь текст у редакторі.
   */
  void selectAll();

  /**
   * @brief Знімає обробники клавіатури та виконує перехід у MenuContext.
   */
  void exitToMenu();
  /**
   * @brief Показує екранну клавіатуру.
   */
  void showKeyboard();
  /**
   * @brief Обробляє вибрану клавішу.
   */
  void keyboardClick();
  /**
   * @brief Показує меню збереження.
   *
   * @param exiting Чи запитано вихід.
   */
  void showMenu(bool exiting);
  /**
   * @brief Закриває меню збереження.
   */
  void hideMenu();
  /**
   * @brief Показує довідку про комбінації клавіш.
   */
  void showShortcuts();
  /**
   * @brief Закриває довідку та повертає до меню.
   */
  void hideShortcuts();
  /**
   * @brief Зберігає відкритий файл.
   *
   * @return true Якщо файл збережено.
   * @return false Якщо запис не вдався.
   */
  bool save();

private:
  IWidgetContainer* _editor_container{nullptr};
  TextArea* _editor{nullptr};
  Keyboard* _keyboard{nullptr};
  FixedMenu* _menu{nullptr};
  Notification* _shortcuts{nullptr};
  String _path;
  unsigned long _left_move_time{0};
  uint8_t _chord_buttons{0};
  bool _left_active{false};
  bool _ok_active{false};
  bool _shortcut_used{false};
  bool _suppress_back{false};
  bool _ready{true};
  bool _dirty{false};
  bool _uppercase{false};
  bool _symbols{false};
  bool _exiting{false};
  bool _crlf{false};
  bool _keyboard_ua{false};
  bool _is_ua_layout{false};
};
