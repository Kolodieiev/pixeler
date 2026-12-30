#pragma once

#include <initializer_list>
#include <utility>
#include <vector>

#include "Board.h"

namespace chess
{
  class IMoveStrategy
  {
  public:
    /** @brief Створює стратегію руху шахової фігури. */
    IMoveStrategy() = default;

    /** @brief Звільняє стратегію через базовий вказівник. */
    virtual ~IMoveStrategy() = default;

    /**
     * @brief Обчислює ходи за правилами конкретної фігури.
     *
     * @param x_pos Горизонтальна координата спрайта в пікселях.
     * @param y_pos Вертикальна координата спрайта в пікселях.
     * @param board Поточна позиція на дошці.
     * @return Клітинки призначення в координатах сітки.
     */
    virtual std::vector<Position> calcMoves(uint8_t x_pos, uint8_t y_pos, const Board& board) const = 0;

    IMoveStrategy(const IMoveStrategy&) = delete;
    IMoveStrategy& operator=(const IMoveStrategy&) = delete;
    IMoveStrategy& operator=(IMoveStrategy&& other) = delete;

  protected:
    /**
     * @brief Збирає ходи вздовж заданих напрямків до першої перешкоди.
     *
     * @param x_pos Горизонтальна координата спрайта в пікселях.
     * @param y_pos Вертикальна координата спрайта в пікселях.
     * @param board Поточна позиція на дошці.
     * @param directions Пари приростів стовпця та рядка за один крок.
     * @return Доступні клітинки сітки, включно з можливими взяттями.
     */
    std::vector<Position> calcSlidingMoves(uint8_t x_pos,
                                           uint8_t y_pos,
                                           const Board& board,
                                           std::initializer_list<std::pair<int, int>> directions) const;
  };
}  // namespace chess
