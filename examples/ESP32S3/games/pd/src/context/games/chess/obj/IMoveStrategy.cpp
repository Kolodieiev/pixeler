#include "IMoveStrategy.h"

#include "IPiece.h"

namespace chess
{
  static constexpr int32_t BOARD_SIDE{8};

  std::vector<Position> IMoveStrategy::calcSlidingMoves(uint8_t x_pos,
                                                       uint8_t y_pos,
                                                       const Board& board,
                                                       std::initializer_list<std::pair<int, int>> directions) const
  {
    std::vector<Position> moves;
    const Position origin = board.convertToGridPos(x_pos, y_pos);
    const IPiece* piece = board.getPieceAt(origin.x, origin.y);
    if (!piece)
      return moves;

    const bool is_white = piece->isWhite();
    for (const auto& [dx, dy] : directions)
    {
      int32_t x = origin.x;
      int32_t y = origin.y;
      for (int32_t step = 1; step < BOARD_SIDE; ++step)
      {
        x += dx;
        y += dy;
        if (x < 0 || x >= BOARD_SIDE || y < 0 || y >= BOARD_SIDE)
          break;

        const IPiece* target = board.getPieceAt(x, y);
        if (!target || target->isWhite() != is_white)
          moves.push_back({static_cast<uint16_t>(x), static_cast<uint16_t>(y)});

        if (target)
          break;
      }
    }

    return moves;
  }
}  // namespace chess
