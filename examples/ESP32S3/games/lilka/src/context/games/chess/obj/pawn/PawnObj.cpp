#include "PawnObj.h"

#include "../TypeID.h"
#include "../queen/QueenMove.h"
#include "PawnMove.h"

namespace chess
{
  static constexpr uint8_t VARIANT_QUEEN_BLACK{2};
  static constexpr uint8_t VARIANT_QUEEN_WHITE{3};

  PawnObj::PawnObj(uint32_t id, IGameScene2D& game_scene, SfxPlayer& audio)
      : IPiece(id, game_scene, audio, TYPE_PAWN, new PawnMove())
  {
  }

  void PawnObj::turnIntoQueen()
  {
    QueenMove* movement = new QueenMove();
    delete _movement;
    _movement = movement;
    _is_queen = true;
    setImgVariant(isWhite() ? VARIANT_QUEEN_WHITE : VARIANT_QUEEN_BLACK);
  }

  bool PawnObj::isQueen() const
  {
    return _is_queen;
  }

  void PawnObj::restorePawn()
  {
    PawnMove* movement = new PawnMove();
    delete _movement;
    _movement = movement;
    _is_queen = false;
    setIsWhite(isWhite());
  }
}  // namespace chess
