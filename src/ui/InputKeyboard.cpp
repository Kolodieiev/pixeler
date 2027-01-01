#include "InputKeyboard.h"

#include "widget/text/TextBox.h"

namespace pixeler
{
  static constexpr uint8_t DIR_MASK = InputKeyboard::KEY_UP |
      InputKeyboard::KEY_DOWN |
      InputKeyboard::KEY_LEFT |
      InputKeyboard::KEY_RIGHT;

  static constexpr char DIGITS[] = "1234567890";
  static constexpr uint8_t TEXT_ROWS = 4;
  using KeyRows = const char* [TEXT_ROWS];
  static constexpr KeyRows EN_LOWER = {"qwertyuiop", "asdfghjkl", "zxcvbnm", DIGITS};
  static constexpr KeyRows EN_UPPER = {"QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM", DIGITS};
  static constexpr KeyRows UA_LOWER = {"йцукенгшщзх", "фівапролджє", "ячсмитьбюї", DIGITS};
  static constexpr KeyRows UA_UPPER = {"ЙЦУКЕНГШЩЗХ", "ФІВАПРОЛДЖЄ", "ЯЧСМИТЬБЮЇ", DIGITS};
  static constexpr KeyRows SYMBOLS = {DIGITS, "!@#$%^&*()", "-_=+[]{}\\|", ";:'\",.<>/?`~"};

  enum ControlKey : uint16_t
  {
    CTRL_LANGUAGE = 1,
    CTRL_CASE,
    CTRL_SYMBOLS,
    CTRL_SPACE,
    CTRL_ENTER,
    CTRL_BACKSPACE,
    CTRL_TAB
  };

  struct Control
  {
    const char* label;
    ControlKey id;
  };

  static constexpr Control CONTROLS[] = {
      {"LNG", CTRL_LANGUAGE},
      {"Aa", CTRL_CASE},
      {"SYM", CTRL_SYMBOLS},
      {"SP", CTRL_SPACE},
      {"ENT", CTRL_ENTER},
      {"<-", CTRL_BACKSPACE},
      {"TAB", CTRL_TAB}};

  /**
   * @brief Додає порожній рядок після наявних рядків клавіатури.
   *
   * @param[in,out] keyboard Клавіатура, яка володітиме рядком.
   * @param style Параметри висоти рядка та клавіш.
   * @return Новий рядок.
   */
  static KeyboardRow* addRow(Keyboard& keyboard, const InputKeyboard::Style& style)
  {
    KeyboardRow* row = new KeyboardRow(keyboard.getSize() + 1);
    row->setHeight(style.row_height);
    row->setBtnHeight(style.key_height);
    keyboard.addWidget(row);
    return row;
  }

  /**
   * @brief Додає клавішу зі спільним оформленням.
   *
   * @param[in,out] row Рядок клавіатури.
   * @param id Ідентифікатор у межах рядка.
   * @param text Підпис клавіші.
   * @param style Параметри шрифту та кольорів клавіші.
   */
  static void addKey(KeyboardRow& row, uint16_t id, const String& text, const InputKeyboard::Style& style)
  {
    Label* key = new Label(id);
    key->setText(text);
    key->setFont(style.font);
    key->setGravity(IWidget::GRAVITY_CENTER);
    key->setAlign(IWidget::ALIGN_CENTER);
    key->setFocusBorderColor(style.focus_border_color);
    key->setChangingBorder(true);
    key->setFocusBackColor(style.focus_back_color);
    key->setChangingBack(true);
    key->setTextColor(style.key_text_color);
    key->setBackColor(style.key_back_color);
    row.addWidget(key);
  }

  InputKeyboard::InputKeyboard(const Style& style) : _style{style}
  {
  }

  void InputKeyboard::setStyle(const Style& style)
  {
    _style = style;
  }

  void InputKeyboard::resetState()
  {
    _mod_start = 0;
    _last_nav_time = 0;
    _chord_dirs = 0;
    _active_mod = MOD_NONE;
    _on_mod_release = Action::NONE;
    _mod_used = false;
    _undo_insert = false;
    _deleted_char[0] = '\0';
    _ukrainian = false;
    _uppercase = false;
    _symbols = false;
    _multiline = false;
  }

  Keyboard* InputKeyboard::createDialog(uint16_t id, bool uppercase)
  {
    resetState();
    _uppercase = uppercase;

    return create(id);
  }

  Keyboard* InputKeyboard::createEditor(uint16_t id, bool ukrainian, bool uppercase, bool symbols)
  {
    _ukrainian = ukrainian;
    _uppercase = uppercase;
    _symbols = symbols;
    return createEditor(id);
  }

  Keyboard* InputKeyboard::createEditor(uint16_t id)
  {
    _multiline = true;
    return create(id);
  }

  Keyboard* InputKeyboard::create(uint16_t id) const
  {
    Keyboard* keyboard = new Keyboard(id);
    keyboard->setWidth(_style.width);
    keyboard->setHeight(_style.height);
    keyboard->setPos(0, _multiline ? UI_HEIGHT - _style.height : _style.dialog_y);
    keyboard->setBackColor(_style.back_color);
    populate(*keyboard);
    return keyboard;
  }

  void InputKeyboard::populate(Keyboard& keyboard) const
  {
    const char* const* rows;
    if (_symbols)
      rows = SYMBOLS;
    else if (_ukrainian)
      rows = _uppercase ? UA_UPPER : UA_LOWER;
    else
      rows = _uppercase ? EN_UPPER : EN_LOWER;

    const bool restore_focus = keyboard.getSize() != 0;
    const uint16_t x = restore_focus ? keyboard.getFocusXPos() : 0;
    const uint16_t y = restore_focus ? keyboard.getFocusYPos() : 0;
    if (restore_focus)
      keyboard.delWidgets();

    for (uint8_t i = 0; i < TEXT_ROWS; ++i)
    {
      KeyboardRow* row = addRow(keyboard, _style);
      uint16_t key_id = 1;
      const char* text = rows[i];
      while (*text)
      {
        String key(*text++);
        while ((static_cast<uint8_t>(*text) & 0xC0u) == 0x80u)
          key += *text++;

        addKey(*row, key_id++, key, _style);
      }
    }

    KeyboardRow* controls = addRow(keyboard, _style);
    for (const Control& control : CONTROLS)
    {
      if (!_multiline && (control.id == CTRL_ENTER || control.id == CTRL_TAB))
        continue;

      addKey(*controls, control.id, control.label, _style);
    }

    keyboard.setFocusPos(x, y);
  }

  void InputKeyboard::toggleCase(Keyboard* keyboard)
  {
    _uppercase = !_uppercase;
    if (keyboard && !_symbols)
      populate(*keyboard);
  }

  void InputKeyboard::toggleLanguage(Keyboard* keyboard)
  {
    _ukrainian = !_ukrainian;
    if (keyboard && !_symbols)
      populate(*keyboard);
  }

  void InputKeyboard::toggleSymbols(Keyboard* keyboard)
  {
    _symbols = !_symbols;
    if (keyboard)
      populate(*keyboard);
  }

  String InputKeyboard::readKey(Keyboard& keyboard)
  {
    if (keyboard.getFocusYPos() != TEXT_ROWS)
      return keyboard.getCurrBtnTxt();

    switch (keyboard.getCurrBtnID())
    {
      case CTRL_LANGUAGE:
        toggleLanguage(&keyboard);
        break;

      case CTRL_CASE:
        toggleCase(&keyboard);
        break;

      case CTRL_SYMBOLS:
        toggleSymbols(&keyboard);
        break;

      case CTRL_SPACE:
        return String(' ');
      case CTRL_ENTER:
        return String('\n');
      case CTRL_BACKSPACE:
        return String('\b');
      case CTRL_TAB:
        return String('\t');
    }

    return emptyString;
  }

  InputKeyboard::Action InputKeyboard::readAction(Keyboard* keyboard, uint8_t held_mask)
  {
    if (!held_mask && _active_mod == MOD_NONE && !_chord_dirs)
    {
      _last_nav_time = 0;
      return Action::NONE;
    }

    const bool dialog = keyboard && !_multiline;
    const bool ok = (held_mask & KEY_OK) != 0;
    const bool back = (held_mask & KEY_BACK) != 0;
    const bool r_up = (held_mask & KEY_R_UP) != 0;
    const bool r_down = (held_mask & KEY_R_DOWN) != 0;

    if (_active_mod == MOD_NONE && !_chord_dirs)
    {
      if (ok)
      {
        _active_mod = MOD_OK;
        _on_mod_release = Action::CONFIRM;
      }
      else if (back)
      {
        _active_mod = MOD_BACK;
        _on_mod_release = Action::BACK;
      }
      else if (r_up)
      {
        _active_mod = MOD_R_UP;
        _on_mod_release = Action::NONE;
      }
      else if (r_down)
      {
        _active_mod = MOD_R_DOWN;
        _on_mod_release = Action::MENU;
      }

      if (_active_mod != MOD_NONE)
      {
        _mod_start = millis();
        _last_nav_time = 0;
        _mod_used = false;
      }
    }

    const uint8_t held_dirs = held_mask & DIR_MASK;

    const bool mod_held = (_active_mod == MOD_OK && ok) ||
        (_active_mod == MOD_BACK && back) ||
        (_active_mod == MOD_R_UP && r_up) ||
        (_active_mod == MOD_R_DOWN && r_down);

    if (mod_held)
    {
      const uint8_t released = _chord_dirs & ~held_dirs;
      _chord_dirs = held_dirs;
      if (held_dirs)
      {
        _on_mod_release = Action::NONE;
        _mod_used = true;
      }

      if (released)
      {
        switch (_active_mod)
        {
          case MOD_OK:
            if (released & KEY_LEFT)
              return Action::ERASE;
            if (released & KEY_RIGHT)
              return Action::SPACE;
            if (released & KEY_DOWN)
            {
              if (!dialog)
                return Action::ENTER;

              _on_mod_release = Action::SUBMIT;
            }
            else if (released & KEY_UP)
            {
              return Action::TAB;
            }
            break;

          case MOD_BACK:
            if (released & KEY_LEFT)
              return Action::UNDO;
            if (released & KEY_RIGHT)
              return Action::DEL;
            if (released & KEY_UP)
              return Action::HOME;
            if (released & KEY_DOWN)
              return Action::END;
            break;

          case MOD_R_UP:
            if (released & KEY_LEFT)
              toggleLanguage(keyboard);
            else if (released & KEY_RIGHT)
              toggleSymbols(keyboard);
            else if (released & KEY_DOWN)
              return Action::DUPLICATE;
            break;

          case MOD_R_DOWN:
            if (released & KEY_UP)
              return Action::SELECT_MODE;
            if (released & KEY_RIGHT)
              return Action::COPY;
            if (released & KEY_LEFT)
              return Action::CUT;
            if (released & KEY_DOWN)
              return Action::PASTE;
            break;

          default:
            break;
        }
      }

      return Action::NONE;
    }

    _chord_dirs &= held_dirs;
    if (_active_mod != MOD_NONE)
    {
      const Modifier finished_mod = _active_mod;
      const Action release_action = _on_mod_release;
      const bool mod_used = _mod_used;
      _active_mod = MOD_NONE;
      _on_mod_release = Action::NONE;
      _mod_used = false;

      if (finished_mod == MOD_R_UP && !mod_used)
      {
        toggleCase(keyboard);
        return Action::NONE;
      }

      // Підтверджуємо або скасовуємо після відпускання кнопки, щоб не передати натискання наступному екрану.
      if (dialog && millis() - _mod_start >= _style.long_press_ms)
      {
        if (finished_mod == MOD_OK && release_action == Action::CONFIRM)
          return Action::SUBMIT;
        if (finished_mod == MOD_BACK && release_action == Action::BACK)
          return Action::CANCEL;
      }

      return release_action;
    }

    if (_chord_dirs)
      return Action::NONE;

    if (!held_dirs)
    {
      _last_nav_time = 0;
      return Action::NONE;
    }

    const uint32_t now = millis();
    if (_last_nav_time != 0 && now - _last_nav_time < _style.hold_repeat_ms)
      return Action::NONE;

    _last_nav_time = now;

    if (held_dirs & KEY_UP)
    {
      if (!keyboard)
        return Action::UP;

      keyboard->focusUp();
    }
    else if (held_dirs & KEY_DOWN)
    {
      if (!keyboard)
        return Action::DOWN;

      keyboard->focusDown();
    }
    else if (held_dirs & KEY_LEFT)
    {
      if (!keyboard)
        return Action::LEFT;

      keyboard->focusLeft();
    }
    else if (held_dirs & KEY_RIGHT)
    {
      if (!keyboard)
        return Action::RIGHT;

      keyboard->focusRight();
    }

    return Action::NONE;
  }

  InputKeyboard::Action InputKeyboard::handleDialog(Keyboard& keyboard, TextBox& field, uint8_t held_mask, Filter filter)
  {
    const Action action = readAction(&keyboard, held_mask);
    if (action == Action::NONE || action == Action::SUBMIT || action == Action::CANCEL)
      return action;

    String key;
    switch (action)
    {
      case Action::UNDO:
        if (_undo_insert)
        {
          field.removeLastChar();
          _undo_insert = false;
          return Action::NONE;
        }

        key = _deleted_char;
        _deleted_char[0] = '\0';
        break;
      case Action::CONFIRM:
        key = readKey(keyboard);
        break;
      case Action::SPACE:
        key += ' ';
        break;
      case Action::BACK:
      case Action::ERASE:
        key += '\b';
        break;
      default:
        return Action::NONE;
    }

    if (key.isEmpty() || key[0] == '\n' || key[0] == '\r')
      return Action::NONE;

    const String& text = field.getText();
    if (key[0] == '\b')
    {
      if (text.isEmpty())
        return Action::NONE;

      uint32_t start = text.length() - 1;
      while (start && (text[start] & 0xC0) == 0x80)
        --start;

      if (strlcpy(_deleted_char, text.c_str() + start, sizeof(_deleted_char)) >= sizeof(_deleted_char))
        _deleted_char[0] = '\0';

      _undo_insert = false;
      field.removeLastChar();
    }
    else if (!filter || filter(text, key))
    {
      const uint32_t length = text.length();
      field.addChars(key.c_str());
      if (action != Action::UNDO && text.length() > length)
      {
        _deleted_char[0] = '\0';
        _undo_insert = true;
      }
    }

    return Action::NONE;
  }
}  // namespace pixeler
