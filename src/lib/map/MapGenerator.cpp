#include "MapGenerator.h"

#if defined(CONFIG_IDF_TARGET_ESP32S3) || defined(CONFIG_IDF_TARGET_ESP32P4)

#include <limits.h>
#include <new>
#include <stdlib.h>
#include <string.h>

#include "MapInflate.h"
#include "manager/FileManager.h"

static constexpr size_t MAX_SECTION_SIZE = 4u * 1024u * 1024u;
static constexpr uint8_t MAX_DIRECTORY_DEPTH = 4;
static constexpr size_t MAX_CACHE_SIZE = 2u * 1024u * 1024u;
static constexpr uint8_t MAX_CACHE_TILES = 8;

namespace pixeler
{
  MapGenerator::~MapGenerator()
  {
    close();
  }

  MapGenerator::Result MapGenerator::readAt(uint32_t offset, void* buffer, size_t size)
  {
    if (offset > _file_size || size > _file_size - offset || offset > INT32_MAX)
      return Result::INVALID_ARCHIVE;
    if (!_fs.seekPos(_file, static_cast<int32_t>(offset)))
      return Result::IO_ERROR;
    return _fs.readFromFileExact(_file, buffer, size) ? Result::OK : Result::IO_ERROR;
  }

  MapGenerator::Result MapGenerator::open(const char* path)
  {
    if (!path || !*path)
      return Result::INVALID_ARGUMENT;
    close();
    if (!psramInit())
    {
      log_e("Для роботи з мапою потрібна PSRAM");
      return Result::NO_MEMORY;
    }
    struct stat file_stat{};
    if (!_fs.readStat(file_stat, path) || file_stat.st_size < 127)
      return Result::IO_ERROR;
    if (static_cast<uint64_t>(file_stat.st_size) > INT32_MAX)
      return Result::TOO_LARGE;
    _file_size = static_cast<uint32_t>(file_stat.st_size);
    _file = _fs.openFile(path, "rb");
    if (!_file)
      return Result::IO_ERROR;

    uint8_t header[127];
    Result result = readAt(0, header, sizeof(header));
    if (result != Result::OK)
    {
      close();
      return result;
    }
    if (memcmp(header, "PMTiles", 7) != 0 || header[7] != 3)
    {
      close();
      return Result::INVALID_ARCHIVE;
    }
    if (header[99] != 1 || (header[97] != 1 && header[97] != 2) || (header[98] != 1 && header[98] != 2) || header[101] > 14 || header[100] > header[101])
    {
      close();
      return Result::UNSUPPORTED;
    }

    uint32_t* fields[] = {&_root_offset, &_root_size, &_leaf_offset, &_leaf_size, &_tiles_offset, &_tiles_size};
    const uint8_t positions[] = {8, 16, 40, 48, 56, 64};
    for (uint8_t i = 0; i < 6; ++i)
    {
      const uint8_t p = positions[i];
      if (header[p + 4] || header[p + 5] || header[p + 6] || header[p + 7])
      {
        close();
        return Result::TOO_LARGE;
      }
      *fields[i] = static_cast<uint32_t>(header[p]) | (static_cast<uint32_t>(header[p + 1]) << 8) |
                   (static_cast<uint32_t>(header[p + 2]) << 16) | (static_cast<uint32_t>(header[p + 3]) << 24);
    }
    if (!_root_size || _root_offset > _file_size || _root_size > _file_size - _root_offset ||
        _leaf_offset > _file_size || _leaf_size > _file_size - _leaf_offset ||
        _tiles_offset > _file_size || _tiles_size > _file_size - _tiles_offset)
    {
      close();
      return Result::INVALID_ARCHIVE;
    }
    int32_t* bounds[] = {&_bounds.min_longitude, &_bounds.min_latitude, &_bounds.max_longitude, &_bounds.max_latitude};
    for (uint8_t i = 0; i < 4; ++i)
    {
      const uint8_t pos = 102 + i * 4;
      const uint32_t raw = static_cast<uint32_t>(header[pos]) | (static_cast<uint32_t>(header[pos + 1]) << 8) |
                           (static_cast<uint32_t>(header[pos + 2]) << 16) | (static_cast<uint32_t>(header[pos + 3]) << 24);
      *bounds[i] = raw <= INT32_MAX ? static_cast<int32_t>(raw) : -1 - static_cast<int32_t>(UINT32_MAX - raw);
    }
    if (_bounds.min_longitude < -1800000000 || _bounds.max_longitude > 1800000000 ||
        _bounds.min_latitude < -900000000 || _bounds.max_latitude > 900000000 ||
        _bounds.min_longitude > _bounds.max_longitude || _bounds.min_latitude > _bounds.max_latitude)
    {
      close();
      return Result::INVALID_ARCHIVE;
    }
    _internal_compression = header[97];
    _tile_compression = header[98];
    _min_zoom = header[100];
    _max_zoom = header[101];
    ++_revision;
    return Result::OK;
  }

  void MapGenerator::releaseTile()
  {
    _is_acquired = false;
  }

  bool MapGenerator::clearCache()
  {
    if (_is_acquired)
      return false;
    free(_leaf_data);
    _leaf_data = nullptr;
    _leaf_data_size = 0;
    while (evictTile())
    {
    }
    return true;
  }

  void MapGenerator::close()
  {
    releaseTile();
    while (evictTile())
    {
    }
    free(_root_data);
    _root_data = nullptr;
    _root_data_size = 0;
    free(_leaf_data);
    _leaf_data = nullptr;
    _leaf_data_size = 0;
    if (_file)
    {
      _fs.closeFile(_file);
      ++_revision;
    }
    _file_size = 0;
  }

  bool MapGenerator::evictTile()
  {
    if (!_cache)
      return false;
    CacheEntry** link = &_cache;
    while ((*link)->next)
      link = &(*link)->next;
    CacheEntry* entry = *link;
    *link = nullptr;
    _cache_size -= entry->tile.size;
    --_cache_count;
    free(const_cast<uint8_t*>(entry->tile.data));
    entry->~CacheEntry();
    free(entry);
    return true;
  }

  MapGenerator::Result MapGenerator::readSection(uint32_t offset, uint32_t size, uint8_t compression, uint8_t*& data, size_t& data_size)
  {
    data = nullptr;
    data_size = 0;
    if (!size || size > MAX_SECTION_SIZE)
      return size ? Result::TOO_LARGE : Result::INVALID_ARCHIVE;
    uint8_t* compressed = static_cast<uint8_t*>(ps_malloc(size));
    if (!compressed)
      return Result::NO_MEMORY;
    Result result = readAt(offset, compressed, size);
    if (result != Result::OK)
    {
      free(compressed);
      return result;
    }
    if (compression == 1)
    {
      data = compressed;
      data_size = size;
      return Result::OK;
    }
    const MapInflate::Result inflated = MapInflate::decompress(compressed, size, MAX_SECTION_SIZE, data, data_size);
    free(compressed);
    if (inflated == MapInflate::Result::NO_MEMORY)
      return Result::NO_MEMORY;
    if (inflated == MapInflate::Result::TOO_LARGE)
      return Result::TOO_LARGE;
    return inflated == MapInflate::Result::OK ? Result::OK : Result::INVALID_ARCHIVE;
  }

  bool MapGenerator::readVarint(const uint8_t* data, size_t size, size_t& pos, uint64_t& value)
  {
    value = 0;
    for (uint8_t i = 0; i < 10; ++i)
    {
      if (pos >= size)
        return false;
      const uint8_t byte = data[pos++];
      if (i == 9 && byte > 1)
        return false;
      value |= static_cast<uint64_t>(byte & 0x7f) << (i * 7);
      if (!(byte & 0x80))
        return true;
    }
    return false;
  }

  uint32_t MapGenerator::tileId(uint8_t zoom, uint32_t x, uint32_t y)
  {
    uint32_t distance = 0;
    const uint32_t side = 1u << zoom;
    for (uint32_t scale = side / 2; scale; scale /= 2)
    {
      const uint32_t rx = (x & scale) ? 1u : 0u;
      const uint32_t ry = (y & scale) ? 1u : 0u;
      distance += scale * scale * ((3u * rx) ^ ry);
      if (!ry)
      {
        if (rx)
        {
          x = side - 1u - x;
          y = side - 1u - y;
        }
        const uint32_t temp = x;
        x = y;
        y = temp;
      }
    }
    return ((1u << (2u * zoom)) - 1u) / 3u + distance;
  }

  MapGenerator::Result MapGenerator::findTile(uint32_t id, uint32_t& offset, uint32_t& size)
  {
    uint32_t dir_offset = _root_offset;
    uint32_t dir_size = _root_size;
    for (uint8_t depth = 0; depth < MAX_DIRECTORY_DEPTH; ++depth)
    {
      uint8_t* data = nullptr;
      size_t length = 0;
      if (depth == 0 && _root_data)
      {
        data = _root_data;
        length = _root_data_size;
      }
      else if (depth != 0 && _leaf_data && dir_offset == _cached_leaf_offset && dir_size == _cached_leaf_size)
      {
        data = _leaf_data;
        length = _leaf_data_size;
      }
      else
      {
        if (depth != 0)
        {
          free(_leaf_data);
          _leaf_data = nullptr;
          _leaf_data_size = 0;
        }
        Result result = readSection(dir_offset, dir_size, _internal_compression, data, length);
        if (result != Result::OK)
          return result;
        if (depth == 0)
        {
          _root_data = data;
          _root_data_size = length;
        }
        else
        {
          _leaf_data = data;
          _leaf_data_size = length;
          _cached_leaf_offset = dir_offset;
          _cached_leaf_size = dir_size;
        }
      }
      size_t pos = 0;
      uint64_t count = 0, value = 0, last_id = 0, selected_id = 0;
      uint64_t selected = UINT64_MAX, run = 0, entry_size = 0, entry_offset = 0, previous_end = 0;
      bool valid = readVarint(data, length, pos, count) && count && count <= length;
      for (uint64_t i = 0; valid && i < count; ++i)
      {
        valid = readVarint(data, length, pos, value) && value <= UINT32_MAX - last_id;
        if (!valid)
          break;
        last_id += value;
        if (last_id <= id)
        {
          selected = i;
          selected_id = last_id;
        }
      }
      for (uint64_t i = 0; valid && i < count; ++i)
      {
        valid = readVarint(data, length, pos, value);
        if (i == selected)
          run = value;
      }
      for (uint64_t i = 0; valid && i < count; ++i)
      {
        valid = readVarint(data, length, pos, value) && value > 0 && value <= UINT32_MAX;
        if (i == selected)
          entry_size = value;
      }
      // Довжина попереднього запису потрібна для компактно закодованих зміщень.
      size_t lengths_pos = 0;
      uint64_t skip = 0;
      valid = valid && readVarint(data, length, lengths_pos, skip);
      for (uint64_t i = 0; valid && i < count * 2; ++i)
        valid = readVarint(data, length, lengths_pos, skip);
      for (uint64_t i = 0; valid && i < count; ++i)
      {
        uint64_t current_length = 0;
        valid = readVarint(data, length, lengths_pos, current_length) && readVarint(data, length, pos, value);
        if (!valid || (i == 0 && value == 0))
        {
          valid = false;
          break;
        }
        const uint64_t current_offset = value ? value - 1 : previous_end;
        valid = current_offset <= UINT32_MAX && current_length <= UINT32_MAX - current_offset;
        previous_end = current_offset + current_length;
        if (i == selected)
          entry_offset = current_offset;
      }
      if (!valid)
        return Result::INVALID_ARCHIVE;
      if (selected == UINT64_MAX || (run && id - selected_id >= run))
        return Result::NOT_FOUND;
      const uint32_t base = run ? _tiles_offset : _leaf_offset;
      const uint32_t section_size = run ? _tiles_size : _leaf_size;
      if (entry_offset > section_size || entry_size > section_size - entry_offset)
        return Result::INVALID_ARCHIVE;
      if (run)
      {
        offset = base + static_cast<uint32_t>(entry_offset);
        size = static_cast<uint32_t>(entry_size);
        return Result::OK;
      }
      dir_offset = base + static_cast<uint32_t>(entry_offset);
      dir_size = static_cast<uint32_t>(entry_size);
    }
    return Result::UNSUPPORTED;
  }

  MapGenerator::Result MapGenerator::acquireTile(uint8_t zoom, uint32_t x, uint32_t y, const Tile*& tile)
  {
    tile = nullptr;
    if (!_file)
      return Result::NOT_OPEN;
    if (_is_acquired)
      return Result::BUSY;
    if (zoom < _min_zoom || zoom > _max_zoom || x >= (1u << zoom) || y >= (1u << zoom))
      return Result::INVALID_ARGUMENT;
    CacheEntry** link = &_cache;
    while (*link)
    {
      CacheEntry* entry = *link;
      if (entry->tile.zoom == zoom && entry->tile.x == x && entry->tile.y == y)
      {
        *link = entry->next;
        entry->next = _cache;
        _cache = entry;
        _is_acquired = true;
        tile = &entry->tile;
        return Result::OK;
      }
      link = &entry->next;
    }
    uint32_t offset = 0, size = 0;
    Result result;
    do
    {
      result = findTile(tileId(zoom, x, y), offset, size);
    } while (result == Result::NO_MEMORY && evictTile());
    if (result != Result::OK)
      return result;
    uint8_t* tile_data = nullptr;
    size_t decoded_size = 0;
    do
    {
      result = readSection(offset, size, _tile_compression, tile_data, decoded_size);
      if (result == Result::NO_MEMORY && _leaf_data)
      {
        free(_leaf_data);
        _leaf_data = nullptr;
        _leaf_data_size = 0;
        result = readSection(offset, size, _tile_compression, tile_data, decoded_size);
      }
    } while (result == Result::NO_MEMORY && evictTile());
    if (result != Result::OK)
      return result;
    if (decoded_size > MAX_CACHE_SIZE)
    {
      free(tile_data);
      return Result::TOO_LARGE;
    }
    while (_cache && (_cache_count >= MAX_CACHE_TILES || _cache_size > MAX_CACHE_SIZE - decoded_size))
      evictTile();
    void* memory = ps_malloc(sizeof(CacheEntry));
    if (!memory && _leaf_data)
    {
      free(_leaf_data);
      _leaf_data = nullptr;
      _leaf_data_size = 0;
      memory = ps_malloc(sizeof(CacheEntry));
    }
    while (!memory && evictTile())
      memory = ps_malloc(sizeof(CacheEntry));
    if (!memory)
    {
      free(tile_data);
      return Result::NO_MEMORY;
    }
    CacheEntry* entry = new (memory) CacheEntry{};
    entry->tile.data = tile_data;
    entry->tile.size = decoded_size;
    entry->tile.zoom = zoom;
    entry->tile.x = x;
    entry->tile.y = y;
    entry->next = _cache;
    _cache = entry;
    _cache_size += decoded_size;
    ++_cache_count;
    _is_acquired = true;
    tile = &entry->tile;
    return Result::OK;
  }

  uint8_t MapGenerator::getMinZoom() const
  {
    return _min_zoom;
  }

  uint8_t MapGenerator::getMaxZoom() const
  {
    return _max_zoom;
  }

  bool MapGenerator::getBounds(Bounds& bounds) const
  {
    if (!_file)
      return false;
    bounds = _bounds;
    return true;
  }

  bool MapGenerator::isOpen() const
  {
    return _file != nullptr;
  }

  uint32_t MapGenerator::getRevision() const
  {
    return _revision;
  }
}  // namespace pixeler

#endif
