#include "Ov7670.h"

#if CONFIG_IDF_TARGET_ESP32 || CONFIG_IDF_TARGET_ESP32S2 || CONFIG_IDF_TARGET_ESP32S3

namespace pixeler
{
  Ov7670::Ov7670() : DvpCamera(OV7670_PID)
  {
  }
}  // namespace pixeler

#endif
