#pragma once

#include "widget/keyboard/Keyboard.h"

namespace pixeler
{
  class TextBox;
}

class InputKeyboard
{
public:
  using Filter = bool (*)(const String& text, const String& key);

  enum class Action : uint8_t
  {
    NONE,
    CONFIRM,
    BACK,
    UP,
    DOWN,
    LEFT,
    RIGHT,
    UNDO,
    ERASE,
    DEL,
    SPACE,
    ENTER,
    TAB,
    HOME,
    END,
    DUPLICATE,
    SELECT_MODE,
    COPY,
    CUT,
    PASTE,
    TOGGLE_KEYBOARD,
    MENU,
    SUBMIT,
    CANCEL
  };

  /**
   * @brief Створює клавіатуру однорядкового поля з початковою англійською розкладкою.
   *
   * @param id Ідентифікатор віджета.
   * @param uppercase Чи починати з великих літер.
   * @return Віджет, який потрібно передати у власність контейнера.
   */
  pixeler::Keyboard* createDialog(uint16_t id, bool uppercase = false);

  /**
   * @brief Створює клавіатуру редактора з клавішами переносу рядка і табуляції.
   *
   * @param id Ідентифікатор віджета.
   * @param ukrainian Чи ввімкнути українську розкладку.
   * @param uppercase Чи ввімкнути верхній регістр.
   * @param symbols Чи показати символи.
   * @return Віджет, який потрібно передати у власність контейнера.
   */
  pixeler::Keyboard* createEditor(uint16_t id, bool ukrainian, bool uppercase, bool symbols);

  /**
   * @brief Відновлює клавіатуру редактора з останньою розкладкою.
   *
   * @param id Ідентифікатор віджета.
   * @return Віджет, який потрібно передати у власність контейнера.
   */
  pixeler::Keyboard* createEditor(uint16_t id);

  /**
   * @brief Обробляє навігацію, перемикання розкладки та комбінації з функціональними кнопками.
   *
   * @param[in,out] keyboard Клавіатура або nullptr для керування курсором редактора.
   * @return Дія для поля або NONE, якщо ввід уже оброблено.
   */
  Action readAction(pixeler::Keyboard* keyboard);

  /**
   * @brief Обробляє введення в однорядковому полі та скасування останньої зміни.
   *
   * @param[in,out] keyboard Віджет активної розкладки.
   * @param[in,out] field Поле вводу.
   * @param filter Перевірка тексту й нового символу перед вставленням або nullptr без обмежень.
   * @return SUBMIT для підтвердження, CANCEL для виходу або NONE для продовження вводу.
   */
  Action handleDialog(pixeler::Keyboard& keyboard, pixeler::TextBox& field, Filter filter = nullptr);

  /**
   * @brief Перемикає розкладку або повертає символ активної клавіші.
   *
   * @param[in,out] keyboard Віджет клавіатури.
   * @return Символ UTF-8, керівний символ або порожній рядок після перемикання.
   */
  String readKey(pixeler::Keyboard& keyboard);

private:
  enum Modifier : uint8_t
  {
    MOD_NONE = 0,
    MOD_OK,
    MOD_BACK,
    MOD_R_UP,
    MOD_R_DOWN
  };

  uint32_t _mod_start{0};
  uint8_t _chord_dirs{0};
  Modifier _active_mod{MOD_NONE};
  Action _on_mod_release{Action::NONE};
  // shortcut: одне скасування в TextBox; для кількох кроків потрібна історія змін.
  bool _undo_insert{false};
  char _deleted_char[5]{};
  bool _ukrainian{false};
  bool _uppercase{false};
  bool _symbols{false};
  bool _multiline{false};

  /**
   * @brief Перемикає регістр, зберігаючи позицію фокусу.
   *
   * @param[in,out] keyboard Поточний віджет або nullptr, якщо клавіатура прихована.
   */
  void toggleCase(pixeler::Keyboard* keyboard);

  /**
   * @brief Перемикає мову розкладки (EN/UA), зберігаючи позицію фокусу.
   *
   * @param[in,out] keyboard Поточний віджет або nullptr, якщо клавіатура прихована.
   */
  void toggleLanguage(pixeler::Keyboard* keyboard);

  /**
   * @brief Перемикає розкладку символів, зберігаючи позицію фокусу.
   *
   * @param[in,out] keyboard Поточний віджет або nullptr, якщо клавіатура прихована.
   */
  void toggleSymbols(pixeler::Keyboard* keyboard);

  /**
   * @brief Створює віджет з активною розкладкою.
   *
   * @param id Ідентифікатор віджета.
   * @return Новий віджет клавіатури.
   */
  pixeler::Keyboard* create(uint16_t id) const;

  /**
   * @brief Заповнює клавіатуру рядками поточної розкладки.
   *
   * @param[in,out] keyboard Віджет клавіатури.
   */
  void populate(pixeler::Keyboard& keyboard) const;
};
