#pragma once

#include "../DvpCamera.h"

#if CONFIG_IDF_TARGET_ESP32 || CONFIG_IDF_TARGET_ESP32S2 || CONFIG_IDF_TARGET_ESP32S3

namespace pixeler
{
  class Ov7670 : public DvpCamera
  {
  public:
    /**
     * @brief Створює камеру OV7670 без зовнішнього FIFO.
     */
    Ov7670();
  };
}  // namespace pixeler

#endif
