#include "config/config.hpp"

#if JME_ENABLED

#include "JarArchive.h"

#include <strings.h>

#include <cstring>

#include "config/config.hpp"
#include "manager/FileManager.h"
#include "manager/res/zlib/zlib.h"

namespace pixeler::jme
{
  static constexpr uint32_t END_SIZE = 22;
  static constexpr uint32_t ENTRY_SIZE = 46;
  static constexpr uint32_t LOCAL_SIZE = 30;
  static constexpr uint32_t INFLATE_CHUNK = 32u * 1024;
  static constexpr unsigned long YIELD_MS = 20;

  static uint16_t read16(const uint8_t* data)
  {
    return data[0] | (data[1] << 8);
  }

  static uint32_t read32(const uint8_t* data)
  {
    return read16(data) | (static_cast<uint32_t>(read16(data + 2)) << 16);
  }

  static uint32_t entrySize(const uint8_t* entry)
  {
    return ENTRY_SIZE + read16(entry + 28) + read16(entry + 30) + read16(entry + 32);
  }

  static bool unpack(const uint8_t* input, uint32_t length, Resource& output
#if JME_DIAGNOSTICS_ENABLED
                     , Diagnostics::Allocations& allocations
#endif
  )
  {
    z_stream stream{};
#if JME_DIAGNOSTICS_ENABLED
    stream.opaque = &allocations;
#endif
    stream.zalloc = [](void* context, unsigned count, unsigned size) -> void*
    {
      if (size && count > SIZE_MAX / size)
        return nullptr;

#if JME_DIAGNOSTICS_ENABLED
      auto& stats = *static_cast<Diagnostics::Allocations*>(context);
      return trackAllocation(stats, Diagnostics::AllocationKind::DECOMPRESSION, count * size,
                             [=] { return ps_calloc(count, size); });
#else
      (void)context;
      return ps_calloc(count, size);
#endif
    };
    stream.zfree = [](void*, void* ptr)
    { free(ptr); };
    stream.next_in = const_cast<Bytef*>(input);
    stream.next_out = output.data.get();
    if (inflateInit2(&stream, -MAX_WBITS) != Z_OK)
      return false;

    unsigned long last_yield = millis();
    int status;
    do
    {
      const uint32_t remaining_in = length - stream.total_in;
      const uint32_t remaining_out = output.size + 1 - stream.total_out;
      stream.avail_in = remaining_in < INFLATE_CHUNK ? remaining_in : INFLATE_CHUNK;
      stream.avail_out = remaining_out < INFLATE_CHUNK ? remaining_out : INFLATE_CHUNK;
      status = inflate(&stream, Z_NO_FLUSH);
      if (millis() - last_yield >= YIELD_MS)
      {
        delay(1);
        last_yield = millis();
      }
    } while (status == Z_OK && stream.total_out <= output.size);

    const bool complete = status == Z_STREAM_END && stream.total_in == length && stream.total_out == output.size;
    return inflateEnd(&stream) == Z_OK && complete;
  }

  bool JarArchive::open(const char* path)
  {
    *this = JarArchive{};
    if (!psramInit()) [[unlikely]]
    {
      log_e("JME: для запуску потрібна PSRAM");
      return false;
    }

    if (!path || !*path) [[unlikely]]
    {
      log_e("JME: шлях до JAR порожній");
      return false;
    }

    const size_t size = _fs.getFileSize(path);
    if (size < END_SIZE || size > MAX_JAR_SIZE) [[unlikely]]
    {
      log_e("JME: недоступний JAR або неприпустимий розмір: %u байт, межа=%u", static_cast<unsigned>(size),
            static_cast<unsigned>(MAX_JAR_SIZE));
      return false;
    }

    Resource archive;
    archive.size = static_cast<uint32_t>(size);
#if JME_DIAGNOSTICS_ENABLED
    archive.data.reset(static_cast<uint8_t*>(trackAllocation(_allocations, Diagnostics::AllocationKind::ARCHIVE, size,
                                                             [=] { return ps_malloc(size); })));
#else
    archive.data.reset(static_cast<uint8_t*>(ps_malloc(size)));
#endif
    uint8_t* data = archive.data.get();
    if (!data) [[unlikely]]
    {
      log_e("JME: не вдалося виділити %u байт для JAR", static_cast<unsigned>(size));
      return false;
    }
    if (_fs.readFile(path, data, size) != size) [[unlikely]]
    {
      log_e("JME: не вдалося повністю прочитати JAR, очікується %u байт", static_cast<unsigned>(size));
      return false;
    }

    const uint32_t last = archive.size - END_SIZE;
    const uint32_t max_comment = last < UINT16_MAX ? last : UINT16_MAX;
    for (uint32_t comment = 0; comment <= max_comment; ++comment)
    {
      const uint32_t end = last - comment;
      const uint8_t* record = data + end;
      if (read32(record) != 0x06054b50 || read16(record + 20) != comment)
        continue;

      const uint32_t directory = read32(record + 16);
      const uint16_t count = read16(record + 10);
      if (read32(record + 4) || !count || count != read16(record + 8) ||
          directory > end || read32(record + 12) != end - directory)
        continue;

      uint32_t pos = directory;
      for (uint32_t i = 0; i < count; ++i)
      {
        const uint8_t* entry = data + pos;
        if (end - pos < ENTRY_SIZE || read32(entry) != 0x02014b50 || read16(entry + 34) ||
            entrySize(entry) > end - pos || !read16(entry + 28) ||
            memchr(entry + ENTRY_SIZE, 0, read16(entry + 28))) [[unlikely]]
        {
          log_e("JME: пошкоджений або непідтримуваний запис каталогу JAR #%u", static_cast<unsigned>(i));
          return false;
        }

        pos += entrySize(entry);
      }

      if (pos != end) [[unlikely]]
      {
        log_e("JME: розмір каталогу JAR не відповідає його записам");
        return false;
      }

      _archive = std::move(archive);
      _directory = directory;
      _end = end;
      return true;
    }

    log_e("JME: не знайдено коректний центральний каталог ZIP32 у JAR");
    return false;
  }

  bool JarArchive::property(std::string_view key, Resource& value) const
  {
    value = {};
    Resource manifest = read("META-INF/MANIFEST.MF", MAX_MANIFEST_SIZE);
    if (!manifest.data || memchr(manifest.data.get(), 0, manifest.size))
      return false;

    char* pos = reinterpret_cast<char*>(manifest.data.get());
    while (*pos && *pos != '\r' && *pos != '\n')
    {
      char* line = pos;
      char* dest = pos;
      while (true)
      {
        while (*pos && *pos != '\r' && *pos != '\n')
          *dest++ = *pos++;

        if (*pos == '\r')
          ++pos;
        if (*pos == '\n')
          ++pos;
        if (*pos != ' ')
          break;

        ++pos;
      }

      if (static_cast<size_t>(dest - line) <= key.size() || line[key.size()] != ':' ||
          strncasecmp(line, key.data(), key.size()))
        continue;

      line += key.size() + 1;
      if (line < dest && *line == ' ')
        ++line;

      manifest.size = dest - line;
      memmove(manifest.data.get(), line, manifest.size);
      manifest.data[manifest.size] = 0;
      value = std::move(manifest);
      break;
    }
    return true;
  }

  Resource JarArchive::read(const char* name, uint32_t limit) const
  {
    if (!name || !*name || !_archive.data)
      return {};

    const size_t length = strlen(name);
    const bool manifest = strcmp(name, "META-INF/MANIFEST.MF") == 0;
    const uint8_t* data = _archive.data.get();
    const uint8_t* entry = nullptr;
    for (uint32_t pos = _directory; pos < _end; pos += entrySize(data + pos))
    {
      const uint8_t* candidate = data + pos;
      if (read16(candidate + 28) != length)
        continue;

      const char* key = reinterpret_cast<const char*>(candidate + ENTRY_SIZE);
      if (manifest ? strncasecmp(key, name, length) : memcmp(key, name, length))
        continue;

      if (entry)
        return {};

      entry = candidate;
    }

    if (!entry)
      return {};

    const uint32_t offset = read32(entry + 42);
    const uint32_t packed = read32(entry + 20);
    const uint32_t size = read32(entry + 24);
    const uint16_t flags = read16(entry + 8);
    const uint16_t method = read16(entry + 10);
    if (offset > _directory || _directory - offset < LOCAL_SIZE || size > limit || size == UINT32_MAX ||
        (flags & ~0x080e) || (method != 0 && method != 8) || (!method && packed != size))
      return {};

    const uint8_t* local = data + offset;
    const uint32_t header = LOCAL_SIZE + read16(local + 26) + read16(local + 28);
    if (read32(local) != 0x04034b50 || read16(local + 6) != flags || read16(local + 8) != method ||
        header > _directory - offset || packed > _directory - offset - header ||
        read16(local + 26) != length || memcmp(local + LOCAL_SIZE, entry + ENTRY_SIZE, length))
      return {};

    if (!(flags & 8) && memcmp(local + 14, entry + 16, 12))
      return {};

    Resource result;
    result.size = size;
#if JME_DIAGNOSTICS_ENABLED
    result.data.reset(static_cast<uint8_t*>(trackAllocation(_allocations, Diagnostics::AllocationKind::RESOURCE, size + 1,
                                                            [=] { return ps_malloc(size + 1); })));
#else
    result.data.reset(static_cast<uint8_t*>(ps_malloc(size + 1)));
#endif
    if (!result.data)
      return {};

    if (!method)
    {
      memcpy(result.data.get(), local + header, size);
    }
    else if (!unpack(local + header, packed, result
#if JME_DIAGNOSTICS_ENABLED
                     , _allocations
#endif
                     ))
    {
      return {};
    }

    if (crc32(0, result.data.get(), size) != read32(entry + 16))
      return {};

    result.data[size] = 0;
    return result;
  }
}  // namespace pixeler::jme

#endif  // JME_ENABLED
