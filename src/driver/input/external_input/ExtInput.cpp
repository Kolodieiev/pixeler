#include "ExtInput.h"

#include <cstring>

#include "manager/CoprocessorManager.h"

#ifdef EXT_INPUT

static constexpr uint8_t RESP_PREP_TIME = 1;

namespace pixeler
{
  ExtInput::~ExtInput()
  {
    delete[] _buttons_state;
  }

  void ExtInput::init(uint8_t buf_size)
  {
    delete[] _buttons_state;
    _buttons_state = nullptr;
    _buf_size = buf_size;

    if (_buf_size > 0)
      _buttons_state = new uint8_t[_buf_size]{0};

    _ccpu.connect();
  }

  void ExtInput::update()
  {
    if (_buf_size == 0)
      return;

    const CoprocessorCMD cmd = CCPU_CMD_GET_BTNS_STATE;

    if (!_ccpu.sendCmd(&cmd, sizeof(cmd), RESP_PREP_TIME))
      return;

    if (!_ccpu.readData(_buttons_state, _buf_size))
      std::memset(_buttons_state, 0, _buf_size);
  }

  bool ExtInput::getBtnState(uint8_t btn_pos) const
  {
    const uint8_t byte_index = btn_pos / 8;

    if (byte_index >= _buf_size)
      return false;

    const uint8_t bit_mask = 1u << (7 - (btn_pos % 8));

    return (_buttons_state[byte_index] & bit_mask) != 0;
  }

  void ExtInput::enableBtn(uint8_t btn_pos)
  {
    const uint8_t cmd_data[2] = {CCPU_CMD_BTN_ON, btn_pos};
    _ccpu.sendCmd(cmd_data, sizeof(cmd_data), 2);
  }

  void ExtInput::disableBtn(uint8_t btn_pos)
  {
    const uint8_t cmd_data[2] = {CCPU_CMD_BTN_OFF, btn_pos};
    _ccpu.sendCmd(cmd_data, sizeof(cmd_data), 2);
  }
}  // namespace pixeler

#endif  // EXT_INPUT
