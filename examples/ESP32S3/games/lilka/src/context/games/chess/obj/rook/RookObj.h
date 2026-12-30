#pragma once

#include "../ICastlable.h"
#include "../IPiece.h"

namespace chess
{
  class RookObj : public IPiece, public ICastlable
  {
  public:
    /**
     * @brief Створює туру з початковим правом на рокіровку.
     *
     * @param id Ідентифікатор фігури.
     * @param[in,out] game_scene Шахова сцена.
     * @param[in,out] audio Програвач звукових ефектів.
     */
    explicit RookObj(uint32_t id, IGameScene2D& game_scene, SfxPlayer& audio);
  };
}  // namespace chess
