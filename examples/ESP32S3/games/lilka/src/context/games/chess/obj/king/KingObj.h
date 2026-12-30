#pragma once

#include "../ICastlable.h"
#include "../IPiece.h"

namespace chess
{
  class KingObj : public IPiece, public ICastlable
  {
  public:
    /**
     * @brief Створює короля з початковим правом на рокіровку.
     *
     * @param id Ідентифікатор фігури.
     * @param[in,out] game_scene Шахова сцена.
     * @param[in,out] audio Програвач звукових ефектів.
     */
    explicit KingObj(uint32_t id, IGameScene2D& game_scene, SfxPlayer& audio);
  };
}  // namespace chess
