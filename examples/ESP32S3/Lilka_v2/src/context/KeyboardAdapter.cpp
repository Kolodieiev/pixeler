#include "KeyboardAdapter.h"

#include "driver/input/Input.h"
#include "resources/colors.h"

using namespace pixeler;

static constexpr uint16_t KEYBOARD_HEIGHT = 100;

static constexpr InputKeyboard::Style KEYBOARD_STYLE{
    .font = font_6x12,
    .width = UI_WIDTH,
    .height = KEYBOARD_HEIGHT,
    .dialog_y = (UI_HEIGHT - KEYBOARD_HEIGHT) / 2,
    .back_color = COLOR_MAIN_BACK,
    .key_back_color = COLOR_BTN_BACK,
    .key_text_color = THEME_TEXT,
    .focus_back_color = COLOR_FOCUS_BACK,
    .focus_border_color = THEME_FOCUS_BORDER,
    .hold_repeat_ms = HOLD_LOCK_TIME_MS,
    .long_press_ms = PRESS_DURATION_TIME_MS,
    .row_height = 19,
    .key_height = 17,
};

KeyboardAdapter::KeyboardAdapter() : _keyboard{KEYBOARD_STYLE}
{
}

Keyboard* KeyboardAdapter::createDialog(uint16_t id, bool uppercase)
{
  return _keyboard.createDialog(id, uppercase);
}

Keyboard* KeyboardAdapter::createEditor(uint16_t id, bool ukrainian, bool uppercase, bool symbols)
{
  return _keyboard.createEditor(id, ukrainian, uppercase, symbols);
}

Keyboard* KeyboardAdapter::createEditor(uint16_t id)
{
  return _keyboard.createEditor(id);
}

KeyboardAdapter::Action KeyboardAdapter::readAction(Keyboard* keyboard)
{
  return _keyboard.readAction(keyboard, pollKeys());
}

KeyboardAdapter::Action KeyboardAdapter::handleDialog(Keyboard& keyboard, TextBox& field, Filter filter)
{
  return _keyboard.handleDialog(keyboard, field, pollKeys(), filter);
}

String KeyboardAdapter::readKey(Keyboard& keyboard)
{
  return _keyboard.readKey(keyboard);
}

uint8_t KeyboardAdapter::pollKeys()
{
  uint8_t mask = InputKeyboard::KEY_NONE;
  if (_input.isHoldedRaw(BtnID::BTN_UP))
    mask |= InputKeyboard::KEY_UP;
  if (_input.isHoldedRaw(BtnID::BTN_DOWN))
    mask |= InputKeyboard::KEY_DOWN;
  if (_input.isHoldedRaw(BtnID::BTN_LEFT))
    mask |= InputKeyboard::KEY_LEFT;
  if (_input.isHoldedRaw(BtnID::BTN_RIGHT))
    mask |= InputKeyboard::KEY_RIGHT;
  if (_input.isHoldedRaw(BtnID::BTN_OK))
    mask |= InputKeyboard::KEY_OK;
  if (_input.isHoldedRaw(BtnID::BTN_BACK))
    mask |= InputKeyboard::KEY_BACK;
  if (_input.isHoldedRaw(BtnID::BTN_R_UP))
    mask |= InputKeyboard::KEY_R_UP;
  if (_input.isHoldedRaw(BtnID::BTN_R_DOWN))
    mask |= InputKeyboard::KEY_R_DOWN;
  return mask;
}
