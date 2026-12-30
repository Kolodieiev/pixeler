#include "Demo3DContext.h"

#if ENGINE3D_DEMO_ENABLED

#include "../../WidgetCreator.h"
#include "bus/I2S_Out_Bus.h"
#include "context/games/GameListContext.h"
#include "lib/game/3D/demo/DemoScene3D.h"

namespace demo3d_ctx
{
  Demo3DContext::Demo3DContext()
  {
    setCpuFrequency(FREQ_MAX);
    setLayout(WidgetCreator::getEmptyLayout());

    uint8_t ccpu_cmd_data[2]{CCPU_CMD_PIN_ON, CH_PIN_SPK_PWR};
    if (!_ccpu.sendCmd(ccpu_cmd_data, sizeof(ccpu_cmd_data), 2))
    {
      log_e("%s", MP3_SPEAKER_ON_ERROR);
      return;
    }

    if (!_i2s_out.isInited() && _i2s_out.init(16000ul))
      _i2s_out.enable();

    _scene = new pixeler::demo3d::DemoScene3D(_stored_objs);
  }

  Demo3DContext::~Demo3DContext()
  {
    delete _scene;
    _scene = nullptr;

    if (_i2s_out.isInited())
      _i2s_out.deinit();

    uint8_t ccpu_cmd_data[2]{CCPU_CMD_PIN_OFF, CH_PIN_SPK_PWR};
    if (!_ccpu.sendCmd(ccpu_cmd_data, sizeof(ccpu_cmd_data), 2))
      log_e("%s", MP3_SPEAKER_OFF_ERROR);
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

#endif  // ENGINE3D_DEMO_ENABLED
