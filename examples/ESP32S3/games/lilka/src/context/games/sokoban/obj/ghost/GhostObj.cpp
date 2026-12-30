#include "GhostObj.h"

#include "../TypeID.h"
#include "lib/game/2D/IGameScene2D.h"

namespace sokoban
{
  GhostObj::GhostObj(uint32_t id, IGameScene2D& game_scene, SfxPlayer& audio) : IGameObject2D(id, TYPE_NONE, game_scene, audio)
  {
    
  }

  void GhostObj::__update()
  {
  }

  void GhostObj::serialize(DataStream& ds) const
  {
  }

  void GhostObj::deserialize(DataStream& ds)
  {
  }

  size_t GhostObj::getDataSize() const
  {
    return 0;
  }

  void GhostObj::move(MovingDirection direction)
  {
    if (direction == DIRECTION_NONE)
      return;

    if (direction == DIRECTION_UP)
    {
      // Даний об'єкт завжди може проходити по будь-якій плитці мапи, так як він не має твердого тіла.
      // Результат буде false тільки у випадку, якщо об'єкт спробує вийти за межі ігрового рівня.
      if (_scene.canPass(*this, _x_global, _y_global - PIX_PER_STEP))
        _y_global -= PIX_PER_STEP;
    }
    else if (direction == DIRECTION_DOWN)
    {
      if (_scene.canPass(*this, _x_global, _y_global + PIX_PER_STEP))
        _y_global += PIX_PER_STEP;
    }
    else if (direction == DIRECTION_LEFT)
    {
      if (_scene.canPass(*this, _x_global - PIX_PER_STEP, _y_global))
        _x_global -= PIX_PER_STEP;
    }
    else if (direction == DIRECTION_RIGHT)
    {
      if (_scene.canPass(*this, _x_global + PIX_PER_STEP, _y_global))
        _x_global += PIX_PER_STEP;
    }
  }
}  // namespace sokoban
