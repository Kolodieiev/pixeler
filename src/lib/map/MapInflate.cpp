#include "MapInflate.h"

#if defined(CONFIG_IDF_TARGET_ESP32S3) || defined(CONFIG_IDF_TARGET_ESP32P4)

#include <Arduino.h>
#include <limits.h>
#include <stdlib.h>

#include "lib/zlib/zlib.h"

static constexpr uInt OUTPUT_CHUNK_SIZE = 64u * 1024u;
static constexpr unsigned long YIELD_INTERVAL = 25UL;

namespace pixeler
{
  void* MapInflate::allocate(void* opaque, unsigned int count, unsigned int size)
  {
    (void)opaque;
    if (size != 0 && count > SIZE_MAX / size)
      return nullptr;
    return ps_malloc(static_cast<size_t>(count) * size);
  }

  void MapInflate::release(void* opaque, void* address)
  {
    (void)opaque;
    free(address);
  }

  MapInflate::Result MapInflate::decompress(const uint8_t* input, size_t input_size, size_t max_output_size, uint8_t*& output, size_t& output_size)
  {
    output = nullptr;
    output_size = 0;
    if (!input || input_size < 18 || input_size > UINT_MAX)
      return Result::INVALID_DATA;

    const size_t trailer = input_size - 4;
    const uint32_t decoded_size = static_cast<uint32_t>(input[trailer]) |
                                  (static_cast<uint32_t>(input[trailer + 1]) << 8) |
                                  (static_cast<uint32_t>(input[trailer + 2]) << 16) |
                                  (static_cast<uint32_t>(input[trailer + 3]) << 24);
    if (decoded_size > max_output_size || decoded_size == UINT_MAX)
      return Result::TOO_LARGE;
    if (!psramInit())
      return Result::NO_MEMORY;

    uint8_t* buffer = static_cast<uint8_t*>(ps_malloc(static_cast<size_t>(decoded_size) + 1));
    if (!buffer)
      return Result::NO_MEMORY;

    z_stream stream{};
    stream.zalloc = allocate;
    stream.zfree = release;
    stream.next_in = const_cast<Bytef*>(input);
    stream.avail_in = static_cast<uInt>(input_size);
    stream.next_out = buffer;
    stream.avail_out = 0;

    int status = inflateInit2(&stream, 15 + 16);
    if (status != Z_OK)
    {
      free(buffer);
      return status == Z_MEM_ERROR ? Result::NO_MEMORY : Result::INVALID_DATA;
    }
    unsigned long last_yield = millis();
    while (true)
    {
      const uLong remaining = static_cast<uLong>(decoded_size) + 1u - stream.total_out;
      if (!remaining)
      {
        status = Z_DATA_ERROR;
        break;
      }
      stream.avail_out = remaining < OUTPUT_CHUNK_SIZE ? static_cast<uInt>(remaining) : OUTPUT_CHUNK_SIZE;
      const uLong previous_in = stream.total_in;
      const uLong previous_out = stream.total_out;
      status = inflate(&stream, Z_NO_FLUSH);
      if (status != Z_OK || stream.total_out > decoded_size ||
          (stream.total_in == previous_in && stream.total_out == previous_out))
        break;
      if (millis() - last_yield >= YIELD_INTERVAL)
      {
        delay(1);
        last_yield = millis();
      }
    }
    const bool valid = status == Z_STREAM_END && stream.total_out == decoded_size && stream.avail_in == 0;
    const int end_status = inflateEnd(&stream);
    if (!valid || end_status != Z_OK)
    {
      free(buffer);
      return status == Z_MEM_ERROR ? Result::NO_MEMORY : Result::INVALID_DATA;
    }

    output = buffer;
    output_size = decoded_size;
    return Result::OK;
  }
}  // namespace pixeler

#endif
