#include "InputKeyboard.h"

#include "driver/graphics/DisplayWrapper.h"
#include "resources/colors.h"
#include "widget/text/TextBox.h"

using namespace pixeler;

static constexpr uint16_t KEYBOARD_HEIGHT = 100;
static constexpr uint16_t DIALOG_TOP = 50;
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
  _ukrainian = false;
  _uppercase = uppercase;
  _symbols = false;
  _multiline = false;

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

String InputKeyboard::readKey(Keyboard& keyboard)
{
  if (keyboard.getFocusYPos() != TEXT_ROWS)
    return keyboard.getCurrBtnTxt();

  switch (keyboard.getCurrBtnID())
  {
    case CTRL_LANGUAGE:
      _ukrainian = !_ukrainian;
      if (!_symbols)
        populate(keyboard);
      break;

    case CTRL_CASE:
      toggleCase(&keyboard);
      break;

    case CTRL_SYMBOLS:
      _symbols = !_symbols;
      populate(keyboard);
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

void InputKeyboard::press(Keyboard& keyboard, TextBox& field, Filter filter)
{
  const String key = readKey(keyboard);
  if (key.isEmpty())
    return;

  if (key[0] == '\b')
    field.removeLastChar();
  else if (!filter || filter(field.getText(), key))
    field.addChars(key.c_str());
}
