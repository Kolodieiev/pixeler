#pragma once
//
#include "lib/game/DataStream.h"
//
#include "context/IContext.h"
#include "lib/game/2D/IGameScene2D.h"
#include "widget/menu/FixedMenu.h"
#include "widget/scrollbar/ScrollBar.h"

using namespace pixeler;

namespace sokoban
{
  class SokobanContext : public IContext
  {
  public:
    SokobanContext();
    virtual ~SokobanContext() override;

  protected:
    virtual bool loop() override;
    virtual void update() override;

  private:
    enum WidgetId : uint8_t
    {
      ID_LVL_LIST = 1,
      ID_SCROLL
    };

    void showLvlMenu();

  private:
    DataStream _stored_objs{1024};

    FixedMenu* _lvl_menu{nullptr};
    ScrollBar* _scrollbar{nullptr};
    IGameScene2D* _scene{nullptr};

    uint8_t _level_pos{0};

    bool _is_game_started{false};
  };
}  // namespace sokoban
