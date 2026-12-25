#include "Demo3DContext.h"

#include "../../WidgetCreator.h"
#include "context/games/GameListContext.h"
#include "game/3D/demo/DemoScene3D.h"

namespace demo3d_ctx
{
  Demo3DContext::Demo3DContext()
  {
    setCpuFrequency(FREQ_MAX);
    setLayout(WidgetCreator::getEmptyLayout());
    _scene = new pixeler::demo3d::DemoScene3D(_stored_objs);
  }

  Demo3DContext::~Demo3DContext()
  {
    delete _scene;
  }

  bool Demo3DContext::loop()
  {
    return true;
  }

  void Demo3DContext::update()
  {
    if (!_scene || _scene->isFinished())
    {
      openContext(new GameListContext());
      return;
    }

    _scene->update();
  }
}  // namespace demo3d_ctx
