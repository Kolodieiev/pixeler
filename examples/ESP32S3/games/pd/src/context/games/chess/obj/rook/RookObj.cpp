#include "RookObj.h"

#include "../TypeID.h"
#include "RookMove.h"

namespace chess
{
  RookObj::RookObj(uint32_t id, IGameScene2D& game_scene, SfxPlayer& audio)
      : IPiece(id, game_scene, audio, TYPE_ROOK, new RookMove())
  {
  }
}  // namespace chess
