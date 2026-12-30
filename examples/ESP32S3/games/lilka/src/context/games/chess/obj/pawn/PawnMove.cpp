#include "PawnMove.h"

#include "../IPiece.h"

namespace chess
{
  static constexpr int32_t BOARD_SIDE{8};
  static constexpr uint16_t WHITE_START_ROW{6};
  static constexpr uint16_t BLACK_START_ROW{1};
  static constexpr uint16_t WHITE_PASSANT_ROW{3};
  static constexpr uint16_t BLACK_PASSANT_ROW{4};
  static constexpr int32_t CAPTURE_OFFSETS[]{-1, 1};

  std::vector<Position> PawnMove::calcMoves(uint8_t x_pos, uint8_t y_pos, const Board& board) const
  {
    std::vector<Position> moves;
    const Position pos = board.convertToGridPos(x_pos, y_pos);
    const IPiece* piece = board.getPieceAt(pos.x, pos.y);
    if (!piece)
      return moves;

    const bool is_white = piece->isWhite();
    const int32_t direction = is_white ? -1 : 1;
    const int32_t next_row = pos.y + direction;
    if (next_row < 0 || next_row >= BOARD_SIDE)
      return moves;

    const uint16_t row = static_cast<uint16_t>(next_row);
    if (!board.getPieceAt(pos.x, row))
    {
      moves.push_back({pos.x, row});
      const uint16_t start_row = is_white ? WHITE_START_ROW : BLACK_START_ROW;
      if (pos.y == start_row && !board.getPieceAt(pos.x, next_row + direction))
        moves.push_back({pos.x, static_cast<uint16_t>(next_row + direction)});
    }

    for (const int32_t dx : CAPTURE_OFFSETS)
    {
      const int32_t x = pos.x + dx;
      if (x < 0 || x >= BOARD_SIDE)
        continue;

      const IPiece* target = board.getPieceAt(x, row);
      if (target && target->isWhite() != is_white)
        moves.push_back({static_cast<uint16_t>(x), row});
    }

    const uint16_t passant_row = is_white ? WHITE_PASSANT_ROW : BLACK_PASSANT_ROW;
    if (pos.y != passant_row)
      return moves;

    const Board::LastMove& last = board.getLastMove();
    const uint16_t enemy_start = is_white ? BLACK_START_ROW : WHITE_START_ROW;
    if (last.piece_type == TYPE_PAWN && last.from_y == enemy_start && last.to_y == pos.y &&
        last.from_x == last.to_x && abs(last.to_x - pos.x) == 1)
      moves.push_back({last.to_x, row});

    return moves;
  }
}  // namespace chess
