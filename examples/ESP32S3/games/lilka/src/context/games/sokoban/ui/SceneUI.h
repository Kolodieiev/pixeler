#pragma once

#include "lib/game/2D/IGameObject2D.h"
#include "lib/game/ui/IGameUI.h"

using namespace pixeler;

namespace sokoban
{
  class SceneUI : public IGameUI
  {
  public:
    SceneUI() {}
    virtual ~SceneUI() override {}
    virtual void onDraw() override;

  private:
  };
}  // namespace sokoban
