#pragma once

#include "../../InputKeyboard.h"
#include "context/IContext.h"
#include "widget/text/TextBox.h"

using namespace pixeler;

class PrefFileServerContext : public IContext
{
public:
  PrefFileServerContext();
  virtual ~PrefFileServerContext() override {}

protected:
  virtual bool loop() override;
  virtual void update() override;

private:
  enum WidgetId : uint8_t
  {
    ID_NAVBAR = 2,
    ID_LBL_SSID,
    ID_LBL_PWD,
    ID_TXT_SSID,
    ID_TXT_PWD,
    ID_KEYBOARD,
    ID_TXT_DIALOG
  };

  enum Mode : uint8_t
  {
    MODE_MAIN,
    MODE_DIALOG
  };

  String _ssid_str;
  String _pwd_str;
  Label* _ssid_lbl{nullptr};
  TextBox* _ssid_txt{nullptr};
  Label* _pwd_lbl{nullptr};
  TextBox* _pwd_txt{nullptr};
  Keyboard* _keyboard{nullptr};
  TextBox* _dialog_txt{nullptr};

  InputKeyboard _input_keyboard;
  bool _is_ssid_edit = true;

  Mode _mode = MODE_MAIN;

  /** @brief Показує налаштування точки доступу. */
  void showMainTmpl();

  /** @brief Показує редактор вибраного поля. */
  void showDialogTmpl();

  /** @brief Зберігає введене значення та повертає до полів. */
  void hideDialog();

  /**
   * @brief Зберігає назву й пароль точки доступу.
   *
   * @return true Якщо обидва значення збережено; false якщо хоча б один запис не вдався.
   */
  bool saveSettings();

  /** @brief Обробляє переміщення вгору. */
  void up();

  /** @brief Обробляє переміщення вниз. */
  void down();

  /** @brief Обробляє переміщення ліворуч. */
  void left();

  /** @brief Обробляє переміщення праворуч. */
  void right();

  /** @brief Обробляє коротке натискання OK. */
  void ok();

  /** @brief Обробляє утримання OK. */
  void okPressed();

  /** @brief Обробляє коротке натискання BACK. */
  void back();

  /** @brief Обробляє утримання BACK. */
  void backPressed();

  /** @brief Перемикає фокус між SSID та паролем. */
  void changeTbFocus();
};
