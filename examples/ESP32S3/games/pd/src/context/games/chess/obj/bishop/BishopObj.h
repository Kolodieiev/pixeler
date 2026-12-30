#pragma once

#include "../IPiece.h"

namespace chess
{
  class BishopObj : public IPiece
  {
  public:
    /**
     * @brief Створює слона зі стратегією руху по діагоналях.
     *
     * @param id Ідентифікатор фігури.
     * @param[in,out] game_scene Шахова сцена.
     * @param[in,out] audio Програвач звукових ефектів.
     */
    explicit BishopObj(uint32_t id, IGameScene2D& game_scene, SfxPlayer& audio);
  };
}  // namespace chess
