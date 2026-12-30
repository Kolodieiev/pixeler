#include "SceneUI.h"

#include "../../../resources/colors.h"
#include "../res/board_img.h"

static constexpr char STR_WAITING[] = "Очікування суперника";
static constexpr char STR_WHITE_TURN[] = "Б";
static constexpr char STR_BLACK_TURN[] = "Ч";
static constexpr char STR_BLACK_WIN[] = "Чорні перемогли!";
static constexpr char STR_WHITE_WIN[] = "Білі перемогли!";
static constexpr char STR_STALEMATE[] = "Нічия!";
static constexpr uint16_t ID_MESSAGE{1};

namespace chess
{
  using namespace pixeler;

  SceneUI::SceneUI(const Board& board)
      : _BOARD{board}, _message_label{ID_MESSAGE}
  {
    _message_label.setTextColor(THEME_TEXT);
    _message_label.setAlign(IWidget::ALIGN_CENTER);
    _message_label.setGravity(IWidget::GRAVITY_CENTER);
    _message_label.setFont(font_10x20);
    _message_label.setBackColor(THEME_CHESS_BOARD_BACK);
    _message_label.setPos(0, (UI_HEIGHT - _message_label.getHeight()) / 2);
  }

  void SceneUI::setWaitingForOpponent(bool waiting)
  {
    _waiting = waiting;
  }

  void SceneUI::onDraw()
  {
    const char* message;
    if (_waiting)
      message = STR_WAITING;
    else if (_BOARD.isCheckmate())
      message = _BOARD.isWhiteTurn() ? STR_BLACK_WIN : STR_WHITE_WIN;
    else if (_BOARD.isStalemate())
      message = STR_STALEMATE;
    else
      message = _BOARD.isWhiteTurn() ? STR_WHITE_TURN : STR_BLACK_TURN;

    if (message != _last_message)
    {
      const bool turn = message == STR_WHITE_TURN || message == STR_BLACK_TURN;
      _message_label.setWidth(turn ? (UI_WIDTH - SPRITE_CHESS_BOARD_SZ) / 2 : UI_WIDTH);
      _message_label.setTextColor(message == STR_BLACK_TURN || message == STR_BLACK_WIN ? THEME_CHESS_BLACK_TEXT : THEME_CHESS_WHITE_TEXT);
      _message_label.setText(message);
      _last_message = message;
    }

    _message_label.drawForced();
  }
}  // namespace chess
