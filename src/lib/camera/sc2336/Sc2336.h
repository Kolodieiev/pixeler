#pragma once

#include "../CsiCamera.h"

#if CONFIG_IDF_TARGET_ESP32P4 && CONFIG_ESP_VIDEO_ENABLE_MIPI_CSI_VIDEO_DEVICE

namespace pixeler
{
  class Sc2336 : public CsiCamera
  {
  public:
    /**
     * @brief Створює камеру SC2336.
     */
    Sc2336();
  };
}

#endif
