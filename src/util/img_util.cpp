#include "img_util.h"

#include <algorithm>
#include <cmath>

#include "driver/graphics/Arduino_GFX/Arduino_GFX.h"

namespace pixeler
{
  static uint16_t* allocateImage(uint16_t width, uint16_t height)
  {
    const uint32_t pixels = static_cast<uint32_t>(width) * height;
    if (!pixels || pixels > SIZE_MAX / sizeof(uint16_t) || !psramInit())
      return nullptr;

    return static_cast<uint16_t*>(ps_malloc(pixels * sizeof(uint16_t)));
  }

  static uint16_t* scaleImage(const uint16_t* src,
                              uint16_t src_w,
                              uint16_t src_h,
                              uint16_t dst_w,
                              uint16_t dst_h,
                              bool circle)
  {
    if (!src || !src_w || !src_h || static_cast<uint32_t>(src_w) * src_h > SIZE_MAX / sizeof(uint16_t))
      return nullptr;

    uint16_t* dst = allocateImage(dst_w, dst_h);
    if (!dst)
      return nullptr;

    const uint32_t side = std::min(src_w, src_h);
    const uint32_t crop_w = circle ? side : src_w;
    const uint32_t crop_h = circle ? side : src_h;

    // Враховуємо центри пікселів і півпіксельний зсув при непарній різниці сторін.
    const uint32_t start_x = ((src_w - crop_w) * dst_w + crop_w) / 2;
    const uint32_t start_y = ((src_h - crop_h) * dst_h + crop_h) / 2;

    for (uint32_t y = 0; y < dst_h; ++y)
    {
      const uint16_t* src_row = src + ((start_y + y * crop_h) / dst_h) * src_w;
      uint16_t* dst_row = dst + y * dst_w;
      uint32_t inset = 0;
      if (circle)
      {
        // Подвоєні координати дають симетричну маску для парного діаметра.
        const uint32_t dy = abs(static_cast<int32_t>(2 * y + 1) - dst_h);
        const uint32_t span_sq = static_cast<uint32_t>(dst_w) * dst_w - dy * dy;
        uint32_t dx = dst_w - 1;
        while (dx * dx > span_sq)
        {
          dst_row[inset] = COLOR_TRANSPARENT;
          dst_row[dst_w - 1 - inset] = COLOR_TRANSPARENT;
          ++inset;
          dx -= 2;
        }
      }

      for (uint32_t x = inset; x < dst_w - inset; ++x)
        dst_row[x] = src_row[(start_x + x * crop_w) / dst_w];
    }

    return dst;
  }

  uint16_t* resizeImage(const uint16_t* src,
                        uint16_t src_w,
                        uint16_t src_h,
                        uint16_t dst_w,
                        uint16_t dst_h)
  {
    return scaleImage(src, src_w, src_h, dst_w, dst_h, false);
  }

  uint16_t* cropImageToCircle(const uint16_t* src, uint16_t src_w, uint16_t src_h, uint16_t radius)
  {
    if (radius > UINT16_MAX / 2)
      return nullptr;

    const uint16_t diameter = radius * 2;
    return scaleImage(src, src_w, src_h, diameter, diameter, true);
  }

  uint16_t* zoomImage(const uint16_t* src,
                      uint16_t src_w,
                      uint16_t src_h,
                      uint16_t center_x,
                      uint16_t center_y,
                      uint16_t dst_w,
                      uint16_t dst_h,
                      float zoom)
  {
    if (!src || center_x >= src_w || center_y >= src_h || !std::isfinite(zoom) || zoom < 1.0f ||
        static_cast<uint32_t>(src_w) * src_h > SIZE_MAX / sizeof(uint16_t))
      return nullptr;

    uint16_t* dst = allocateImage(dst_w, dst_h);
    if (!dst)
      return nullptr;

    const float step = 1.0f / zoom;
    for (int32_t y = 0; y < dst_h; ++y)
    {
      uint16_t* dst_row = dst + static_cast<uint32_t>(y) * dst_w;
      const float src_y = center_y + 0.5f + (y - dst_h / 2) * step;
      if (src_y < 0.0f || src_y >= src_h)
      {
        std::fill_n(dst_row, dst_w, COLOR_TRANSPARENT);
        continue;
      }

      const uint16_t* src_row = src + static_cast<uint32_t>(src_y) * src_w;
      for (int32_t x = 0; x < dst_w; ++x)
      {
        const float src_x = center_x + 0.5f + (x - dst_w / 2) * step;
        dst_row[x] = src_x >= 0.0f && src_x < src_w ? src_row[static_cast<uint32_t>(src_x)] : COLOR_TRANSPARENT;
      }
    }

    return dst;
  }
}  // namespace pixeler
