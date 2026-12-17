#pragma once

#include "../IPiece.h"

namespace chess
{
  class KnightObj : public IPiece
  {
  public:
    /**
     * @brief Створює коня зі стратегією стрибків.
     *
     * @param id Ідентифікатор фігури.
     * @param[in,out] game_scene Шахова сцена.
     * @param[in,out] audio Програвач звукових ефектів.
     */
    explicit KnightObj(uint32_t id, IGameScene2D& game_scene, SfxPlayer& audio);
  };
}  // namespace chess
