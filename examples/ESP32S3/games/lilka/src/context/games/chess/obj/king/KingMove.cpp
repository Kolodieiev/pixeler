#include "KingMove.h"

#include "../IPiece.h"

namespace chess
{
  static constexpr int32_t BOARD_SIDE{8};
  static constexpr uint16_t KING_COLUMN{3};
  static constexpr uint16_t LAST_INDEX{BOARD_SIDE - 1};
  static constexpr int8_t STEPS[][2]{
      {0, 1}, {0, -1}, {1, 0}, {-1, 0}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};

  std::vector<Position> KingMove::calcMoves(uint8_t x_pos, uint8_t y_pos, const Board& board) const
  {
    std::vector<Position> moves;

    const Position grid_pos = board.convertToGridPos(x_pos, y_pos);
    const IPiece* self = board.getPieceAt(grid_pos.x, grid_pos.y);

    if (!self)
      return moves;

    const bool is_white = self->isWhite();

    for (const auto& [dx, dy] : STEPS)
    {
      const int32_t x = grid_pos.x + dx;
      const int32_t y = grid_pos.y + dy;
      if (x < 0 || x >= BOARD_SIDE || y < 0 || y >= BOARD_SIDE)
        continue;

      const IPiece* target = board.getPieceAt(x, y);
      if (!target || target->isWhite() != is_white)
        moves.push_back({static_cast<uint16_t>(x), static_cast<uint16_t>(y)});
    }

    const uint16_t start_row = is_white ? LAST_INDEX : 0;
    if (grid_pos.x != KING_COLUMN || grid_pos.y != start_row)
      return moves;

    const IPiece* rook_short = board.getPieceAt(0, start_row);
    if (rook_short && rook_short->getTypeID() == TYPE_ROOK && rook_short->isWhite() == is_white &&
        !board.getPieceAt(1, start_row) && !board.getPieceAt(2, start_row))
      moves.push_back({1, start_row});

    const IPiece* rook_long = board.getPieceAt(LAST_INDEX, start_row);
    if (rook_long && rook_long->getTypeID() == TYPE_ROOK && rook_long->isWhite() == is_white &&
        !board.getPieceAt(6, start_row) && !board.getPieceAt(5, start_row) && !board.getPieceAt(4, start_row))
      moves.push_back({5, start_row});

    return moves;
  }
}  // namespace chess
