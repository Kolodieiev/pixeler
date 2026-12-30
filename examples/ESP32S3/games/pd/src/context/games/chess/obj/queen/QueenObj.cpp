#include "QueenObj.h"

#include "../TypeID.h"
#include "QueenMove.h"

namespace chess
{
  QueenObj::QueenObj(uint32_t id, IGameScene2D& game_scene, SfxPlayer& audio)
      : IPiece(id, game_scene, audio, TYPE_QUEEN, new QueenMove())
  {
  }
}  // namespace chess
