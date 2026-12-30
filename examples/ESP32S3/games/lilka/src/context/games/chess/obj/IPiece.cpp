#include "IPiece.h"

namespace chess
{
  static constexpr uint8_t VARIANT_BLACK{0};
  static constexpr uint8_t VARIANT_WHITE{1};
  static constexpr uint8_t PIECE_GEOMETRY_ID{0};

  IPiece::IPiece(uint32_t id, IGameScene2D& game_scene, SfxPlayer& audio, uint16_t type_id, IMoveStrategy* movement)
      : IGameObject2D(id, type_id, game_scene, audio), _movement{movement}
  {
    _sprite.has_img = true;
    setImgVariant(VARIANT_WHITE);
    setGeometryVariant(PIECE_GEOMETRY_ID);
  }

  IPiece::~IPiece()
  {
    delete _movement;
  }

  std::vector<Position> IPiece::getPossibleMoves(const Board& board) const
  {
    return _movement->calcMoves(_x_global, _y_global, board);
  }

  void IPiece::__update()
  {
  }

  void IPiece::serialize(DataStream&) const
  {
  }

  void IPiece::deserialize(DataStream&)
  {
  }

  size_t IPiece::getDataSize() const
  {
    return 0;
  }

  void IPiece::setIsWhite(bool is_white)
  {
    _is_white = is_white;
    setImgVariant(is_white ? VARIANT_WHITE : VARIANT_BLACK);
  }

  bool IPiece::isWhite() const
  {
    return _is_white;
  }

  void IPiece::destroy()
  {
    _is_alive = false;
  }

  void IPiece::setSpriteAngle(int16_t angle)
  {
    _sprite.angle = angle;
  }
}  // namespace chess
