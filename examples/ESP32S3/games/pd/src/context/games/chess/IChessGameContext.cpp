#include "IChessGameContext.h"

namespace chess
{
  static constexpr size_t SCENE_DATA_SIZE{10};

  IChessGameContext::IChessGameContext() : _stored_objs{SCENE_DATA_SIZE}
  {
    setCpuFrequency(FREQ_MAX);
  }
}  // namespace chess
