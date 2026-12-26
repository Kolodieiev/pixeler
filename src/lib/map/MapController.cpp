#include "MapController.h"

#if defined(CONFIG_IDF_TARGET_ESP32S3) || defined(CONFIG_IDF_TARGET_ESP32P4) || defined(CONFIG_IDF_TARGET_ESP32S31) || defined(__linux__)

#include <cmath>

static constexpr float MAP_PI = 3.14159265358979323846f;
static constexpr float MAX_LATITUDE = 85.05112878f;
static constexpr uint8_t WORLD_ZOOM = 17;
static constexpr uint8_t WORLD_SHIFT = 25;
static constexpr uint32_t WORLD_PIXELS = 1u << WORLD_SHIFT;
static constexpr uint16_t ALL_LAYERS = 0x01ffu;
static constexpr uint8_t LAYER_COUNT = 9;

namespace pixeler
{
  MapController::MapController(MapGenerator& generator) : _generator(&generator)
  {
    _visible_layers = ALL_LAYERS;
  }

  bool MapController::setPosition(float latitude, float longitude)
  {
    if (!std::isfinite(latitude) ||
        !std::isfinite(longitude) ||
        latitude < -MAX_LATITUDE ||
        latitude > MAX_LATITUDE ||
        longitude < -180.0f ||
        longitude > 180.0f)
      return false;

    if (longitude == 180.0f)
      longitude = -180.0f;

    if (_has_position && _latitude == latitude && _longitude == longitude)
      return true;

    _latitude = latitude;
    _longitude = longitude;
    const float radians = latitude * MAP_PI / 180.0f;
    const float x = (longitude + 180.0f) / 360.0f;
    const float y = (1.0f - logf(tanf(radians) + 1.0f / cosf(radians)) / MAP_PI) * 0.5f;
    _position_x = static_cast<uint32_t>(fminf(static_cast<float>(WORLD_PIXELS), fmaxf(0.0f, x * WORLD_PIXELS)));
    _position_y = static_cast<uint32_t>(fminf(static_cast<float>(WORLD_PIXELS), fmaxf(0.0f, y * WORLD_PIXELS)));
    if (_position_x >= WORLD_PIXELS)
      _position_x = WORLD_PIXELS - 1u;
    if (_position_y >= WORLD_PIXELS)
      _position_y = WORLD_PIXELS - 1u;
    _has_position = true;
    if (_mode == Mode::FOLLOW)
    {
      _center_x = _position_x;
      _center_y = _position_y;
    }
    ++_revision;
    return true;
  }

  void MapController::clearPosition()
  {
    if (!_has_position && _mode == Mode::FOLLOW)
      return;

    _has_position = false;
    _mode = Mode::FOLLOW;
    ++_revision;
  }

  bool MapController::setZoom(uint8_t zoom)
  {
    if (!_generator->isOpen() || zoom > WORLD_ZOOM || zoom < _generator->getMinZoom())
      return false;
    if (_zoom != zoom)
    {
      _zoom = zoom;
      ++_revision;
    }
    return true;
  }

  void MapController::pan(int32_t dx, int32_t dy)
  {
    if (!_has_position || (!dx && !dy))
      return;
    const int32_t scale = 1 << (WORLD_ZOOM - getZoom());
    const int32_t span = static_cast<int32_t>(WORLD_PIXELS) / scale;
    const int32_t x_shift = (dx % span) * scale;
    int32_t x = static_cast<int32_t>(_center_x) - x_shift;
    if (x < 0)
      x += static_cast<int32_t>(WORLD_PIXELS);
    else if (x >= static_cast<int32_t>(WORLD_PIXELS))
      x -= static_cast<int32_t>(WORLD_PIXELS);
    if (dy > span)
      dy = span;
    else if (dy < -span)
      dy = -span;
    int32_t y = static_cast<int32_t>(_center_y) - dy * scale;
    if (y < 0)
      y = 0;
    else if (y >= static_cast<int32_t>(WORLD_PIXELS))
      y = WORLD_PIXELS - 1;
    _center_x = static_cast<uint32_t>(x);
    _center_y = static_cast<uint32_t>(y);
    _mode = Mode::BROWSE;
    ++_revision;
  }

  bool MapController::setViewportCenter(uint32_t x, uint32_t y)
  {
    if (!_has_position || x >= WORLD_PIXELS || y >= WORLD_PIXELS)
      return false;
    if (_center_x != x || _center_y != y || _mode != Mode::BROWSE)
    {
      _center_x = x;
      _center_y = y;
      _mode = Mode::BROWSE;
      ++_revision;
    }
    return true;
  }

  bool MapController::followPosition()
  {
    if (!_has_position)
      return false;
    _center_x = _position_x;
    _center_y = _position_y;
    _mode = Mode::FOLLOW;
    ++_revision;
    return true;
  }

  bool MapController::setLayerVisible(Layer layer, bool visible)
  {
    const uint8_t index = static_cast<uint8_t>(layer);
    if (index >= LAYER_COUNT)
      return false;
    const uint16_t bit = static_cast<uint16_t>(1u << index);
    const uint16_t next = visible ? static_cast<uint16_t>(_visible_layers | bit) : static_cast<uint16_t>(_visible_layers & ~bit);
    if (_visible_layers != next)
    {
      _visible_layers = next;
      ++_revision;
    }
    return true;
  }

  bool MapController::isLayerVisible(Layer layer) const
  {
    const uint8_t index = static_cast<uint8_t>(layer);
    return index < LAYER_COUNT && (_visible_layers & (1u << index)) != 0;
  }

  MapController::Coverage MapController::checkCoverage(MapGenerator::Result& error)
  {
    return checkCoverageAt(_center_x, _center_y, error);
  }

  bool MapController::getPosition(float& latitude, float& longitude) const
  {
    if (!_has_position)
      return false;
    latitude = _latitude;
    longitude = _longitude;
    return true;
  }

  bool MapController::getViewportCenter(float& latitude, float& longitude) const
  {
    if (!_has_position)
      return false;

    const Coordinates coordinates = worldToCoordinates(_center_x, _center_y);
    longitude = coordinates.longitude;
    latitude = coordinates.latitude;
    return true;
  }

  MapController::Coordinates MapController::worldToCoordinates(uint32_t world_x, uint32_t world_y)
  {
    const float x = static_cast<float>(world_x) / WORLD_PIXELS;
    const float y = static_cast<float>(world_y) / WORLD_PIXELS;
    const float longitude = x * 360.0f - 180.0f;
    const float latitude = atanf(sinhf(MAP_PI * (1.0f - 2.0f * y))) * 180.0f / MAP_PI;
    return {latitude, longitude};
  }

  MapController::Coverage MapController::checkPositionCoverage(MapGenerator::Result& error)
  {
    return checkCoverageAt(_position_x, _position_y, error);
  }

  MapController::Coverage MapController::checkCoverageAt(uint32_t world_x, uint32_t world_y, MapGenerator::Result& error)
  {
    error = MapGenerator::Result::OK;
    if (!_has_position)
      return Coverage::NO_POSITION;
    MapGenerator::Bounds bounds;
    if (!_generator->getBounds(bounds))
    {
      error = MapGenerator::Result::NOT_OPEN;
      return Coverage::ERROR;
    }
    const Coordinates coordinates = worldToCoordinates(world_x, world_y);
    if (coordinates.longitude * 10000000.0f < static_cast<float>(bounds.min_longitude) ||
        coordinates.longitude * 10000000.0f > static_cast<float>(bounds.max_longitude) ||
        coordinates.latitude * 10000000.0f < static_cast<float>(bounds.min_latitude) ||
        coordinates.latitude * 10000000.0f > static_cast<float>(bounds.max_latitude))
      return Coverage::OUTSIDE_BOUNDS;
    const uint8_t view_zoom = getZoom();
    const uint8_t zoom = view_zoom > _generator->getMaxZoom() ? _generator->getMaxZoom() : view_zoom;
    if (zoom < _generator->getMinZoom())
    {
      error = MapGenerator::Result::INVALID_ARGUMENT;
      return Coverage::ERROR;
    }
    const uint8_t shift = WORLD_SHIFT - zoom;
    const MapGenerator::Tile* tile = nullptr;
    error = _generator->acquireTile(zoom, world_x >> shift, world_y >> shift, tile);
    if (error == MapGenerator::Result::NOT_FOUND)
    {
      error = MapGenerator::Result::OK;
      return Coverage::TILE_MISSING;
    }
    if (error != MapGenerator::Result::OK)
      return Coverage::ERROR;
    _generator->releaseTile();
    return Coverage::AVAILABLE;
  }

  MapGenerator& MapController::getGenerator() const
  {
    return *_generator;
  }

  MapController::Mode MapController::getMode() const
  {
    return _mode;
  }

  bool MapController::hasPosition() const
  {
    return _has_position;
  }

  uint8_t MapController::getZoom() const
  {
    if (_generator->isOpen() && _zoom < _generator->getMinZoom())
      return _generator->getMinZoom();
    return _zoom;
  }

  uint32_t MapController::getRevision() const
  {
    return _revision;
  }

  uint32_t MapController::getCenterX() const
  {
    return _center_x;
  }

  uint32_t MapController::getCenterY() const
  {
    return _center_y;
  }

  uint32_t MapController::getPositionX() const
  {
    return _position_x;
  }

  uint32_t MapController::getPositionY() const
  {
    return _position_y;
  }
}  // namespace pixeler

#endif
