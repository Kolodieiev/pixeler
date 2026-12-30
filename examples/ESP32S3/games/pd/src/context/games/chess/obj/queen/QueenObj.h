#pragma once

#include "../IPiece.h"

namespace chess
{
  class QueenObj : public IPiece
  {
  public:
    /**
     * @brief Створює ферзя зі стратегією руху по прямих і діагоналях.
     *
     * @param id Ідентифікатор фігури.
     * @param[in,out] game_scene Шахова сцена.
     * @param[in,out] audio Програвач звукових ефектів.
     */
    explicit QueenObj(uint32_t id, IGameScene2D& game_scene, SfxPlayer& audio);
  };
}  // namespace chess
