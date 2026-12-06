#pragma once

#include "../CsiCamera.h"

#if CONFIG_IDF_TARGET_ESP32P4 && CONFIG_ESP_VIDEO_ENABLE_MIPI_CSI_VIDEO_DEVICE

namespace pixeler
{
  class Ov5647 : public CsiCamera
  {
  public:
    /**
     * @brief Створює камеру OV5647.
     */
    Ov5647();
  };
}  // namespace pixeler

#endif
