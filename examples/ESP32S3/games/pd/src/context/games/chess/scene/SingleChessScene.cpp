#include "SingleChessScene.h"

namespace chess
{
  static constexpr bool ROTATE_EACH_TURN{true};
  static constexpr bool WHITE_SIDE{true};

  SingleChessScene::SingleChessScene(DataStream& stored_objs)
      : IChessScene(stored_objs, ROTATE_EACH_TURN, WHITE_SIDE)
  {
  }

  void SingleChessScene::update()
  {
    if (_input.isPressed(BtnID::BTN_BACK))
    {
      _is_released = true;
      return;
    }

    if (_input.isHolded(BtnID::BTN_UP))
    {
      if (_board.isWhiteTurn())
        moveCursorUp();
      else
        moveCursorDown();
    }
    else if (_input.isHolded(BtnID::BTN_DOWN))
    {
      if (_board.isWhiteTurn())
        moveCursorDown();
      else
        moveCursorUp();
    }
    else if (_input.isHolded(BtnID::BTN_RIGHT))
    {
      if (_board.isWhiteTurn())
        moveCursorRight();
      else
        moveCursorLeft();
    }
    else if (_input.isHolded(BtnID::BTN_LEFT))
    {
      if (_board.isWhiteTurn())
        moveCursorLeft();
      else
        moveCursorRight();
    }
    else if (_input.isReleased(BtnID::BTN_OK))
    {
      handleOkClick();
    }
    else if (_input.isReleased(BtnID::BTN_BACK))
    {
      clearCurrSelect();
    }

    IChessScene::update();
  }

  void SingleChessScene::onTriggered(uint16_t)
  {
  }
}  // namespace chess
