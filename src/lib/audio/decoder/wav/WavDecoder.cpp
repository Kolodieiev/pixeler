#include "WavDecoder.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace pixeler
{
  static constexpr uint8_t GUID_SUFFIX[] = {0, 0, 0x10, 0, 0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71};

  static uint16_t little16(const uint8_t* data)
  {
    return data[0] | (static_cast<uint16_t>(data[1]) << 8);
  }

  static uint32_t little32(const uint8_t* data)
  {
    return little16(data) | (static_cast<uint32_t>(little16(data + 2)) << 16);
  }

  bool WavDecoder::parse(const uint8_t* data, uint32_t size, WavInfo& info)
  {
    info = {};
    if (size < 12 || memcmp(data, "RIFF", 4) || memcmp(data + 8, "WAVE", 4))
      return false;

    const uint32_t riff_size = little32(data + 4);
    if (riff_size < 4 || riff_size > size - 8)
      return false;

    const uint32_t end = riff_size + 8;
    bool have_format = false;
    bool have_data = false;
    for (uint32_t pos = 12; pos <= end && end - pos >= 8;)
    {
      const uint32_t length = little32(data + pos + 4);
      pos += 8;
      if (length > end - pos || ((length & 1u) && length == end - pos))
        return false;

      if (!memcmp(data + pos - 8, "fmt ", 4) && !have_format)
      {
        if (length < 16)
          return false;

        info.format = little16(data + pos);
        info.channels = little16(data + pos + 2);
        info.sample_rate = little32(data + pos + 4);
        info.block_align = little16(data + pos + 12);
        info.bits = little16(data + pos + 14);
        if (info.format == 0xfffe)
        {
          if (length < 40 || little16(data + pos + 16) < 22 ||
              memcmp(data + pos + 28, GUID_SUFFIX, sizeof(GUID_SUFFIX)))
            return false;

          const uint32_t subformat = little32(data + pos + 24);
          if (subformat > UINT16_MAX)
            return false;
          info.format = subformat;
        }
        have_format = true;
      }
      else if (!memcmp(data + pos - 8, "data", 4) && !have_data)
      {
        info.data_offset = pos;
        info.data_size = length;
        have_data = true;
      }
      pos += length + (length & 1u);
    }

    return have_format && have_data && info.data_size && (info.channels == 1 || info.channels == 2) &&
           info.sample_rate >= 8000 && info.sample_rate <= 192000 &&
           ((info.format == 1 && (info.bits == 8 || info.bits == 16 || info.bits == 24 || info.bits == 32)) ||
            (info.format == 3 && info.bits == 32)) &&
           info.block_align == info.channels * (info.bits / 8) && info.data_size % info.block_align == 0;
  }

  float WavDecoder::sample(const uint8_t* data, uint16_t format, uint16_t bits)
  {
    if (format == 3)
    {
      const uint32_t raw = little32(data);
      float value;
      memcpy(&value, &raw, sizeof(value));
      return std::isfinite(value) ? std::clamp(value, -1.0f, 1.0f) : 0.0f;
    }
    if (bits == 8)
      return (static_cast<int32_t>(data[0]) - 128) * (1.0f / 128.0f);
    if (bits == 16)
      return static_cast<int16_t>(little16(data)) * (1.0f / 32768.0f);
    if (bits == 24)
    {
      const uint32_t raw = little16(data) | (static_cast<uint32_t>(data[2]) << 16);
      const int32_t value = raw & 0x800000u ? static_cast<int32_t>(raw) - 0x1000000 : static_cast<int32_t>(raw);
      return value * (1.0f / 8388608.0f);
    }
    return static_cast<int32_t>(little32(data)) * (1.0f / 2147483648.0f);
  }
}
