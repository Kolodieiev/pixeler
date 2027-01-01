#include "InputKeyboard.h"

#include "driver/graphics/DisplayWrapper.h"
#include "driver/input/Input.h"
#include "resources/colors.h"
#include "widget/text/TextBox.h"

using namespace pixeler;

static constexpr uint8_t CHORD_LEFT{1u};
static constexpr uint8_t CHORD_DOWN{2u};
static constexpr uint8_t CHORD_UP{4u};
static constexpr uint8_t CHORD_RIGHT{8u};

static constexpr uint16_t KEYBOARD_HEIGHT = 100;
static constexpr uint16_t DIALOG_TOP = (UI_HEIGHT - KEYBOARD_HEIGHT) / 2;
static constexpr uint8_t ROW_HEIGHT = 19;
static constexpr uint8_t KEY_HEIGHT = 17;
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
 * @return Новий рядок.
 */
static KeyboardRow* addRow(Keyboard& keyboard)
{
  KeyboardRow* row = new KeyboardRow(keyboard.getSize() + 1);
  row->setHeight(ROW_HEIGHT);
  row->setBtnHeight(KEY_HEIGHT);
  keyboard.addWidget(row);
  return row;
}

/**
 * @brief Додає клавішу зі спільним оформленням.
 *
 * @param[in,out] row Рядок клавіатури.
 * @param id Ідентифікатор у межах рядка.
 * @param text Підпис клавіші.
 */
static void addKey(KeyboardRow& row, uint16_t id, const String& text)
{
  Label* key = new Label(id);
  key->setText(text);
  key->setFont(font_6x12);
  key->setGravity(IWidget::GRAVITY_CENTER);
  key->setAlign(IWidget::ALIGN_CENTER);
  key->setFocusBorderColor(THEME_FOCUS_BORDER);
  key->setChangingBorder(true);
  key->setFocusBackColor(COLOR_FOCUS_BACK);
  key->setChangingBack(true);
  key->setTextColor(THEME_TEXT);
  key->setBackColor(COLOR_BTN_BACK);
  row.addWidget(key);
}

Keyboard* InputKeyboard::createDialog(uint16_t id, bool uppercase)
{
  *this = InputKeyboard{};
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
  keyboard->setWidth(UI_WIDTH);
  keyboard->setHeight(KEYBOARD_HEIGHT);
  keyboard->setPos(0, _multiline ? UI_HEIGHT - KEYBOARD_HEIGHT : DIALOG_TOP);
  keyboard->setBackColor(COLOR_MAIN_BACK);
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
    KeyboardRow* row = addRow(keyboard);
    uint16_t key_id = 1;
    const char* text = rows[i];
    while (*text)
    {
      String key(*text++);
      while ((static_cast<uint8_t>(*text) & 0xC0u) == 0x80u)
        key += *text++;

      addKey(*row, key_id++, key);
    }
  }

  KeyboardRow* controls = addRow(keyboard);
  for (const Control& control : CONTROLS)
  {
    if (!_multiline && (control.id == CTRL_ENTER || control.id == CTRL_TAB))
      continue;

    addKey(*controls, control.id, control.label);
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

InputKeyboard::Action InputKeyboard::readAction(Keyboard* keyboard)
{
  const bool dialog = keyboard && !_multiline;

  // Блокування драйвером не повинно переривати комбінацію між кадрами.
  _input.setHoldLockTime(0);
  const bool ok = _input.isHolded(BtnID::BTN_OK);
  const bool back = _input.isHolded(BtnID::BTN_BACK);
  const bool r_up = _input.isHolded(BtnID::BTN_R_UP);
  const bool r_down = _input.isHolded(BtnID::BTN_R_DOWN);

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
      _on_mod_release = Action::TOGGLE_KEYBOARD;
    }
    else if (r_down)
    {
      _active_mod = MOD_R_DOWN;
      _on_mod_release = Action::MENU;
    }

    if (_active_mod != MOD_NONE)
      _mod_start = millis();
  }

  uint8_t held = 0;
  if (_active_mod != MOD_NONE || _chord_dirs)
  {
    if (_input.isHolded(BtnID::BTN_LEFT))
      held |= CHORD_LEFT;
    if (_input.isHolded(BtnID::BTN_DOWN))
      held |= CHORD_DOWN;
    if (_input.isHolded(BtnID::BTN_UP))
      held |= CHORD_UP;
    if (_input.isHolded(BtnID::BTN_RIGHT))
      held |= CHORD_RIGHT;
  }
  _input.setHoldLockTime(HOLD_LOCK_TIME_MS);

  const bool mod_held = (_active_mod == MOD_OK && ok) ||
                        (_active_mod == MOD_BACK && back) ||
                        (_active_mod == MOD_R_UP && r_up) ||
                        (_active_mod == MOD_R_DOWN && r_down);

  if (mod_held)
  {
    const uint8_t released = _chord_dirs & ~held;
    _chord_dirs = held;
    if (held)
      _on_mod_release = Action::NONE;

    if (released)
    {
      switch (_active_mod)
      {
        case MOD_OK:
          if (released & CHORD_LEFT)
            return Action::ERASE;
          if (released & CHORD_RIGHT)
            return Action::SPACE;
          if (released & CHORD_DOWN)
          {
            if (!dialog)
              return Action::ENTER;

            _on_mod_release = Action::SUBMIT;
          }
          else if (released & CHORD_UP)
          {
            return Action::TAB;
          }
          break;

        case MOD_BACK:
          if (released & CHORD_LEFT)
            return Action::UNDO;
          if (released & CHORD_RIGHT)
            return Action::DEL;
          if (released & CHORD_UP)
            return Action::HOME;
          if (released & CHORD_DOWN)
            return Action::END;
          break;

        case MOD_R_UP:
          if (released & CHORD_UP)
            toggleCase(keyboard);
          else if (released & CHORD_LEFT)
            toggleLanguage(keyboard);
          else if (released & CHORD_RIGHT)
            toggleSymbols(keyboard);
          else if (released & CHORD_DOWN)
            return Action::DUPLICATE;
          break;

        case MOD_R_DOWN:
          if (released & CHORD_UP)
            return Action::SELECT_MODE;
          if (released & CHORD_RIGHT)
            return Action::COPY;
          if (released & CHORD_LEFT)
            return Action::CUT;
          if (released & CHORD_DOWN)
            return Action::PASTE;
          break;

        default:
          break;
      }
    }

    return Action::NONE;
  }

  _chord_dirs &= held;
  if (_active_mod != MOD_NONE)
  {
    const Modifier finished_mod = _active_mod;
    const Action release_action = _on_mod_release;
    _active_mod = MOD_NONE;
    _on_mod_release = Action::NONE;

    // Підтверджуємо або скасовуємо після відпускання кнопки, щоб не передати натискання наступному екрану.
    if (dialog && millis() - _mod_start >= PRESS_DURATION_TIME_MS)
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

  if (_input.isHolded(BtnID::BTN_UP))
  {
    if (!keyboard)
      return Action::UP;

    keyboard->focusUp();
  }
  else if (_input.isHolded(BtnID::BTN_DOWN))
  {
    if (!keyboard)
      return Action::DOWN;

    keyboard->focusDown();
  }
  else if (_input.isHolded(BtnID::BTN_LEFT))
  {
    if (!keyboard)
      return Action::LEFT;

    keyboard->focusLeft();
  }
  else if (_input.isHolded(BtnID::BTN_RIGHT))
  {
    if (!keyboard)
      return Action::RIGHT;

    keyboard->focusRight();
  }
  return Action::NONE;
}

InputKeyboard::Action InputKeyboard::handleDialog(Keyboard& keyboard, TextBox& field, Filter filter)
{
  const Action action = readAction(&keyboard);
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
