#include "JmeInputAdapter.h"

#include "driver/input/Input.h"
#include "lib/jme/context/JmeInput.h"

using namespace pixeler;
using pixeler::jme::JmeInput;

uint8_t JmeInputAdapter::pollKeys()
{
  uint8_t mask = JmeInput::KEY_NONE;
  if (_input.isHoldedRaw(BtnID::BTN_UP))
    mask |= JmeInput::KEY_UP;
  if (_input.isHoldedRaw(BtnID::BTN_DOWN))
    mask |= JmeInput::KEY_DOWN;
  if (_input.isHoldedRaw(BtnID::BTN_LEFT))
    mask |= JmeInput::KEY_LEFT;
  if (_input.isHoldedRaw(BtnID::BTN_RIGHT))
    mask |= JmeInput::KEY_RIGHT;
  if (_input.isHoldedRaw(BtnID::BTN_OK))
    mask |= JmeInput::KEY_OK;
  if (_input.isHoldedRaw(BtnID::BTN_BACK))
    mask |= JmeInput::KEY_BACK;
  if (_input.isHoldedRaw(BtnID::BTN_R_UP))
    mask |= JmeInput::KEY_R_UP;
  if (_input.isHoldedRaw(BtnID::BTN_R_DOWN))
    mask |= JmeInput::KEY_R_DOWN;
  return mask;
}
