#include "Sc2336.h"

#if CONFIG_IDF_TARGET_ESP32P4 && CONFIG_ESP_VIDEO_ENABLE_MIPI_CSI_VIDEO_DEVICE

static constexpr uint16_t SC2336_SENSOR_ID{0xcb3a};

namespace pixeler
{
  Sc2336::Sc2336() : CsiCamera(SC2336_SENSOR_ID)
  {
  }
}

#endif
