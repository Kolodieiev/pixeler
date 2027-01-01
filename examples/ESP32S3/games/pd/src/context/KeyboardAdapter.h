#pragma once

#include "ui/InputKeyboard.h"

class KeyboardAdapter
{
public:
  using Action = pixeler::InputKeyboard::Action;
  using Filter = pixeler::InputKeyboard::Filter;

  /**
   * @brief Створює адаптер екранної клавіатури з темою та кнопками прошивки.
   */
  KeyboardAdapter();

  /**
   * @brief Створює клавіатуру однорядкового діалогу.
   *
   * @param id Ідентифікатор віджета.
   * @param uppercase Чи починати з верхнього регістру.
   * @return Новий віджет клавіатури.
   */
  pixeler::Keyboard* createDialog(uint16_t id, bool uppercase = false);

  /**
   * @brief Створює клавіатуру редактора із заданою початковою розкладкою.
   *
   * @param id Ідентифікатор віджета.
   * @param ukrainian Чи ввімкнути українську розкладку.
   * @param uppercase Чи ввімкнути верхній регістр.
   * @param symbols Чи показати символи.
   * @return Новий віджет клавіатури.
   */
  pixeler::Keyboard* createEditor(uint16_t id, bool ukrainian, bool uppercase, bool symbols);

  /**
   * @brief Відновлює клавіатуру редактора з останньою розкладкою.
   *
   * @param id Ідентифікатор віджета.
   * @return Новий віджет клавіатури.
   */
  pixeler::Keyboard* createEditor(uint16_t id);

  /**
   * @brief Опитує кнопки плати та передає стан у контролер клавіатури.
   *
   * @param[in,out] keyboard Клавіатура або nullptr для керування курсором редактора.
   * @return Розпізнана дія або Action::NONE.
   */
  Action readAction(pixeler::Keyboard* keyboard);

  /**
   * @brief Обробляє введення в однорядковому діалозі.
   *
   * @param[in,out] keyboard Віджет активної розкладки.
   * @param[in,out] field Поле вводу.
   * @param filter Перевірка тексту й нового символу або nullptr.
   * @return Action::SUBMIT, Action::CANCEL або Action::NONE.
   */
  Action handleDialog(pixeler::Keyboard& keyboard, pixeler::TextBox& field, Filter filter = nullptr);

  /**
   * @brief Перемикає розкладку або повертає символ активної клавіші.
   *
   * @param[in,out] keyboard Віджет клавіатури.
   * @return Символ UTF-8, керівний символ або порожній рядок.
   */
  String readKey(pixeler::Keyboard& keyboard);

private:
  /**
   * @brief Зчитує поточний стан фізичних кнопок у бітову маску InputKeyboard::KeyMask.
   *
   * @return Бітова маска утримуваних кнопок.
   */
  static uint8_t pollKeys();

  pixeler::InputKeyboard _keyboard;
};
