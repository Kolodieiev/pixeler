#pragma once

#include "../IPiece.h"

namespace chess
{
  class PawnObj : public IPiece
  {
  public:
    /**
     * @brief Створює пішака з можливістю перетворення на ферзя.
     *
     * @param id Ідентифікатор фігури.
     * @param[in,out] game_scene Шахова сцена.
     * @param[in,out] audio Програвач звукових ефектів.
     */
    explicit PawnObj(uint32_t id, IGameScene2D& game_scene, SfxPlayer& audio);

    /** @brief Замінює стратегію руху та зображення пішака на ферзя його кольору. */
    void turnIntoQueen();

    /**
     * @brief Відновлює пішака після аналізу перетворення.
     */
    void restorePawn();

    /**
     * @brief Перевіряє стан перетворення пішака.
     *
     * @return true для ферзя, false для пішака.
     */
    bool isQueen() const;

  private:
    bool _is_queen{false};
  };
}  // namespace chess

