#pragma once

#include "lib/game/3D/config.hpp"

#if ENGINE3D_DEMO_ENABLED

#include "context/IContext.h"
#include "lib/game/3D/IGameScene3D.h"
#include "lib/game/DataStream.h"

namespace demo3d_ctx
{
  /**
   * @brief Контекст-обгортка для запуску демонстраційної 3D-сцени зі списку ігор.
   */
  class Demo3DContext : public pixeler::IContext
  {
  public:
    Demo3DContext();
    ~Demo3DContext() override;

  protected:
    bool loop() override;
    void update() override;

  private:
    pixeler::DataStream _stored_objs{64};
    pixeler::IGameScene3D* _scene{nullptr};
  };
}  // namespace demo3d_ctx

#endif  // ENGINE3D_DEMO_ENABLED
