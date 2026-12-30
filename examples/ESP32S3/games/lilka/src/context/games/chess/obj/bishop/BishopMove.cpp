#include "BishopMove.h"

namespace chess
{
  static constexpr std::initializer_list<std::pair<int, int>> DIAGONALS{
      {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};

  std::vector<Position> BishopMove::calcMoves(uint8_t x_pos, uint8_t y_pos, const Board& board) const
  {
    return calcSlidingMoves(x_pos, y_pos, board, DIAGONALS);
  }
}  // namespace chess
