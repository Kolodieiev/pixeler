#include "Ov2640.h"

#if CONFIG_IDF_TARGET_ESP32 || CONFIG_IDF_TARGET_ESP32S2 || CONFIG_IDF_TARGET_ESP32S3

namespace pixeler
{
  Ov2640::Ov2640() : DvpCamera(OV2640_PID)
  {
  }
}  // namespace pixeler

#endif
