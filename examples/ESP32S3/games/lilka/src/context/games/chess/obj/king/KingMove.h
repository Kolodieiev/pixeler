#pragma once

#include "../IMoveStrategy.h"

namespace chess
{
  class KingMove : public IMoveStrategy
  {
  public:
    /**
     * @brief Збирає ходи короля та варіанти рокіровки до перевірки шаху дошкою.
     *
     * @param x_pos Горизонтальна координата спрайта в пікселях.
     * @param y_pos Вертикальна координата спрайта в пікселях.
     * @param board Поточна позиція на дошці.
     * @return Клітинки призначення в координатах сітки.
     */
    std::vector<Position> calcMoves(uint8_t x_pos, uint8_t y_pos, const Board& board) const override;
  };
}  // namespace chess
