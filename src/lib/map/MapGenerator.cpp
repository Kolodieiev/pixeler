#include "MapGenerator.h"

#if defined(CONFIG_IDF_TARGET_ESP32S3) || defined(CONFIG_IDF_TARGET_ESP32P4) || defined(CONFIG_IDF_TARGET_ESP32S31) || defined(__linux__)

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include <cmath>
#include <new>

#include "MapInflate.h"
#include "manager/FileManager.h"

static constexpr size_t MAX_SECTION_SIZE = 4u * 1024u * 1024u;
static constexpr uint8_t MAX_DIRECTORY_DEPTH = 4;
static constexpr size_t MAX_CACHE_SIZE = 2u * 1024u * 1024u;
static constexpr uint8_t MAX_CACHE_TILES = 8;
static constexpr int32_t INITIAL_TILE_SEARCH_RADIUS = 8;
static constexpr float MAP_PI = 3.14159265358979323846f;
static constexpr float MAX_MAP_LATITUDE = 85.05112878f;
static constexpr int32_t PMTILES_HEADER_SIZE = 127;
static constexpr char PMTILES_SIGNATURE[] = "PMTiles";
static constexpr char MAP_FILE_MODE[] = "rb";
static constexpr uint8_t PMTILES_FIELD_OFFSETS[] = {8, 16, 40, 48, 56, 64};
static constexpr uint8_t PMTILES_VERSION_OFFSET = 7;
static constexpr uint8_t PMTILES_INTERNAL_COMPRESSION_OFFSET = 97;
static constexpr uint8_t PMTILES_TILE_COMPRESSION_OFFSET = 98;
static constexpr uint8_t PMTILES_TILE_TYPE_OFFSET = 99;
static constexpr uint8_t PMTILES_MIN_ZOOM_OFFSET = 100;
static constexpr uint8_t PMTILES_MAX_ZOOM_OFFSET = 101;
static constexpr uint8_t PMTILES_BOUNDS_OFFSET = 102;
static constexpr uint8_t PMTILES_VERSION = 3;
static constexpr uint8_t PMTILES_COMPRESSION_NONE = 1;
static constexpr uint8_t PMTILES_COMPRESSION_GZIP = 2;
static constexpr uint8_t PMTILES_TILE_MVT = 1;
static constexpr uint8_t MAX_ARCHIVE_ZOOM = 14;

/**
 * @brief Зчитує 32-бітне значення little-endian із заголовка архіву.
 *
 * @param data Вказівник на чотири байти значення.
 * @return Прочитане значення.
 */
static uint32_t readLittleEndian32(const uint8_t* data)
{
  return static_cast<uint32_t>(data[0]) | (static_cast<uint32_t>(data[1]) << 8) |
      (static_cast<uint32_t>(data[2]) << 16) | (static_cast<uint32_t>(data[3]) << 24);
}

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
    if (!_fs.readStat(file_stat, path) || file_stat.st_size < PMTILES_HEADER_SIZE)
      return Result::IO_ERROR;
    if (static_cast<uint64_t>(file_stat.st_size) > INT32_MAX)
      return Result::TOO_LARGE;
    _file_size = static_cast<uint32_t>(file_stat.st_size);
    _file = _fs.openFile(path, MAP_FILE_MODE);
    if (!_file)
      return Result::IO_ERROR;

    uint8_t header[PMTILES_HEADER_SIZE];
    Result result = readAt(0, header, sizeof(header));
    if (result == Result::OK)
      result = parseHeader(header);

    if (result != Result::OK)
    {
      close();
      return result;
    }
    ++_revision;
    return Result::OK;
  }

  MapGenerator::Result MapGenerator::parseHeader(const uint8_t* header)
  {
    if (memcmp(header, PMTILES_SIGNATURE, sizeof(PMTILES_SIGNATURE) - 1) != 0 || header[PMTILES_VERSION_OFFSET] != PMTILES_VERSION)
      return Result::INVALID_ARCHIVE;

    if (header[PMTILES_TILE_TYPE_OFFSET] != PMTILES_TILE_MVT ||
        (header[PMTILES_INTERNAL_COMPRESSION_OFFSET] != PMTILES_COMPRESSION_NONE &&
         header[PMTILES_INTERNAL_COMPRESSION_OFFSET] != PMTILES_COMPRESSION_GZIP) ||
        (header[PMTILES_TILE_COMPRESSION_OFFSET] != PMTILES_COMPRESSION_NONE &&
         header[PMTILES_TILE_COMPRESSION_OFFSET] != PMTILES_COMPRESSION_GZIP) ||
        header[PMTILES_MAX_ZOOM_OFFSET] > MAX_ARCHIVE_ZOOM ||
        header[PMTILES_MIN_ZOOM_OFFSET] > header[PMTILES_MAX_ZOOM_OFFSET])
      return Result::UNSUPPORTED;

    uint32_t* fields[] = {&_root_offset, &_root_size, &_leaf_offset, &_leaf_size, &_tiles_offset, &_tiles_size};
    for (uint8_t i = 0; i < sizeof(PMTILES_FIELD_OFFSETS) / sizeof(PMTILES_FIELD_OFFSETS[0]); ++i)
    {
      const uint8_t p = PMTILES_FIELD_OFFSETS[i];
      if (header[p + 4] || header[p + 5] || header[p + 6] || header[p + 7])
        return Result::TOO_LARGE;

      *fields[i] = readLittleEndian32(header + p);
    }
    if (!_root_size || _root_offset > _file_size || _root_size > _file_size - _root_offset ||
        _leaf_offset > _file_size || _leaf_size > _file_size - _leaf_offset ||
        _tiles_offset > _file_size || _tiles_size > _file_size - _tiles_offset)
      return Result::INVALID_ARCHIVE;

    int32_t* bounds[] = {&_bounds.min_longitude, &_bounds.min_latitude, &_bounds.max_longitude, &_bounds.max_latitude};
    for (uint8_t i = 0; i < 4; ++i)
    {
      const uint8_t pos = PMTILES_BOUNDS_OFFSET + i * 4;
      const uint32_t raw = readLittleEndian32(header + pos);
      *bounds[i] = raw <= INT32_MAX ? static_cast<int32_t>(raw) : -1 - static_cast<int32_t>(UINT32_MAX - raw);
    }
    if (_bounds.min_longitude < -1800000000 || _bounds.max_longitude > 1800000000 ||
        _bounds.min_latitude < -900000000 || _bounds.max_latitude > 900000000 ||
        _bounds.min_longitude > _bounds.max_longitude || _bounds.min_latitude > _bounds.max_latitude)
      return Result::INVALID_ARCHIVE;

    _internal_compression = header[PMTILES_INTERNAL_COMPRESSION_OFFSET];
    _tile_compression = header[PMTILES_TILE_COMPRESSION_OFFSET];
    _min_zoom = header[PMTILES_MIN_ZOOM_OFFSET];
    _max_zoom = header[PMTILES_MAX_ZOOM_OFFSET];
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
    if (compression == PMTILES_COMPRESSION_NONE)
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

  MapGenerator::Result MapGenerator::findFirstTile(uint32_t dir_offset, uint32_t dir_size, uint8_t depth, uint32_t first_id, uint32_t last_id, uint32_t& id)
  {
    if (depth >= MAX_DIRECTORY_DEPTH)
      return Result::UNSUPPORTED;

    uint8_t* data = nullptr;
    size_t length = 0;
    Result result = readSection(dir_offset, dir_size, _internal_compression, data, length);
    if (result != Result::OK)
      return result;

    size_t ids_pos = 0;
    uint64_t count = 0, value = 0;
    if (!readVarint(data, length, ids_pos, count) || !count || count > length)
    {
      free(data);
      return Result::INVALID_ARCHIVE;
    }
    size_t runs_pos = ids_pos;
    for (uint64_t i = 0; i < count; ++i)
      if (!readVarint(data, length, runs_pos, value))
      {
        free(data);
        return Result::INVALID_ARCHIVE;
      }
    size_t lengths_pos = runs_pos;
    for (uint64_t i = 0; i < count; ++i)
      if (!readVarint(data, length, lengths_pos, value))
      {
        free(data);
        return Result::INVALID_ARCHIVE;
      }
    size_t offsets_pos = lengths_pos;
    for (uint64_t i = 0; i < count; ++i)
      if (!readVarint(data, length, offsets_pos, value))
      {
        free(data);
        return Result::INVALID_ARCHIVE;
      }

    uint64_t current_id = 0, previous_end = 0;
    result = Result::NOT_FOUND;
    for (uint64_t i = 0; i < count; ++i)
    {
      uint64_t delta = 0, run = 0, entry_size = 0, encoded_offset = 0;
      if (!readVarint(data, length, ids_pos, delta) || delta > UINT32_MAX - current_id ||
          (i && delta == 0) || !readVarint(data, length, runs_pos, run) ||
          !readVarint(data, length, lengths_pos, entry_size) || !entry_size || entry_size > UINT32_MAX ||
          !readVarint(data, length, offsets_pos, encoded_offset) || (!i && !encoded_offset))
      {
        result = Result::INVALID_ARCHIVE;
        break;
      }
      current_id += delta;
      const uint64_t entry_offset = encoded_offset ? encoded_offset - 1 : previous_end;
      if (entry_offset > UINT32_MAX || entry_size > UINT32_MAX - entry_offset)
      {
        result = Result::INVALID_ARCHIVE;
        break;
      }
      previous_end = entry_offset + entry_size;
      const uint32_t section_size = run ? _tiles_size : _leaf_size;
      if (entry_offset > section_size || entry_size > section_size - entry_offset ||
          (run && run - 1 > UINT32_MAX - current_id))
      {
        result = Result::INVALID_ARCHIVE;
        break;
      }
      if (current_id > last_id)
        break;

      if (run)
      {
        const uint64_t candidate = current_id < first_id ? first_id : current_id;
        if (candidate <= last_id && candidate - current_id < run)
        {
          id = static_cast<uint32_t>(candidate);
          result = Result::OK;
          break;
        }
      }
      else
      {
        if (i + 1 < count)
        {
          size_t next_pos = ids_pos;
          uint64_t next_delta = 0;
          if (!readVarint(data, length, next_pos, next_delta) || !next_delta || next_delta > UINT32_MAX - current_id)
          {
            result = Result::INVALID_ARCHIVE;
            break;
          }
          if (current_id + next_delta <= first_id)
            continue;
        }
        result = findFirstTile(_leaf_offset + static_cast<uint32_t>(entry_offset),
                               static_cast<uint32_t>(entry_size), depth + 1, first_id, last_id, id);
        if (result != Result::NOT_FOUND)
          break;
      }
    }
    free(data);
    return result;
  }

  MapGenerator::Result MapGenerator::getFirstTilePosition(uint8_t zoom, float& latitude, float& longitude)
  {
    if (!isOpen())
      return Result::NOT_OPEN;
    if (zoom < _min_zoom || zoom > _max_zoom)
      return Result::INVALID_ARGUMENT;

    const uint32_t side = 1u << zoom;
    const uint32_t first_id = (side * side - 1u) / 3u;
    uint32_t id = 0;
    const float min_latitude = fmaxf(static_cast<float>(_bounds.min_latitude) / 10000000.0f, -MAX_MAP_LATITUDE);
    const float max_latitude = fminf(static_cast<float>(_bounds.max_latitude) / 10000000.0f, MAX_MAP_LATITUDE);
    if (min_latitude > max_latitude)
      return Result::INVALID_ARCHIVE;

    const float center_latitude = (min_latitude + max_latitude) * 0.5f;
    const float center_longitude = (static_cast<float>(_bounds.min_longitude) / 10000000.0f +
                                    static_cast<float>(_bounds.max_longitude) / 10000000.0f) *
        0.5f;
    const float radians = center_latitude * MAP_PI / 180.0f;
    const float center_x = (center_longitude + 180.0f) / 360.0f * side;
    const float center_y = (1.0f - logf(tanf(radians) + 1.0f / cosf(radians)) / MAP_PI) * 0.5f * side;
    const int32_t origin_x = static_cast<int32_t>(fminf(static_cast<float>(side - 1u), fmaxf(0.0f, center_x)));
    const int32_t origin_y = static_cast<int32_t>(fminf(static_cast<float>(side - 1u), fmaxf(0.0f, center_y)));
    Result result = Result::NOT_FOUND;
    for (int32_t radius = 0; radius <= INITIAL_TILE_SEARCH_RADIUS && result == Result::NOT_FOUND; ++radius)
    {
      for (int32_t dy = -radius; dy <= radius && result == Result::NOT_FOUND; ++dy)
      {
        for (int32_t dx = -radius; dx <= radius; ++dx)
        {
          if (radius && dx != -radius && dx != radius && dy != -radius && dy != radius)
            continue;
          const int32_t x = origin_x + dx;
          const int32_t y = origin_y + dy;
          if (x < 0 || y < 0 || x >= static_cast<int32_t>(side) || y >= static_cast<int32_t>(side))
            continue;

          uint32_t offset = 0, size = 0;
          const uint32_t candidate = tileId(zoom, static_cast<uint32_t>(x), static_cast<uint32_t>(y));
          result = findTile(candidate, offset, size);
          if (result == Result::OK)
          {
            const float west = static_cast<float>(x) / side * 360.0f - 180.0f;
            const float east = static_cast<float>(x + 1) / side * 360.0f - 180.0f;
            const float north = atanf(sinhf(MAP_PI * (1.0f - 2.0f * static_cast<float>(y) / side))) * 180.0f / MAP_PI;
            const float south = atanf(sinhf(MAP_PI * (1.0f - 2.0f * static_cast<float>(y + 1) / side))) * 180.0f / MAP_PI;
            if (east <= static_cast<float>(_bounds.min_longitude) / 10000000.0f ||
                west >= static_cast<float>(_bounds.max_longitude) / 10000000.0f ||
                north <= min_latitude || south >= max_latitude)
            {
              result = Result::NOT_FOUND;
              continue;
            }
            id = candidate;
            break;
          }
          if (result != Result::NOT_FOUND)
            return result;
        }
      }
    }
    if (result == Result::NOT_FOUND)
      result = findFirstTile(_root_offset, _root_size, 0, first_id, first_id + side * side - 1u, id);
    if (result != Result::OK)
      return result;

    uint32_t distance = id - first_id;
    uint32_t x = 0, y = 0;
    for (uint32_t scale = 1; scale < side; scale *= 2)
    {
      const uint32_t rx = (distance / 2u) & 1u;
      const uint32_t ry = (distance ^ rx) & 1u;
      if (!ry)
      {
        if (rx)
        {
          x = scale - 1u - x;
          y = scale - 1u - y;
        }
        const uint32_t temp = x;
        x = y;
        y = temp;
      }
      x += scale * rx;
      y += scale * ry;
      distance /= 4u;
    }

    const float west = static_cast<float>(x) / side * 360.0f - 180.0f;
    const float east = static_cast<float>(x + 1u) / side * 360.0f - 180.0f;
    const float north = atanf(sinhf(MAP_PI * (1.0f - 2.0f * static_cast<float>(y) / side))) * 180.0f / MAP_PI;
    const float south = atanf(sinhf(MAP_PI * (1.0f - 2.0f * static_cast<float>(y + 1u) / side))) * 180.0f / MAP_PI;
    const float min_lon = fmaxf(west, static_cast<float>(_bounds.min_longitude) / 10000000.0f);
    const float max_lon = fminf(east, static_cast<float>(_bounds.max_longitude) / 10000000.0f);
    const float min_lat = fmaxf(south, static_cast<float>(_bounds.min_latitude) / 10000000.0f);
    const float max_lat = fminf(north, static_cast<float>(_bounds.max_latitude) / 10000000.0f);
    if (min_lon >= max_lon || min_lat >= max_lat)
      return Result::INVALID_ARCHIVE;

    latitude = (min_lat + max_lat) * 0.5f;
    longitude = (min_lon + max_lon) * 0.5f;
    return Result::OK;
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
        valid = readVarint(data, length, pos, value) && (!i || value != 0) && value <= UINT32_MAX - last_id;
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
