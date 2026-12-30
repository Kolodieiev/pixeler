#include "KnightMove.h"

#include "../IPiece.h"

namespace chess
{
  static constexpr int32_t BOARD_SIDE{8};
  static constexpr int8_t JUMPS[][2]{
      {1, 2}, {1, -2}, {-1, 2}, {-1, -2}, {2, 1}, {2, -1}, {-2, 1}, {-2, -1}};

  std::vector<Position> KnightMove::calcMoves(uint8_t x_pos, uint8_t y_pos, const Board& board) const
  {
    std::vector<Position> moves;

    const Position grid_pos = board.convertToGridPos(x_pos, y_pos);
    const IPiece* self = board.getPieceAt(grid_pos.x, grid_pos.y);
    if (!self)
      return moves;

    const bool is_white = self->isWhite();

    for (const auto& [dx, dy] : JUMPS)
    {
      const int32_t x = grid_pos.x + dx;
      const int32_t y = grid_pos.y + dy;
      if (x < 0 || x >= BOARD_SIDE || y < 0 || y >= BOARD_SIDE)
        continue;

      const IPiece* target = board.getPieceAt(x, y);
      if (!target || target->isWhite() != is_white)
        moves.push_back({static_cast<uint16_t>(x), static_cast<uint16_t>(y)});
    }

    return moves;
  }
}  // namespace chess
