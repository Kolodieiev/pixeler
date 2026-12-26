#include "MapVectorTile.h"

#if defined(CONFIG_IDF_TARGET_ESP32S3) || defined(CONFIG_IDF_TARGET_ESP32P4) || defined(CONFIG_IDF_TARGET_ESP32S31)

#include <limits.h>
#include <string.h>

namespace pixeler
{
  MapVectorTile::MapVectorTile(Slice data) : _data(data)
  {
  }

  bool MapVectorTile::equals(Slice value, const char* text)
  {
    const size_t length = strlen(text);
    return value.size == length && (length == 0 || memcmp(value.data, text, length) == 0);
  }

  bool MapVectorTile::varint(Slice data, size_t& pos, uint64_t& value)
  {
    value = 0;
    for (uint8_t i = 0; i < 10; ++i)
    {
      if (pos >= data.size || !data.data)
        return false;
      const uint8_t byte = data.data[pos++];
      if (i == 9 && byte > 1)
        return false;
      value |= static_cast<uint64_t>(byte & 0x7f) << (i * 7);
      if (!(byte & 0x80))
        return true;
    }
    return false;
  }

  MapVectorTile::Status MapVectorTile::field(Slice data, size_t& pos, Field& result)
  {
    if (pos == data.size)
      return Status::END;
    uint64_t tag = 0;
    if (!varint(data, pos, tag) || (tag >> 3) == 0 || (tag >> 3) > 0x1fffffffu)
      return Status::INVALID;
    result = Field{};
    result.id = static_cast<uint32_t>(tag >> 3);
    result.wire = static_cast<uint8_t>(tag & 7);
    if (result.wire == 0)
      return varint(data, pos, result.number) ? Status::OK : Status::INVALID;
    if (result.wire == 2)
    {
      uint64_t length = 0;
      if (!varint(data, pos, length) || length > data.size - pos)
        return Status::INVALID;
      result.bytes = {data.data + pos, static_cast<size_t>(length)};
      pos += static_cast<size_t>(length);
      return Status::OK;
    }
    const size_t length = result.wire == 1 ? 8 : result.wire == 5 ? 4 :
                                                                    0;
    if (!length || length > data.size - pos)
      return Status::INVALID;
    result.bytes = {data.data + pos, length};
    pos += length;
    return Status::OK;
  }

  MapVectorTile::Status MapVectorTile::nextLayer(size_t& cursor, Layer& layer) const
  {
    Field item;
    Status status;
    while ((status = field(_data, cursor, item)) == Status::OK)
    {
      if (item.id != 3)
        continue;
      if (item.wire != 2)
        return Status::INVALID;
      layer = Layer{};
      layer.data = item.bytes;
      size_t pos = 0;
      Field part;
      bool has_name = false;
      uint64_t version = 0;
      while (true)
      {
        const size_t field_pos = pos;
        status = field(layer.data, pos, part);
        if (status != Status::OK)
          break;
        if (part.id == 1)
        {
          if (part.wire != 2 || has_name)
            return Status::INVALID;
          layer.name = part.bytes;
          has_name = true;
        }
        else if (part.id == 3 && !layer.has_keys)
        {
          if (part.wire != 2)
            return Status::INVALID;
          layer.keys_pos = field_pos;
          layer.has_keys = true;
        }
        else if (part.id == 4 && !layer.has_values)
        {
          if (part.wire != 2)
            return Status::INVALID;
          layer.values_pos = field_pos;
          layer.has_values = true;
        }
        else if (part.id == 5)
        {
          if (part.wire != 0 || !part.number || part.number > UINT32_MAX)
            return Status::INVALID;
          layer.extent = static_cast<uint32_t>(part.number);
        }
        else if (part.id == 15)
        {
          if (part.wire != 0)
            return Status::INVALID;
          version = part.number;
        }
      }
      return status == Status::END && has_name && version == 2 ? Status::OK : Status::INVALID;
    }
    return status;
  }

  MapVectorTile::Status MapVectorTile::nextFeature(const Layer& layer, size_t& cursor, Feature& feature)
  {
    Field item;
    Status status;
    while ((status = field(layer.data, cursor, item)) == Status::OK)
    {
      if (item.id != 2)
        continue;
      if (item.wire != 2)
        return Status::INVALID;
      feature = Feature{};
      size_t pos = 0;
      Field part;
      while ((status = field(item.bytes, pos, part)) == Status::OK)
      {
        if (part.id == 2)
        {
          if (part.wire != 2 || feature.tags.data)
            return Status::INVALID;
          feature.tags = part.bytes;
        }
        else if (part.id == 3)
        {
          if (part.wire != 0 || part.number > 3)
            return Status::INVALID;
          feature.type = static_cast<uint32_t>(part.number);
        }
        else if (part.id == 4)
        {
          if (part.wire != 2 || feature.geometry.data)
            return Status::INVALID;
          feature.geometry = part.bytes;
        }
      }
      return status == Status::END && feature.type && feature.geometry.data ? Status::OK : Status::INVALID;
    }
    return status;
  }

  void MapVectorTile::indexValues(Layer& layer, Slice* buffer, size_t capacity)
  {
    layer.value_index = nullptr;
    layer.value_count = 0;
    if (!layer.has_values || !buffer || !capacity)
      return;
    size_t pos = layer.values_pos;
    size_t count = 0;
    Field item;
    Status status;
    while ((status = field(layer.data, pos, item)) == Status::OK)
    {
      if (item.id != 4)
        continue;
      if (item.wire != 2 || count == capacity)
        return;
      buffer[count++] = item.bytes;
    }
    if (status != Status::END)
      return;
    layer.value_index = buffer;
    layer.value_count = count;
  }

  MapVectorTile::Status MapVectorTile::attribute(const Layer& layer, const Feature& feature, const char* key, Slice& encoded_value)
  {
    encoded_value = {};
    if (!layer.has_keys)
      return Status::END;
    size_t pos = layer.keys_pos;
    Field item;
    uint64_t key_index = 0;
    bool found_key = false;
    Status status;
    while ((status = field(layer.data, pos, item)) == Status::OK)
    {
      if (item.id != 3)
        continue;
      if (item.wire != 2)
        return Status::INVALID;
      if (equals(item.bytes, key))
      {
        found_key = true;
        break;
      }
      ++key_index;
    }
    if (status == Status::INVALID)
      return status;
    if (!found_key)
      return Status::END;
    size_t tag_pos = 0;
    uint64_t value_index = 0;
    bool found_value = false;
    while (tag_pos < feature.tags.size)
    {
      uint64_t k = 0, v = 0;
      if (!varint(feature.tags, tag_pos, k) || !varint(feature.tags, tag_pos, v))
        return Status::INVALID;
      if (k == key_index)
      {
        value_index = v;
        found_value = true;
        break;
      }
    }
    if (!found_value)
      return Status::END;
    if (!layer.has_values)
      return Status::INVALID;
    if (layer.value_index)
    {
      if (value_index >= layer.value_count)
        return Status::INVALID;
      encoded_value = layer.value_index[static_cast<size_t>(value_index)];
      return Status::OK;
    }
    pos = layer.values_pos;
    uint64_t index = 0;
    while ((status = field(layer.data, pos, item)) == Status::OK)
    {
      if (item.id != 4)
        continue;
      if (item.wire != 2)
        return Status::INVALID;
      if (index++ == value_index)
      {
        encoded_value = item.bytes;
        return Status::OK;
      }
    }
    return Status::INVALID;
  }

  MapVectorTile::Status MapVectorTile::getString(const Layer& layer, const Feature& feature, const char* key, Slice& value)
  {
    value = {};
    Slice encoded;
    Status status = attribute(layer, feature, key, encoded);
    if (status != Status::OK)
      return status;
    size_t pos = 0;
    Field part;
    while ((status = field(encoded, pos, part)) == Status::OK)
    {
      if (part.id == 1)
      {
        if (part.wire != 2)
          return Status::INVALID;
        value = part.bytes;
        return Status::OK;
      }
    }
    return status == Status::END ? Status::END : Status::INVALID;
  }

  MapVectorTile::Status MapVectorTile::getInteger(const Layer& layer, const Feature& feature, const char* key, int64_t& value)
  {
    value = 0;
    Slice encoded;
    Status status = attribute(layer, feature, key, encoded);
    if (status != Status::OK)
      return status;
    size_t pos = 0;
    Field part;
    while ((status = field(encoded, pos, part)) == Status::OK)
    {
      if (part.id < 4 || part.id > 6)
        continue;
      if (part.wire != 0)
        return Status::INVALID;
      if (part.id == 6)
      {
        const uint64_t magnitude = part.number >> 1;
        value = (part.number & 1) ? -static_cast<int64_t>(magnitude) - 1 : static_cast<int64_t>(magnitude);
      }
      else if (part.number <= INT64_MAX)
        value = static_cast<int64_t>(part.number);
      else if (part.id == 4)
        value = -1 - static_cast<int64_t>(UINT64_MAX - part.number);
      else
        return Status::INVALID;
      return Status::OK;
    }
    return status == Status::END ? Status::END : Status::INVALID;
  }

  MapVectorTile::Geometry::Geometry(Slice geometry) : _data(geometry)
  {
  }

  MapVectorTile::Status MapVectorTile::Geometry::next(Command& command, int32_t& x, int32_t& y)
  {
    if (_invalid)
      return Status::INVALID;
    if (!_remaining)
    {
      if (_pos == _data.size)
        return Status::END;
      uint64_t encoded = 0;
      if (!varint(_data, _pos, encoded) || encoded > UINT32_MAX || (encoded >> 3) == 0)
      {
        _invalid = true;
        return Status::INVALID;
      }
      _command = static_cast<uint8_t>(encoded & 7);
      _remaining = static_cast<uint32_t>(encoded >> 3);
      if ((_command != 1 && _command != 2 && _command != 7) || (_command == 7 && _remaining != 1))
      {
        _invalid = true;
        return Status::INVALID;
      }
    }
    if (_command != 7)
    {
      uint64_t dx = 0, dy = 0;
      if (!varint(_data, _pos, dx) || !varint(_data, _pos, dy) || dx > UINT32_MAX || dy > UINT32_MAX)
      {
        _invalid = true;
        return Status::INVALID;
      }
      const int64_t delta_x = (dx & 1) ? -static_cast<int64_t>(dx >> 1) - 1 : static_cast<int64_t>(dx >> 1);
      const int64_t delta_y = (dy & 1) ? -static_cast<int64_t>(dy >> 1) - 1 : static_cast<int64_t>(dy >> 1);
      const int64_t next_x = static_cast<int64_t>(_x) + delta_x;
      const int64_t next_y = static_cast<int64_t>(_y) + delta_y;
      if (next_x < INT32_MIN || next_x > INT32_MAX || next_y < INT32_MIN || next_y > INT32_MAX)
      {
        _invalid = true;
        return Status::INVALID;
      }
      _x = static_cast<int32_t>(next_x);
      _y = static_cast<int32_t>(next_y);
    }
    --_remaining;
    command = static_cast<Command>(_command);
    x = _x;
    y = _y;
    return Status::OK;
  }
}  // namespace pixeler

#endif
