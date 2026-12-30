#include "LocalChessContext.h"

#include "ChessContext.h"
#include "scene/SingleChessScene.h"

namespace chess
{
  static constexpr uint8_t SINGLE_PLAYER_COUNT{1};

  LocalChessContext::LocalChessContext(uint8_t player_count, AIChessScene::Difficulty difficulty)
  {
    if (player_count == SINGLE_PLAYER_COUNT)
      _scene = new AIChessScene(_stored_objs, difficulty);
    else
      _scene = new SingleChessScene(_stored_objs);
  }

  LocalChessContext::~LocalChessContext()
  {
    delete _scene;
  }

  bool LocalChessContext::loop()
  {
    return true;
  }

  void LocalChessContext::update()
  {
    if (!_scene->isReleased())
    {
      _scene->update();
      return;
    }

    delete _scene;
    _scene = nullptr;
    openContext(new ChessContext());
  }
}  // namespace chess
