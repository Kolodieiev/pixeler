#pragma once

#include "../DvpCamera.h"

#if CONFIG_IDF_TARGET_ESP32 || CONFIG_IDF_TARGET_ESP32S2 || CONFIG_IDF_TARGET_ESP32S3

namespace pixeler
{
  class Ov2640 : public DvpCamera
  {
  public:
    /**
     * @brief Створює камеру OV2640.
     */
    Ov2640();
  };
}  // namespace pixeler

#endif
