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
   * @brief Перемикає регістр, зберігаючи позицію фокусу.
   *
   * @param[in,out] keyboard Поточний віджет або nullptr, якщо клавіатура прихована.
   */
  void toggleCase(pixeler::Keyboard* keyboard);

  /**
   * @brief Обробляє натискання в однорядковому полі.
   *
   * @param[in,out] keyboard Віджет активної розкладки.
   * @param[in,out] field Поле вводу.
   * @param filter Перевірка тексту й нового символу перед вставленням або nullptr без обмежень.
   */
  void press(pixeler::Keyboard& keyboard, pixeler::TextBox& field, Filter filter = nullptr);

  /**
   * @brief Перемикає розкладку або повертає символ активної клавіші.
   *
   * @param[in,out] keyboard Віджет клавіатури.
   * @return Символ UTF-8, керівний символ або порожній рядок після перемикання.
   */
  String readKey(pixeler::Keyboard& keyboard);

private:
  bool _ukrainian{false};
  bool _uppercase{false};
  bool _symbols{false};
  bool _multiline{false};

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
