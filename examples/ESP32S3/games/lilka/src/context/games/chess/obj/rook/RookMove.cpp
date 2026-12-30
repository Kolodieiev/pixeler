#include "RookMove.h"

namespace chess
{
  static constexpr std::initializer_list<std::pair<int, int>> STRAIGHT_DIRECTIONS{
      {0, 1}, {0, -1}, {1, 0}, {-1, 0}};

  std::vector<Position> RookMove::calcMoves(uint8_t x_pos, uint8_t y_pos, const Board& board) const
  {
    return calcSlidingMoves(x_pos, y_pos, board, STRAIGHT_DIRECTIONS);
  }
}  // namespace chess
