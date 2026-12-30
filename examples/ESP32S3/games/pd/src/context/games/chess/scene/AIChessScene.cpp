#include "AIChessScene.h"

#include <Arduino.h>

#include "../obj/IPiece.h"

namespace chess
{
  static constexpr bool ROTATE_EACH_TURN{false};
  static constexpr bool WHITE_SIDE{true};
  static constexpr uint8_t BOARD_SIDE{8};
  static constexpr uint8_t EASY_DEPTH{0};
  // shortcut: NORMAL аналізує одну відповідь суперника; для глибшої гри потрібен обмежений за часом пошук.
  static constexpr uint8_t NORMAL_DEPTH{1};

  AIChessScene::AIChessScene(DataStream& stored_objs, Difficulty difficulty)
      : IChessScene(stored_objs, ROTATE_EACH_TURN, WHITE_SIDE),
        _SEARCH_DEPTH{difficulty == NORMAL ? NORMAL_DEPTH : EASY_DEPTH}
  {
  }

  void AIChessScene::update()
  {
    if (_input.isPressed(BtnID::BTN_BACK))
    {
      _is_released = true;
      return;
    }

    if (!_board.isCheckmate() && !_board.isStalemate())
    {
      if (!_board.isWhiteTurn())
        moveComputer();
      else if (_input.isHolded(BtnID::BTN_UP))
        moveCursorUp();
      else if (_input.isHolded(BtnID::BTN_DOWN))
        moveCursorDown();
      else if (_input.isHolded(BtnID::BTN_RIGHT))
        moveCursorRight();
      else if (_input.isHolded(BtnID::BTN_LEFT))
        moveCursorLeft();
      else if (_input.isReleased(BtnID::BTN_OK))
        handleOkClick();
      else if (_input.isReleased(BtnID::BTN_BACK))
        clearCurrSelect();
    }

    IChessScene::update();
  }

  void AIChessScene::onTriggered(uint16_t)
  {
  }

  void AIChessScene::moveComputer()
  {
    Position best_from{};
    Position best_to{};
    int32_t best_score = INT32_MIN;
    uint32_t best_move_count = 0;

    for (uint8_t y = 0; y < BOARD_SIDE; ++y)
    {
      for (uint8_t x = 0; x < BOARD_SIDE; ++x)
      {
        const IPiece* piece = _board.getPieceAt(x, y);
        if (!piece || piece->isWhite())
          continue;

        const Position from = _board.convertToScreenPos(x, y);
        for (const Position& to : _board.getPossibleMoves(from.x, from.y))
        {
          const int32_t score = _board.__evaluateMove(from, to, _SEARCH_DEPTH);
          if (score < best_score)
            continue;

          if (score > best_score)
          {
            best_score = score;
            best_move_count = 0;
          }

          // Кожен із N рівноцінних ходів має шанс 1/N без збереження списку.
          ++best_move_count;
          if (random(best_move_count) == 0)
          {
            best_from = from;
            best_to = to;
          }
        }
      }
    }

    if (best_move_count)
      _board.movePiece(best_from.x, best_from.y, best_to.x, best_to.y);
  }
}  // namespace chess
