#include "Ov5647.h"

#if CONFIG_IDF_TARGET_ESP32P4 && CONFIG_ESP_VIDEO_ENABLE_MIPI_CSI_VIDEO_DEVICE

static constexpr uint16_t OV5647_SENSOR_ID{0x5647};

namespace pixeler
{
  Ov5647::Ov5647() : CsiCamera(OV5647_SENSOR_ID)
  {
  }
}  // namespace pixeler

#endif
