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
   * @brief Відкриває файл у редакторі.
   *
   * @param path Шлях до файлу без точки монтування.
   */
  explicit EditorContext(const String& path);
  virtual ~EditorContext() override;

  /**
   * @brief Перевіряє результат завантаження.
   *
   * @return true Якщо файл завантажено.
   * @return false Якщо файл не вдалося завантажити.
   */
  bool isReady() const;

protected:
  virtual bool loop() override;
  virtual void update() override;

private:
  /**
   * @brief Показує або оновлює екранну клавіатуру.
   */
  void showKeyboard();
  /**
   * @brief Обробляє вибрану клавішу.
   */
  void keyboardClick();
  /**
   * @brief Показує меню підтвердження виходу.
   */
  void showExitMenu();
  /**
   * @brief Закриває меню підтвердження.
   */
  void hideMenu();
  /**
   * @brief Зберігає відкритий файл.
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
  bool _ready{false};
  bool _dirty{false};
  bool _ukrainian{false};
  bool _uppercase{false};
  bool _symbols{false};
  bool _crlf{false};
};
