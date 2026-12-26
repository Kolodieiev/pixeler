#include "MapWidget.h"

#if defined(CONFIG_IDF_TARGET_ESP32S3) || defined(CONFIG_IDF_TARGET_ESP32P4) || defined(CONFIG_IDF_TARGET_ESP32S31) || defined(__linux__)

#include <stdlib.h>

#include <cmath>
#include <cstring>

static constexpr float TILE_PIXELS = 256.0f;
static constexpr uint32_t MAX_INTERSECTIONS = 2048;
static constexpr uint32_t MAX_POLYGON_EDGES = 8192;
static constexpr uint32_t ROAD_CLASS_CACHE_SIZE = 8192;
static constexpr uint32_t ROAD_BOUNDS_CACHE_SIZE = 16384;
static constexpr uint32_t BUILDING_BOUNDS_CACHE_SIZE = 8192;
static constexpr uint32_t VALUE_INDEX_CAPACITY = 8192;
static constexpr uint8_t LAYER_CACHE_TILES = 8;
static constexpr uint8_t LAYER_CACHE_LAYERS = 32;
static constexpr uint8_t PASS_LANDUSE = 0;
static constexpr uint8_t PASS_WATER = 1;
static constexpr uint8_t PASS_WATERWAY = 2;
static constexpr uint8_t PASS_BOUNDARY = 3;
static constexpr uint8_t PASS_RAILWAY = 4;
static constexpr uint8_t PASS_ROAD_MINOR = 5;
static constexpr uint8_t PASS_ROAD_STREET = 6;
static constexpr uint8_t PASS_ROAD_SECONDARY = 7;
static constexpr uint8_t PASS_ROAD_PRIMARY = 8;
static constexpr uint8_t PASS_BUILDING = 9;
static constexpr uint8_t PASS_PLACE_LABEL = 10;
static constexpr uint8_t PASS_ROAD_LABEL = 11;
static constexpr uint8_t PASS_HOUSE_NUMBER_LABEL = 12;
static constexpr uint8_t PASS_COUNT = 13;
static constexpr uint16_t MAX_LABELS = 128;
static constexpr uint16_t MAX_CACHED_LABELS = 4096;
static constexpr uint32_t LABEL_CACHE_BYTES = 512u * 1024u;
static constexpr uint8_t WORLD_ZOOM = 17;
static constexpr uint8_t WORLD_SHIFT = 25;
static constexpr uint8_t MAX_ARCHIVE_ZOOM = 14;
static constexpr uint8_t MIN_HOUSE_NUMBER_ZOOM = 15;
static constexpr uint8_t LAYER_COUNT = 9;
static constexpr uint32_t WORLD_PIXELS = 1u << WORLD_SHIFT;
static constexpr unsigned long YIELD_INTERVAL = 25UL;
static constexpr uint16_t MAP_BACKGROUND_COLOR = 0xef5d;
static constexpr uint16_t LANDUSE_COLOR = 0xaed2;
static constexpr uint16_t WATER_COLOR = 0x9dff;
static constexpr uint16_t BUILDING_COLOR = 0xce59;
static constexpr uint16_t WATERWAY_COLOR = 0x65bd;
static constexpr uint16_t BOUNDARY_COLOR = 0x9c92;
static constexpr uint16_t RAILWAY_COLOR = 0x632c;
static constexpr uint16_t PRIMARY_ROAD_COLOR = 0xfd20;
static constexpr uint16_t SECONDARY_ROAD_COLOR = 0xffb2;
static constexpr uint16_t MINOR_ROAD_COLOR = 0xbdf7;
static constexpr uint16_t POSITION_MARKER_COLOR = 0x03ff;
static constexpr char MAP_MISSING_MESSAGE[] = "Мапа для цих координат відсутня";
static constexpr char TILE_MISSING_MESSAGE[] = "Тайл для цих координат відсутній";
static constexpr char NO_MEMORY_MESSAGE[] = "Недостатньо PSRAM";
static constexpr char NOT_OPEN_MESSAGE[] = "Мапу не відкрито";
static constexpr char UNSUPPORTED_MESSAGE[] = "Формат мапи не підтримується";
static constexpr char READ_ERROR_MESSAGE[] = "Помилка читання мапи";
static constexpr char ATTRIBUTION_TEXT[] = "© OpenStreetMap contributors";
static constexpr char LAYER_LANDUSE[] = "landuse";
static constexpr char LAYER_WATER[] = "water";
static constexpr char LAYER_WATERWAY[] = "waterway";
static constexpr char LAYER_BOUNDARY[] = "boundary";
static constexpr char LAYER_RAILWAY[] = "railway";
static constexpr char LAYER_ROAD[] = "road";
static constexpr char LAYER_BUILDING[] = "building";
static constexpr char LAYER_PLACE[] = "place";
static constexpr char LAYER_HOUSENUMBER[] = "housenumber";
static constexpr char ATTRIBUTE_NAME[] = "name";
static constexpr char ATTRIBUTE_NUMBER[] = "number";
static constexpr char ATTRIBUTE_CLASS[] = "class";
static constexpr char ROAD_MOTORWAY[] = "motorway";
static constexpr char ROAD_PRIMARY[] = "primary";
static constexpr char ROAD_SECONDARY[] = "secondary";
static constexpr char ROAD_TERTIARY[] = "tertiary";
static constexpr char ROAD_STREET[] = "street";
static constexpr char ROAD_MINOR[] = "minor";

enum class RoadClass : uint8_t
{
  OTHER,
  MINOR,
  STREET,
  SECONDARY,
  PRIMARY
};

/**
 * @brief Обирає найкоротший горизонтальний зсув на світовій сітці.
 *
 * @param delta Початковий зсув у пікселях Z17.
 * @return Зсув з урахуванням переходу через межу світу.
 */
static int32_t wrapWorldDelta(int32_t delta)
{
  const int32_t half_world = static_cast<int32_t>(WORLD_PIXELS / 2u);
  if (delta > half_world)
    delta -= static_cast<int32_t>(WORLD_PIXELS);
  else if (delta < -half_world)
    delta += static_cast<int32_t>(WORLD_PIXELS);

  return delta;
}

namespace pixeler
{
  MapWidget::MapWidget(uint16_t widget_id, MapController& controller) : IWidget(widget_id, TYPE_MAP), _controller(&controller)
  {
    _back_color = MAP_BACKGROUND_COLOR;
  }

  MapWidget::~MapWidget()
  {
    clearBuffers();
    clearTerrainBuffers();
  }

  void MapWidget::clearTerrainBuffers()
  {
    free(_terrain);
    _terrain = nullptr;
    free(_terrain_previous);
    _terrain_previous = nullptr;
    free(_road_bounds);
    _road_bounds = nullptr;
    free(_building_bounds);
    _building_bounds = nullptr;
    free(_cached_labels);
    _cached_labels = nullptr;
    free(_label_data);
    _label_data = nullptr;
    _label_cache_valid = false;
    _terrain_capacity = 0;
    _terrain_valid = false;
  }

  void MapWidget::clearBuffers()
  {
    free(_layer_cache);
    _layer_cache = nullptr;
    free(_layer_entries);
    _layer_entries = nullptr;
    free(_value_index);
    _value_index = nullptr;
    free(_road_classes);
    _road_classes = nullptr;
    free(_polygon_edges);
    _polygon_edges = nullptr;
    free(_labels);
    _labels = nullptr;
    free(_intersections);
    _intersections = nullptr;
    _label_count = 0;
  }

  void* MapWidget::allocateDrawBuffer(size_t size)
  {
    void* buffer = ps_malloc(size);
    if (!buffer && _building_bounds)
    {
      free(_building_bounds);
      _building_bounds = nullptr;
      buffer = ps_malloc(size);
    }
    if (!buffer && _cached_labels)
    {
      free(_cached_labels);
      free(_label_data);
      _cached_labels = nullptr;
      _label_data = nullptr;
      _label_cache_valid = false;
      buffer = ps_malloc(size);
    }
    if (!buffer && _road_bounds)
    {
      free(_road_bounds);
      _road_bounds = nullptr;
      buffer = ps_malloc(size);
    }
    if (!buffer && _controller->getGenerator().clearCache())
      buffer = ps_malloc(size);

    if (!buffer && _drawing_terrain)
    {
      free(_terrain);
      _terrain = nullptr;
      free(_terrain_previous);
      _terrain_previous = nullptr;
      _terrain_capacity = 0;
      _drawing_terrain = false;
      _terrain_valid = false;
      buffer = ps_malloc(size);
    }
    return buffer;
  }

  bool MapWidget::prepareRequiredBuffers()
  {
    _labels = static_cast<LabelRect*>(allocateDrawBuffer(MAX_LABELS * sizeof(LabelRect)));
    if (!_labels)
    {
      _last_result = MapGenerator::Result::NO_MEMORY;
      log_e("Недостатньо PSRAM для підписів мапи");
      drawError(_last_result);
      return false;
    }
    _intersections = static_cast<float*>(allocateDrawBuffer(MAX_INTERSECTIONS * sizeof(float)));
    if (!_intersections)
    {
      _last_result = MapGenerator::Result::NO_MEMORY;
      log_e("Недостатньо PSRAM для малювання полігонів мапи");
      clearBuffers();
      drawError(_last_result);
      return false;
    }
    return true;
  }

  void MapWidget::prepareOptionalBuffers(uint32_t map_revision)
  {
    if (_drawing_terrain && _terrain_previous && !_road_bounds)
    {
      _road_bounds = static_cast<RoadBoundsCacheEntry*>(ps_malloc(ROAD_BOUNDS_CACHE_SIZE * sizeof(RoadBoundsCacheEntry)));
      if (_road_bounds)
      {
        memset(_road_bounds, 0, ROAD_BOUNDS_CACHE_SIZE * sizeof(RoadBoundsCacheEntry));
        _road_bounds_map_revision = map_revision;
      }
    }
    if (_road_bounds && _road_bounds_map_revision != map_revision)
    {
      memset(_road_bounds, 0, ROAD_BOUNDS_CACHE_SIZE * sizeof(RoadBoundsCacheEntry));
      _road_bounds_map_revision = map_revision;
    }
    _polygon_edges = static_cast<PolygonEdge*>(ps_malloc(MAX_POLYGON_EDGES * sizeof(PolygonEdge)));
    _road_classes = static_cast<RoadClassCacheEntry*>(ps_malloc(ROAD_CLASS_CACHE_SIZE * sizeof(RoadClassCacheEntry)));
    if (_road_classes)
      memset(_road_classes, 0, ROAD_CLASS_CACHE_SIZE * sizeof(RoadClassCacheEntry));
    _value_index = static_cast<MapVectorTile::Slice*>(ps_malloc(VALUE_INDEX_CAPACITY * sizeof(MapVectorTile::Slice)));
    _layer_cache = static_cast<TileLayerCache*>(ps_malloc(LAYER_CACHE_TILES * sizeof(TileLayerCache)));
    if (_layer_cache)
    {
      _layer_entries = static_cast<LayerCacheEntry*>(ps_malloc(LAYER_CACHE_TILES * LAYER_CACHE_LAYERS * sizeof(LayerCacheEntry)));
      if (_layer_entries)
        memset(_layer_cache, 0, LAYER_CACHE_TILES * sizeof(TileLayerCache));
      else
      {
        free(_layer_cache);
        _layer_cache = nullptr;
      }
    }
    if (_drawing_terrain && _terrain_previous && !_cached_labels)
    {
      _cached_labels = static_cast<CachedLabel*>(ps_malloc(MAX_CACHED_LABELS * sizeof(CachedLabel)));
      if (_cached_labels)
        _label_data = static_cast<uint8_t*>(ps_malloc(LABEL_CACHE_BYTES));
      if (!_label_data)
      {
        free(_cached_labels);
        _cached_labels = nullptr;
      }
      _label_cache_valid = false;
    }
    if (_drawing_terrain && _terrain_previous && !_building_bounds)
    {
      _building_bounds = static_cast<BuildingBoundsCacheEntry*>(ps_malloc(BUILDING_BOUNDS_CACHE_SIZE * sizeof(BuildingBoundsCacheEntry)));
      if (_building_bounds)
      {
        memset(_building_bounds, 0, BUILDING_BOUNDS_CACHE_SIZE * sizeof(BuildingBoundsCacheEntry));
        _building_bounds_map_revision = map_revision;
      }
    }
    if (_building_bounds && _building_bounds_map_revision != map_revision)
    {
      memset(_building_bounds, 0, BUILDING_BOUNDS_CACHE_SIZE * sizeof(BuildingBoundsCacheEntry));
      _building_bounds_map_revision = map_revision;
    }
  }

  MapWidget::TerrainReuse MapWidget::prepareTerrainReuse(uint32_t center_x, uint32_t center_y, uint32_t display_scale,
                                                        uint32_t map_revision, uint8_t zoom, uint16_t layers)
  {
    const int32_t world_dx = wrapWorldDelta(static_cast<int32_t>(_terrain_center_x) - static_cast<int32_t>(center_x));
    const int32_t world_dy = static_cast<int32_t>(_terrain_center_y) - static_cast<int32_t>(center_y);
    const int32_t dx = world_dx / static_cast<int32_t>(display_scale);
    const int32_t dy = world_dy / static_cast<int32_t>(display_scale);
    const bool reuse = _drawing_terrain && _terrain_previous && _terrain_valid &&
        _terrain_map_revision == map_revision && _terrain_zoom == zoom &&
        _terrain_width == _width && _terrain_height == _height &&
        _terrain_x == getXPos() && _terrain_y == getYPos() &&
        _terrain_background == _back_color && _terrain_layers == layers &&
        world_dx % static_cast<int32_t>(display_scale) == 0 &&
        world_dy % static_cast<int32_t>(display_scale) == 0 &&
        (!dx || !dy) && abs(dx) < _width && abs(dy) < _height;
    _terrain_strip = reuse && (dx || dy);
    _terrain_clip_left = getXPos();
    _terrain_clip_top = getYPos();
    _terrain_clip_right = getXPos() + _width - 1;
    _terrain_clip_bottom = getYPos() + _height - 1;
    if (reuse)
    {
      const int32_t copy_width = _width - abs(dx);
      const int32_t copy_height = _height - abs(dy);
      const int32_t source_x = dx < 0 ? -dx : 0;
      const int32_t source_y = dy < 0 ? -dy : 0;
      const int32_t dest_x = dx > 0 ? dx : 0;
      const int32_t dest_y = dy > 0 ? dy : 0;
      for (int32_t row = 0; row < copy_height; ++row)
        memcpy(_terrain + (dest_y + row) * _width + dest_x,
               _terrain_previous + (source_y + row) * _width + source_x,
               copy_width * sizeof(uint16_t));
      if (dx > 0)
        _terrain_clip_right = getXPos() + dx - 1;
      else if (dx < 0)
        _terrain_clip_left = getXPos() + _width + dx;
      else if (dy > 0)
        _terrain_clip_bottom = getYPos() + dy - 1;
      else if (dy < 0)
        _terrain_clip_top = getYPos() + _height + dy;
    }
    _terrain_valid = false;
    return {dx, dy, reuse};
  }

  MapWidget::LabelCacheState MapWidget::prepareLabelCache(const LabelCacheView& view, uint32_t center_x, uint32_t center_y,
                                                         uint32_t map_revision, uint8_t zoom, uint16_t layers)
  {
    const bool reuse = _cached_labels && _label_cache_valid && _label_cache_map_revision == map_revision &&
        _label_cache_zoom == zoom && _label_cache_layers == layers &&
        _label_cache_width == _width && _label_cache_height == _height &&
        _label_cache_x == getXPos() && _label_cache_y == getYPos() &&
        _label_min_tile_x <= view.max_x && _label_max_tile_x >= view.min_x &&
        _label_min_tile_y <= view.max_y && _label_max_tile_y >= view.min_y;
    const bool update = reuse && (_label_min_tile_x != view.min_x || _label_max_tile_x != view.max_x ||
                                  _label_min_tile_y != view.min_y || _label_max_tile_y != view.max_y);
    int32_t dx = wrapWorldDelta(static_cast<int32_t>(_label_cache_center_x) - static_cast<int32_t>(center_x));
    int32_t dy = static_cast<int32_t>(_label_cache_center_y) - static_cast<int32_t>(center_y);
    if (!reuse)
    {
      _label_cache_valid = false;
      _cached_label_count = 0;
      _label_data_size = 0;
      _label_cache_collecting = _cached_labels && _label_data;
    }
    else if (update)
    {
      uint16_t count = 0;
      uint32_t data_size = 0;
      for (uint16_t i = 0; i < _cached_label_count; ++i)
      {
        CachedLabel label = _cached_labels[i];
        if (label.tile_index_x < view.min_x || label.tile_index_x > view.max_x ||
            label.tile_index_y < view.min_y || label.tile_index_y > view.max_y)
          continue;

        memmove(_label_data + data_size, _label_data + label.geometry_offset, label.geometry_size);
        label.geometry_offset = data_size;
        data_size += label.geometry_size;
        memmove(_label_data + data_size, _label_data + label.text_offset, label.text_size);
        label.text_offset = data_size;
        data_size += label.text_size;
        label.tile_x = view.screen_x + (label.tile_index_x - view.origin_x) * view.tile_size;
        label.tile_y = view.screen_y + (label.tile_index_y - view.origin_y) * view.tile_size;
        _cached_labels[count++] = label;
      }
      _cached_label_count = count;
      _label_data_size = data_size;
      _label_cache_center_x = center_x;
      _label_cache_center_y = center_y;
      dx = 0;
      dy = 0;
      _label_cache_valid = false;
      _label_cache_collecting = true;
    }
    return {dx, dy, reuse, update};
  }

  void MapWidget::finishLabelCache(uint32_t center_x, uint32_t center_y, uint32_t map_revision, uint8_t zoom, uint16_t layers,
                                   int32_t min_x, int32_t max_x, int32_t min_y, int32_t max_y)
  {
    if (!_label_cache_collecting)
      return;

    _label_cache_map_revision = map_revision;
    _label_cache_center_x = center_x;
    _label_cache_center_y = center_y;
    _label_cache_zoom = zoom;
    _label_cache_layers = layers;
    _label_cache_width = _width;
    _label_cache_height = _height;
    _label_cache_x = getXPos();
    _label_cache_y = getYPos();
    _label_min_tile_x = min_x;
    _label_max_tile_x = max_x;
    _label_min_tile_y = min_y;
    _label_max_tile_y = max_y;
    _label_cache_valid = true;
    _label_cache_collecting = false;
  }

  void MapWidget::finishTerrain(uint32_t center_x, uint32_t center_y, uint32_t map_revision, uint8_t zoom, uint16_t layers)
  {
    if (!_terrain_buffer_enabled || _corner_radius || _is_transparent || !_terrain || !_terrain_previous)
      return;

    uint16_t* previous = _terrain_previous;
    _terrain_previous = _terrain;
    _terrain = previous;
    _terrain_center_x = center_x;
    _terrain_center_y = center_y;
    _terrain_map_revision = map_revision;
    _terrain_width = _width;
    _terrain_height = _height;
    _terrain_x = getXPos();
    _terrain_y = getYPos();
    _terrain_layers = layers;
    _terrain_background = _back_color;
    _terrain_zoom = zoom;
    _terrain_valid = true;
  }

  void MapWidget::drawOverlays(MapController::Coverage coverage)
  {
    if (coverage == MapController::Coverage::OUTSIDE_BOUNDS)
      drawMessage(MAP_MISSING_MESSAGE);
    else if (coverage == MapController::Coverage::TILE_MISSING)
      drawMessage(TILE_MISSING_MESSAGE);
    drawMarker();
    drawPoints();
    if (_show_center_crosshair)
      drawCenterCrosshair();
    if (_show_attribution)
      drawAttribution();
    if (_has_border)
    {
      if (_corner_radius)
        _display.drawRoundRect(getXPos(), getYPos(), _width, _height, _corner_radius, _border_color);
      else
        _display.drawRect(getXPos(), getYPos(), _width, _height, _border_color);
    }
  }

  MapGenerator::Result MapWidget::acquireTileWithFallback(uint8_t zoom, uint32_t x, uint32_t y, const MapGenerator::Tile*& tile)
  {
    MapGenerator& generator = _controller->getGenerator();
    MapGenerator::Result result = generator.acquireTile(zoom, x, y, tile);
    if (result == MapGenerator::Result::NO_MEMORY && _value_index)
    {
      free(_value_index);
      _value_index = nullptr;
      result = generator.acquireTile(zoom, x, y, tile);
    }
    if (result == MapGenerator::Result::NO_MEMORY && _layer_cache)
    {
      free(_layer_cache);
      _layer_cache = nullptr;
      free(_layer_entries);
      _layer_entries = nullptr;
      result = generator.acquireTile(zoom, x, y, tile);
    }
    if (result == MapGenerator::Result::NO_MEMORY && _road_classes)
    {
      free(_road_classes);
      _road_classes = nullptr;
      result = generator.acquireTile(zoom, x, y, tile);
    }
    if (result == MapGenerator::Result::NO_MEMORY && _polygon_edges)
    {
      free(_polygon_edges);
      _polygon_edges = nullptr;
      result = generator.acquireTile(zoom, x, y, tile);
    }
    if (result == MapGenerator::Result::NO_MEMORY && _building_bounds)
    {
      free(_building_bounds);
      _building_bounds = nullptr;
      result = generator.acquireTile(zoom, x, y, tile);
    }
    if (result == MapGenerator::Result::NO_MEMORY && _road_bounds)
    {
      free(_road_bounds);
      _road_bounds = nullptr;
      result = generator.acquireTile(zoom, x, y, tile);
    }
    return result;
  }

  bool MapWidget::isPassVisible(uint8_t pass, uint8_t zoom) const
  {
    switch (pass)
    {
      case PASS_LANDUSE:
        return _controller->isLayerVisible(MapController::Layer::LANDUSE);
      case PASS_WATER:
        return _controller->isLayerVisible(MapController::Layer::WATER);
      case PASS_WATERWAY:
        return _controller->isLayerVisible(MapController::Layer::WATERWAY);
      case PASS_BOUNDARY:
        return _controller->isLayerVisible(MapController::Layer::BOUNDARY);
      case PASS_RAILWAY:
        return _controller->isLayerVisible(MapController::Layer::RAILWAY);
      case PASS_ROAD_MINOR:
      case PASS_ROAD_STREET:
      case PASS_ROAD_SECONDARY:
      case PASS_ROAD_PRIMARY:
      case PASS_ROAD_LABEL:
        return _controller->isLayerVisible(MapController::Layer::ROAD);
      case PASS_BUILDING:
        return _controller->isLayerVisible(MapController::Layer::BUILDING);
      case PASS_PLACE_LABEL:
        return _controller->isLayerVisible(MapController::Layer::PLACE);
      case PASS_HOUSE_NUMBER_LABEL:
        return zoom >= MIN_HOUSE_NUMBER_ZOOM && _controller->isLayerVisible(MapController::Layer::HOUSENUMBER);
      default:
        return false;
    }
  }

  void MapWidget::copyTo(IWidget* widget) const
  {
    IWidget::copyTo(widget);
    MapWidget* clone = static_cast<MapWidget*>(widget);
    clone->_controller = _controller;
    clone->_points = _points;
    clone->_font = _font;
    clone->_detail_font = _detail_font;
    clone->_marker_radius = _marker_radius;
    clone->_text_size = _text_size;
    clone->_show_attribution = _show_attribution;
    clone->_show_center_crosshair = _show_center_crosshair;
    clone->_terrain_buffer_enabled = _terrain_buffer_enabled;
    clone->_has_drawn = false;
    clone->_last_result = MapGenerator::Result::OK;
  }

  MapWidget* MapWidget::clone(uint16_t id) const
  {
    MapWidget* clone = new MapWidget(id, *_controller);
    copyTo(clone);
    return clone;
  }

  bool MapWidget::setMarkerRadius(uint8_t radius)
  {
    if (radius == 0 || radius > 16)
      return false;
    _marker_radius = radius;
    _is_changed = true;
    return true;
  }

  void MapWidget::setFont(const uint8_t* font)
  {
    _font = font ? font : font_unifont;
    _is_changed = true;
  }

  void MapWidget::setDetailFont(const uint8_t* font)
  {
    _detail_font = font;
    _is_changed = true;
  }

  bool MapWidget::setTextSize(uint8_t size)
  {
    if (size == 0 || size > 4)
      return false;
    _text_size = size;
    _is_changed = true;
    return true;
  }

  void MapWidget::setAttributionVisible(bool visible)
  {
    if (_show_attribution == visible)
      return;
    _show_attribution = visible;
    _is_changed = true;
  }

  void MapWidget::setPoints(const std::vector<Point>* points)
  {
    _points = points;
    _is_changed = true;
  }

  void MapWidget::setCenterCrosshairVisible(bool visible)
  {
    if (_show_center_crosshair == visible)
      return;
    _show_center_crosshair = visible;
    _is_changed = true;
  }

  void MapWidget::setTerrainBufferEnabled(bool enabled)
  {
    if (_terrain_buffer_enabled == enabled)
      return;

    _terrain_buffer_enabled = enabled;
    if (!enabled)
      clearTerrainBuffers();

    _is_changed = true;
  }

  MapGenerator::Result MapWidget::getLastResult() const
  {
    return _last_result;
  }

  bool MapWidget::prepareFrame(MapController::Coverage& coverage, uint8_t& zoom, uint8_t& source_zoom, uint32_t& map_revision)
  {
    _label_cache_collecting = false;
    const uint32_t revision = _controller->getRevision();
    map_revision = _controller->getGenerator().getRevision();
    if (!_is_changed && _has_drawn && _drawn_revision == revision && _drawn_map_revision == map_revision)
      return false;

    _is_changed = false;
    _has_drawn = true;
    _drawn_revision = revision;
    _drawn_map_revision = map_revision;
    if (_visibility == INVISIBLE)
    {
      hide();
      return false;
    }
    _last_result = MapGenerator::Result::OK;
    if (!_width || !_height)
    {
      _last_result = MapGenerator::Result::INVALID_ARGUMENT;
      return false;
    }
    if (static_cast<uint32_t>(_corner_radius) * 2u > _width || static_cast<uint32_t>(_corner_radius) * 2u > _height ||
        getXPos() > INT16_MAX || getYPos() > INT16_MAX || _width > INT16_MAX || _height > INT16_MAX ||
        static_cast<uint32_t>(getXPos()) + _width > INT16_MAX || static_cast<uint32_t>(getYPos()) + _height > INT16_MAX)
    {
      _last_result = MapGenerator::Result::UNSUPPORTED;
      return false;
    }
    clear();
    MapGenerator& generator = _controller->getGenerator();
    MapGenerator::Result coverage_error = MapGenerator::Result::OK;
    coverage = _controller->checkCoverage(coverage_error);
    if (coverage == MapController::Coverage::ERROR && coverage_error == MapGenerator::Result::NO_MEMORY && _terrain)
    {
      clearTerrainBuffers();
      coverage = _controller->checkCoverage(coverage_error);
    }
    if (coverage == MapController::Coverage::NO_POSITION)
    {
      drawMessage(MAP_MISSING_MESSAGE);
      return false;
    }
    if (coverage == MapController::Coverage::ERROR)
    {
      _last_result = coverage_error;
      drawError(coverage_error);
      return false;
    }
    zoom = _controller->getZoom();
    source_zoom = zoom > generator.getMaxZoom() ? generator.getMaxZoom() : zoom;
    if (source_zoom < generator.getMinZoom() || source_zoom > MAX_ARCHIVE_ZOOM)
    {
      _last_result = MapGenerator::Result::INVALID_ARGUMENT;
      drawError(_last_result);
      return false;
    }
    return true;
  }

  void MapWidget::onDraw()
  {
    MapController::Coverage coverage;
    uint8_t zoom;
    uint8_t source_zoom;
    uint32_t map_revision;
    if (!prepareFrame(coverage, zoom, source_zoom, map_revision))
      return;

    MapGenerator& generator = _controller->getGenerator();
    clearBuffers();
    if (!psramInit())
    {
      _last_result = MapGenerator::Result::NO_MEMORY;
      log_e("Для відображення мапи потрібна PSRAM");
      drawError(_last_result);
      return;
    }
    const uint32_t terrain_pixels = static_cast<uint32_t>(_width) * _height;
    if (_terrain_buffer_enabled && !_corner_radius && !_is_transparent && _terrain_capacity < terrain_pixels)
    {
      free(_terrain);
      free(_terrain_previous);
      _terrain = static_cast<uint16_t*>(ps_malloc(terrain_pixels * sizeof(uint16_t)));
      _terrain_previous = _terrain ? static_cast<uint16_t*>(ps_malloc(terrain_pixels * sizeof(uint16_t))) : nullptr;
      _terrain_capacity = _terrain ? terrain_pixels : 0;
      _terrain_valid = false;
    }
    _drawing_terrain = _terrain_buffer_enabled && !_corner_radius && !_is_transparent && _terrain && _terrain_capacity >= terrain_pixels;
    if (_drawing_terrain)
      for (uint32_t i = 0; i < terrain_pixels; ++i)
        _terrain[i] = _back_color;

    if (!prepareRequiredBuffers())
      return;

    prepareOptionalBuffers(map_revision);
    const int32_t tile_count = static_cast<int32_t>(1u << source_zoom);
    const float tile_size = TILE_PIXELS * static_cast<float>(1u << (zoom - source_zoom));
    const uint32_t source_tile_size = 1u << (WORLD_SHIFT - source_zoom);
    const uint32_t display_scale = 1u << (WORLD_ZOOM - zoom);
    const uint32_t center_x = _controller->getCenterX();
    const uint32_t center_y = _controller->getCenterY();
    uint16_t layers = 0;
    for (uint8_t i = 0; i < LAYER_COUNT; ++i)
      if (_controller->isLayerVisible(static_cast<MapController::Layer>(i)))
        layers |= static_cast<uint16_t>(1u << i);

    const TerrainReuse terrain_reuse = prepareTerrainReuse(center_x, center_y, display_scale, map_revision, zoom, layers);
    const int32_t dx = terrain_reuse.dx;
    const int32_t dy = terrain_reuse.dy;
    const bool reuse = terrain_reuse.reuse;
    const int32_t origin_x = static_cast<int32_t>(center_x / source_tile_size);
    const int32_t origin_y = static_cast<int32_t>(center_y / source_tile_size);
    const float origin_screen_x = static_cast<float>(getXPos()) + static_cast<float>(_width) * 0.5f - static_cast<float>(center_x % source_tile_size) / display_scale;
    const float origin_screen_y = static_cast<float>(getYPos()) + static_cast<float>(_height) * 0.5f - static_cast<float>(center_y % source_tile_size) / display_scale;
    const int32_t min_x = static_cast<int32_t>(floorf((static_cast<float>(getXPos()) - origin_screen_x) / tile_size));
    const int32_t max_x = static_cast<int32_t>(floorf((static_cast<float>(getXPos()) + _width - 1 - origin_screen_x) / tile_size));
    const int32_t min_y = static_cast<int32_t>(floorf((static_cast<float>(getYPos()) - origin_screen_y) / tile_size));
    const int32_t max_y = static_cast<int32_t>(floorf((static_cast<float>(getYPos()) + _height - 1 - origin_screen_y) / tile_size));
    const int32_t old_min_x = _label_min_tile_x;
    const int32_t old_max_x = _label_max_tile_x;
    const int32_t old_min_y = _label_min_tile_y;
    const int32_t old_max_y = _label_max_tile_y;
    const int32_t new_min_x = origin_x + min_x;
    const int32_t new_max_x = origin_x + max_x;
    const int32_t new_min_y = origin_y + min_y;
    const int32_t new_max_y = origin_y + max_y;
    const LabelCacheView label_view = {new_min_x, new_max_x, new_min_y, new_max_y, origin_x, origin_y,
                                       origin_screen_x, origin_screen_y, tile_size};
    const LabelCacheState label_state = prepareLabelCache(label_view, center_x, center_y, map_revision, zoom, layers);
    bool label_reuse = label_state.reuse;
    const bool label_update = label_state.update;
    const int32_t label_dx = label_state.dx;
    const int32_t label_dy = label_state.dy;

    unsigned long last_yield = millis();
    for (uint8_t pass = PASS_LANDUSE; pass < PASS_COUNT; ++pass)
    {
      if (pass == PASS_PLACE_LABEL && _drawing_terrain)
      {
        _display.drawBitmap(getXPos(), getYPos(), _terrain, _width, _height);
        _drawing_terrain = false;
      }
      if (pass < PASS_PLACE_LABEL && reuse && !dx && !dy)
        continue;
      if (!isPassVisible(pass, zoom))
        continue;

      if (pass >= PASS_PLACE_LABEL && label_reuse)
      {
        for (uint16_t i = 0; i < _cached_label_count; ++i)
        {
          const CachedLabel& label = _cached_labels[i];
          if (label.pass != pass)
            continue;

          drawMapLabel({_label_data + label.geometry_offset, label.geometry_size},
                       {_label_data + label.text_offset, label.text_size}, label.type, label.extent, label.place,
                       label.tile_x + static_cast<float>(label_dx) / display_scale,
                       label.tile_y + static_cast<float>(label_dy) / display_scale, tile_size);
          if (_last_result != MapGenerator::Result::OK)
          {
            _label_cache_valid = false;
            clearBuffers();
            drawError(_last_result);
            return;
          }
          if (millis() - last_yield >= YIELD_INTERVAL)
          {
            delay(1);
            last_yield = millis();
          }
        }
        if (!label_update)
          continue;
      }
      _label_cache_pass = pass;
      for (int32_t iy = min_y; iy <= max_y; ++iy)
      {
        const int32_t y = origin_y + iy;
        if (y < 0 || y >= tile_count)
          continue;
        for (int32_t ix = min_x; ix <= max_x; ++ix)
        {
          if (pass >= PASS_PLACE_LABEL && label_reuse && label_update &&
              origin_x + ix >= old_min_x && origin_x + ix <= old_max_x &&
              y >= old_min_y && y <= old_max_y)
            continue;

          const float screen_x = origin_screen_x + ix * tile_size;
          const float screen_y = origin_screen_y + iy * tile_size;
          if (pass < PASS_PLACE_LABEL && reuse &&
              (screen_x > _terrain_clip_right + 1 || screen_x + tile_size < _terrain_clip_left - 1 ||
               screen_y > _terrain_clip_bottom + 1 || screen_y + tile_size < _terrain_clip_top - 1))
            continue;

          if (millis() - last_yield >= YIELD_INTERVAL)
          {
            delay(1);
            last_yield = millis();
          }
          int32_t x = (origin_x + ix) % tile_count;
          if (x < 0)
            x += tile_count;
          const MapGenerator::Tile* tile = nullptr;
          MapGenerator::Result result = acquireTileWithFallback(source_zoom, static_cast<uint32_t>(x), static_cast<uint32_t>(y), tile);
          if (result == MapGenerator::Result::NO_MEMORY && _cached_labels)
          {
            const bool restart = pass >= PASS_PLACE_LABEL && label_reuse;
            free(_cached_labels);
            free(_label_data);
            _cached_labels = nullptr;
            _label_data = nullptr;
            _label_cache_valid = false;
            _label_cache_collecting = false;
            label_reuse = false;
            if (restart)
            {
              clearBuffers();
              _terrain_buffer_enabled = false;
              _is_changed = true;
              onDraw();
              _terrain_buffer_enabled = true;
              return;
            }
            result = generator.acquireTile(source_zoom, static_cast<uint32_t>(x), static_cast<uint32_t>(y), tile);
          }
          if (result == MapGenerator::Result::NO_MEMORY && _terrain_buffer_enabled && _terrain)
          {
            free(_terrain);
            _terrain = nullptr;
            free(_terrain_previous);
            _terrain_previous = nullptr;
            _terrain_capacity = 0;
            _drawing_terrain = false;
            clearBuffers();
            _terrain_buffer_enabled = false;
            _is_changed = true;
            onDraw();
            _terrain_buffer_enabled = true;
            return;
          }
          if (result == MapGenerator::Result::NOT_FOUND)
            continue;
          if (result != MapGenerator::Result::OK)
          {
            _last_result = result;
            log_e("Помилка завантаження тайла мапи: %u", static_cast<unsigned int>(result));
            clearBuffers();
            drawError(_last_result);
            return;
          }
          _label_current_tile_x = origin_x + ix;
          _label_current_tile_y = y;
          renderTile(*tile, pass, screen_x, screen_y, tile_size);
          generator.releaseTile();
          if (_last_result != MapGenerator::Result::OK)
          {
            log_e("Помилка відображення тайла мапи: %u", static_cast<unsigned int>(_last_result));
            clearBuffers();
            drawError(_last_result);
            return;
          }
          if (millis() - last_yield >= YIELD_INTERVAL)
          {
            delay(1);
            last_yield = millis();
          }
        }
      }
    }
    finishLabelCache(center_x, center_y, map_revision, zoom, layers, new_min_x, new_max_x, new_min_y, new_max_y);
    finishTerrain(center_x, center_y, map_revision, zoom, layers);
    drawOverlays(coverage);
    clearBuffers();
  }

  void MapWidget::worldToScreen(uint32_t world_x, uint32_t world_y, float& x, float& y) const
  {
    const int32_t dx = wrapWorldDelta(static_cast<int32_t>(world_x) - static_cast<int32_t>(_controller->getCenterX()));
    const int32_t dy = static_cast<int32_t>(world_y) - static_cast<int32_t>(_controller->getCenterY());
    const float scale = static_cast<float>(1u << (WORLD_ZOOM - _controller->getZoom()));
    x = getXPos() + static_cast<float>(_width) * 0.5f + static_cast<float>(dx) / scale;
    y = getYPos() + static_cast<float>(_height) * 0.5f + static_cast<float>(dy) / scale;
  }

  bool MapWidget::pointToScreen(const Point& point, int32_t& x, int32_t& y) const
  {
    if (point.x >= WORLD_PIXELS || point.y >= WORLD_PIXELS)
      return false;

    float px = 0.0f, py = 0.0f;
    worldToScreen(point.x, point.y, px, py);
    if (px < getXPos() || px >= getXPos() + _width || py < getYPos() || py >= getYPos() + _height)
      return false;
    x = static_cast<int32_t>(floorf(px));
    y = static_cast<int32_t>(floorf(py));
    int32_t left = 0, right = 0;
    return getRowBounds(y, left, right) && x >= left && x <= right;
  }

  void MapWidget::drawPoints()
  {
    if (!_points || _points->empty())
      return;
    _label_count = 0;
    _display.setFont(font_6x13B);
    _display.setTextSize(1);
    _display.setTextColor(COLOR_BLACK);
    for (const Point& point : *_points)
    {
      int32_t x = 0, y = 0;
      if (!pointToScreen(point, x, y) || point.name.isEmpty() || _label_count >= MAX_LABELS)
        continue;
      int16_t text_x = 0, text_y = 0;
      uint16_t text_width = 0, text_height = 0;
      _display.calcTextBounds(point.name.c_str(), 0, 0, text_x, text_y, text_width, text_height);
      if (!text_width || !text_height)
        continue;
      const int32_t width = static_cast<int32_t>(text_width) + 2;
      const int32_t height = static_cast<int32_t>(text_height) + 3;
      for (uint8_t position = 0; position < 4; ++position)
      {
        const int32_t left = position == 0 ? x + 5 : position == 1 ? x - width - 5 :
                                                                     x - width / 2;
        const int32_t top = position < 2 ? y - height / 2 : position == 2 ? y - height - 5 :
                                                                            y + 5;
        const int32_t right = left + width;
        const int32_t bottom = top + height;
        if (left < getXPos() || top < getYPos() || right > getXPos() + _width || bottom > getYPos() + _height)
          continue;
        int32_t top_left = 0, top_right = 0, bottom_left = 0, bottom_right = 0;
        if (!getRowBounds(top, top_left, top_right) || !getRowBounds(bottom - 1, bottom_left, bottom_right) ||
            left < top_left || left < bottom_left || right - 1 > top_right || right - 1 > bottom_right)
          continue;
        bool overlaps = false;
        for (uint16_t i = 0; i < _label_count; ++i)
        {
          const LabelRect& label = _labels[i];
          if (left < label.right && right > label.left && top < label.bottom && bottom > label.top)
          {
            overlaps = true;
            break;
          }
        }
        if (!overlaps)
        {
          for (const Point& other : *_points)
          {
            if (&other == &point)
              continue;
            int32_t other_x = 0, other_y = 0;
            if (pointToScreen(other, other_x, other_y) && left < other_x + 4 && right > other_x - 3 &&
                top < other_y + 4 && bottom > other_y - 3)
            {
              overlaps = true;
              break;
            }
          }
        }
        if (overlaps)
          continue;
        _labels[_label_count++] = {left, top, right, bottom};
        _display.fillRect(left, top, width, height, COLOR_WHITE);
        _display.setTextBound(getXPos(), getYPos(), _width, _height);
        _display.setCursor(static_cast<int16_t>(left + 1 - text_x), static_cast<int16_t>(top + 1 - text_y));
        _display.print(point.name.c_str());
        _display.resetTextBound();
        _display.drawLine(left + 1, bottom - 2, right - 2, bottom - 2, COLOR_BLACK);
        break;
      }
    }
    for (const Point& point : *_points)
    {
      int32_t x = 0, y = 0;
      if (!pointToScreen(point, x, y))
        continue;
      for (int32_t row = -3; row <= 3; ++row)
      {
        int32_t left = 0, right = 0;
        if (!getRowBounds(y + row, left, right))
          continue;
        const int32_t x0 = x - 3 < left ? left : x - 3;
        const int32_t x1 = x + 3 > right ? right : x + 3;
        if (x0 <= x1)
          _display.fillRect(x0, y + row, x1 - x0 + 1, 1, COLOR_WHITE);
        if (row >= -2 && row <= 2)
        {
          const int32_t inner_x0 = x - 2 < left ? left : x - 2;
          const int32_t inner_x1 = x + 2 > right ? right : x + 2;
          if (inner_x0 <= inner_x1)
            _display.fillRect(inner_x0, y + row, inner_x1 - inner_x0 + 1, 1, COLOR_RED);
        }
      }
    }
  }

  void MapWidget::drawCenterCrosshair()
  {
    const int32_t center_x = getXPos() + _width / 2;
    const int32_t center_y = getYPos() + _height / 2;
    const int32_t left = getXPos();
    const int32_t top = getYPos();
    const int32_t right = left + _width - 1;
    const int32_t bottom = top + _height - 1;
    const int32_t x0 = center_x - 5 < left ? left : center_x - 5;
    const int32_t x1 = center_x + 5 > right ? right : center_x + 5;
    const int32_t y0 = center_y - 5 < top ? top : center_y - 5;
    const int32_t y1 = center_y + 5 > bottom ? bottom : center_y + 5;
    if (center_y > top)
      drawClippedLine(x0, center_y - 1, x1, center_y - 1, COLOR_WHITE);
    if (center_y < bottom)
      drawClippedLine(x0, center_y + 1, x1, center_y + 1, COLOR_WHITE);
    if (center_x > left)
      drawClippedLine(center_x - 1, y0, center_x - 1, y1, COLOR_WHITE);
    if (center_x < right)
      drawClippedLine(center_x + 1, y0, center_x + 1, y1, COLOR_WHITE);
    drawClippedLine(x0, center_y, x1, center_y, COLOR_BLACK);
    drawClippedLine(center_x, y0, center_x, y1, COLOR_BLACK);
  }

  void MapWidget::drawMarker()
  {
    if (!_controller->hasPosition())
      return;
    float px = 0.0f, py = 0.0f;
    worldToScreen(_controller->getPositionX(), _controller->getPositionY(), px, py);
    const int32_t left = getXPos();
    const int32_t top = getYPos();
    const int32_t right = left + _width - 1;
    const int32_t bottom = top + _height - 1;
    if (px + _marker_radius < left || px - _marker_radius > right || py + _marker_radius < top || py - _marker_radius > bottom)
      return;
    const int32_t cx = static_cast<int32_t>(floorf(px));
    const int32_t cy = static_cast<int32_t>(floorf(py));
    const int32_t radius = _marker_radius;
    for (int32_t row = -radius; row <= radius; ++row)
    {
      const int32_t y = cy + row;
      if (y < top || y > bottom)
        continue;
      int32_t row_left = 0, row_right = 0;
      if (!getRowBounds(y, row_left, row_right))
        continue;
      const int32_t span = static_cast<int32_t>(sqrtf(static_cast<float>(radius * radius - row * row)));
      const int32_t x0 = cx - span < row_left ? row_left : cx - span;
      const int32_t x1 = cx + span > row_right ? row_right : cx + span;
      if (x0 <= x1)
        _display.fillRect(x0, y, x1 - x0 + 1, 1, COLOR_WHITE);
      const int32_t inner = radius - 1;
      if (inner > 0 && row >= -inner && row <= inner)
      {
        const int32_t inner_span = static_cast<int32_t>(sqrtf(static_cast<float>(inner * inner - row * row)));
        const int32_t inner_x0 = cx - inner_span < row_left ? row_left : cx - inner_span;
        const int32_t inner_x1 = cx + inner_span > row_right ? row_right : cx + inner_span;
        if (inner_x0 <= inner_x1)
          _display.fillRect(inner_x0, y, inner_x1 - inner_x0 + 1, 1, POSITION_MARKER_COLOR);
      }
    }
  }

  void MapWidget::drawMessage(const char* text)
  {
    const uint16_t inset = _corner_radius;
    if (_width <= inset * 2u)
      return;
    _display.setFont(_font);
    _display.setTextSize(_text_size);
    _display.setTextColor(COLOR_BLACK);
    _display.setTextBound(getXPos() + inset, getYPos(), _width - inset * 2u, _height);
    _display.setTextWrap(true);
    _display.setCursor(getXPos() + inset, getYPos() + _height / 2);
    _display.print(text);
    _display.setTextWrap(false);
    _display.resetTextBound();
  }

  void MapWidget::drawError(MapGenerator::Result result)
  {
    if (result == MapGenerator::Result::NO_MEMORY)
      drawMessage(NO_MEMORY_MESSAGE);
    else if (result == MapGenerator::Result::NOT_OPEN)
      drawMessage(NOT_OPEN_MESSAGE);
    else if (result == MapGenerator::Result::UNSUPPORTED || result == MapGenerator::Result::TOO_LARGE)
      drawMessage(UNSUPPORTED_MESSAGE);
    else
      drawMessage(READ_ERROR_MESSAGE);
  }

  void MapWidget::drawAttribution()
  {
    const uint16_t inset = _corner_radius;
    if (_width <= inset * 2u)
      return;
    const uint16_t text_area_width = _width - inset * 2u;
    const char* text = ATTRIBUTION_TEXT;
    _display.setFont(_font);
    _display.setTextSize(_text_size);
    _display.setTextColor(COLOR_BLACK);
    int16_t x_offset = 0, y_offset = 0;
    uint16_t text_width = 0, text_height = 0;
    _display.calcTextBounds(text, 0, 0, x_offset, y_offset, text_width, text_height);
    if (!text_height || !_width || !_height)
      return;
    const uint32_t lines = (static_cast<uint32_t>(text_width) + text_area_width - 1u) / text_area_width + 1u;
    const uint32_t requested_height = lines * text_height + 2u;
    const uint16_t area_height = requested_height > _height ? _height : static_cast<uint16_t>(requested_height);
    const int32_t top = static_cast<int32_t>(getYPos()) + _height - area_height;
    const int32_t cursor_y = top - y_offset;
    if (cursor_y < INT16_MIN || cursor_y > INT16_MAX)
      return;
    _display.setTextBound(getXPos() + inset, top, text_area_width, area_height);
    _display.setTextWrap(true);
    _display.setCursor(getXPos() + inset, static_cast<int16_t>(cursor_y));
    _display.print(text);
    _display.setTextWrap(false);
    _display.resetTextBound();
  }

  bool MapWidget::getRowBounds(int32_t y, int32_t& left, int32_t& right) const
  {
    const int32_t top = getYPos();
    const int32_t row = y - top;
    if (row < 0 || row >= _height || !_width)
      return false;
    left = getXPos();
    right = left + _width - 1;
    const int32_t radius = _corner_radius;
    if (!radius)
      return true;
    float distance = 0.0f;
    if (row < radius)
      distance = static_cast<float>(radius - row) - 0.5f;
    else if (row >= static_cast<int32_t>(_height) - radius)
      distance = static_cast<float>(row - (static_cast<int32_t>(_height) - radius)) + 0.5f;
    else
      return true;
    const float radius_f = static_cast<float>(radius);
    const float inside = fmaxf(0.0f, radius_f * radius_f - distance * distance);
    const int32_t inset = static_cast<int32_t>(ceilf(radius_f - sqrtf(inside) - 0.5f));
    left += inset;
    right -= inset;
    return left <= right;
  }

  void MapWidget::drawClippedLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color)
  {
    if (_drawing_terrain)
    {
      drawTerrainLine(x0, y0, x1, y1, color);
      return;
    }
    if (!_corner_radius)
    {
      _display.drawLine(x0, y0, x1, y1, color);
      return;
    }
    int32_t x = x0, y = y0;
    const int32_t dx = abs(static_cast<int32_t>(x1) - x0);
    const int32_t dy = -abs(static_cast<int32_t>(y1) - y0);
    const int32_t step_x = x0 < x1 ? 1 : -1;
    const int32_t step_y = y0 < y1 ? 1 : -1;
    int32_t error = dx + dy;
    while (true)
    {
      int32_t left = 0, right = 0;
      if (getRowBounds(y, left, right) && x >= left && x <= right)
        _display.drawPixel(static_cast<int16_t>(x), static_cast<int16_t>(y), color);
      if (x == x1 && y == y1)
        break;
      const int32_t twice_error = error * 2;
      if (twice_error >= dy)
      {
        error += dy;
        x += step_x;
      }
      if (twice_error <= dx)
      {
        error += dx;
        y += step_y;
      }
    }
  }

  void MapWidget::drawTerrainLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color)
  {
    if ((x0 < _terrain_clip_left && x1 < _terrain_clip_left) ||
        (x0 > _terrain_clip_right && x1 > _terrain_clip_right) ||
        (y0 < _terrain_clip_top && y1 < _terrain_clip_top) ||
        (y0 > _terrain_clip_bottom && y1 > _terrain_clip_bottom))
      return;

    int32_t x = x0, y = y0;
    const int32_t dx = abs(static_cast<int32_t>(x1) - x0);
    const int32_t dy = -abs(static_cast<int32_t>(y1) - y0);
    const int32_t step_x = x0 < x1 ? 1 : -1;
    const int32_t step_y = y0 < y1 ? 1 : -1;
    int32_t error = dx + dy;
    while (true)
    {
      if (x >= _terrain_clip_left && x <= _terrain_clip_right && y >= _terrain_clip_top && y <= _terrain_clip_bottom)
        _terrain[static_cast<uint32_t>(y - getYPos()) * _width + x - getXPos()] = color;
      if (x == x1 && y == y1)
        break;

      const int32_t twice_error = error * 2;
      if (twice_error >= dy)
      {
        error += dy;
        x += step_x;
      }
      if (twice_error <= dx)
      {
        error += dx;
        y += step_y;
      }
    }
  }

  void MapWidget::fillTerrainSpan(int32_t x, int32_t y, int32_t width, uint16_t color)
  {
    if (!_drawing_terrain)
    {
      _display.fillRect(x, y, width, 1, color);
      return;
    }
    uint16_t* pixels = _terrain + static_cast<uint32_t>(y - getYPos()) * _width + x - getXPos();
    for (int32_t i = 0; i < width; ++i)
      pixels[i] = color;
  }

  void MapWidget::fillPolygonRow(int32_t row, int32_t left, int32_t right, uint32_t count, uint16_t color)
  {
    for (uint32_t i = 0; i + 1 < count; i += 2)
    {
      const float clipped_left = fmaxf(static_cast<float>(left), _intersections[i] - 0.5f);
      const float clipped_right = fminf(static_cast<float>(right + 1), _intersections[i + 1] - 0.5f);
      if (clipped_right <= clipped_left)
        continue;

      const int32_t x0 = static_cast<int32_t>(ceilf(clipped_left));
      const int32_t x1 = static_cast<int32_t>(ceilf(clipped_right));
      if (x1 > x0)
        fillTerrainSpan(x0, row, x1 - x0, color);
    }
  }

  void MapWidget::renderTile(const MapGenerator::Tile& tile, uint8_t pass, float tile_x, float tile_y, float tile_size)
  {
    MapVectorTile vector_tile({tile.data, tile.size});
    MapVectorTile::Layer layer;
    size_t layer_pos = 0;
    MapVectorTile::Status status = MapVectorTile::Status::END;
    TileLayerCache* cache = nullptr;
    LayerCacheEntry* entries = nullptr;
    bool cache_hit = false;
    bool cache_writable = false;
    uint8_t layer_count = 0;
    if (_layer_cache)
    {
      const uint32_t slot = (tile.x * 2654435761u ^ tile.y * 2246822519u ^ tile.zoom) % LAYER_CACHE_TILES;
      cache = &_layer_cache[slot];
      entries = _layer_entries + slot * LAYER_CACHE_LAYERS;
      cache_hit = cache->valid && cache->x == tile.x && cache->y == tile.y && cache->zoom == tile.zoom;
      if (!cache_hit)
      {
        cache->valid = false;
        cache->x = static_cast<uint16_t>(tile.x);
        cache->y = static_cast<uint16_t>(tile.y);
        cache->zoom = tile.zoom;
        cache_writable = true;
      }
    }
    while (true)
    {
      if (cache_hit)
      {
        if (layer_count == cache->layer_count)
        {
          status = MapVectorTile::Status::END;
          break;
        }
        const LayerCacheEntry& entry = entries[layer_count++];
        layer = MapVectorTile::Layer{};
        layer.data = {tile.data + entry.data_offset, entry.data_size};
        layer.name = {tile.data + entry.name_offset, entry.name_size};
        layer.keys_pos = entry.keys_pos;
        layer.values_pos = entry.values_pos;
        layer.extent = entry.extent;
        layer.has_keys = entry.has_keys;
        layer.has_values = entry.has_values;
      }
      else
      {
        status = vector_tile.nextLayer(layer_pos, layer);
        if (status != MapVectorTile::Status::OK)
        {
          if (status == MapVectorTile::Status::END && cache_writable)
          {
            cache->layer_count = layer_count;
            cache->valid = true;
          }
          break;
        }
        if (cache_writable)
        {
          if (layer_count == LAYER_CACHE_LAYERS)
            cache_writable = false;
          else
          {
            entries[layer_count++] = {static_cast<uint32_t>(layer.data.data - tile.data), static_cast<uint32_t>(layer.data.size),
                                      static_cast<uint32_t>(layer.name.data - tile.data), static_cast<uint32_t>(layer.name.size),
                                      static_cast<uint32_t>(layer.keys_pos), static_cast<uint32_t>(layer.values_pos), layer.extent,
                                      layer.has_keys, layer.has_values};
          }
        }
      }
      bool selected = false;
      switch (pass)
      {
        case PASS_LANDUSE:
          selected = MapVectorTile::equals(layer.name, LAYER_LANDUSE);
          break;
        case PASS_WATER:
          selected = MapVectorTile::equals(layer.name, LAYER_WATER);
          break;
        case PASS_WATERWAY:
          selected = MapVectorTile::equals(layer.name, LAYER_WATERWAY);
          break;
        case PASS_BOUNDARY:
          selected = MapVectorTile::equals(layer.name, LAYER_BOUNDARY);
          break;
        case PASS_RAILWAY:
          selected = MapVectorTile::equals(layer.name, LAYER_RAILWAY);
          break;
        case PASS_ROAD_MINOR:
        case PASS_ROAD_STREET:
        case PASS_ROAD_SECONDARY:
        case PASS_ROAD_PRIMARY:
          selected = MapVectorTile::equals(layer.name, LAYER_ROAD);
          break;
        case PASS_BUILDING:
          selected = MapVectorTile::equals(layer.name, LAYER_BUILDING);
          break;
        case PASS_PLACE_LABEL:
          selected = MapVectorTile::equals(layer.name, LAYER_PLACE);
          break;
        case PASS_ROAD_LABEL:
          selected = MapVectorTile::equals(layer.name, LAYER_ROAD);
          break;
        case PASS_HOUSE_NUMBER_LABEL:
          selected = MapVectorTile::equals(layer.name, LAYER_BUILDING) || MapVectorTile::equals(layer.name, LAYER_HOUSENUMBER);
          break;
      }
      if (!selected)
        continue;
      if (_value_index && ((pass >= PASS_ROAD_MINOR && pass <= PASS_ROAD_PRIMARY) || pass >= PASS_PLACE_LABEL))
        MapVectorTile::indexValues(layer, _value_index, VALUE_INDEX_CAPACITY);
      size_t feature_pos = 0;
      MapVectorTile::Feature feature;
      while ((status = MapVectorTile::nextFeature(layer, feature_pos, feature)) == MapVectorTile::Status::OK)
      {
        renderFeature(tile, layer, feature, pass, tile_x, tile_y, tile_size);
        if (_last_result != MapGenerator::Result::OK)
          return;
      }
      if (status == MapVectorTile::Status::INVALID)
      {
        _last_result = MapGenerator::Result::INVALID_ARCHIVE;
        return;
      }
    }
    if (status == MapVectorTile::Status::INVALID)
      _last_result = MapGenerator::Result::INVALID_ARCHIVE;
  }

  void MapWidget::renderFeature(const MapGenerator::Tile& tile, const MapVectorTile::Layer& layer, const MapVectorTile::Feature& feature, uint8_t pass, float tile_x, float tile_y, float tile_size)
  {
    if (pass >= PASS_PLACE_LABEL)
    {
      if (pass < PASS_HOUSE_NUMBER_LABEL || _controller->getZoom() >= MIN_HOUSE_NUMBER_ZOOM)
        renderLabel(layer, feature, tile_x, tile_y, tile_size, pass < PASS_HOUSE_NUMBER_LABEL ? ATTRIBUTE_NAME : ATTRIBUTE_NUMBER);
      return;
    }
    if ((pass == PASS_LANDUSE || pass == PASS_WATER || pass == PASS_BUILDING) && feature.type == 3)
    {
      BuildingBoundsCacheEntry* bounds = nullptr;
      if (pass == PASS_BUILDING && _building_bounds)
      {
        const uint32_t geometry_offset = static_cast<uint32_t>(feature.geometry.data - tile.data);
        const uint32_t index = (geometry_offset * 2654435761u ^ tile.x * 2246822519u ^
                                tile.y * 3266489917u ^ tile.zoom) %
            BUILDING_BOUNDS_CACHE_SIZE;
        bounds = &_building_bounds[index];
        const bool hit = bounds->valid && bounds->geometry_offset == geometry_offset &&
            bounds->tile_x == tile.x && bounds->tile_y == tile.y && bounds->zoom == tile.zoom;
        if (hit)
        {
          if (_terrain_strip && _drawing_terrain && tile_size <= 4096.0f && layer.extent >= 256 &&
              bounds->min_x >= -32768 && bounds->max_x <= 32768 &&
              bounds->min_y >= -32768 && bounds->max_y <= 32768)
          {
            const float scale = tile_size / static_cast<float>(layer.extent);
            if (tile_x + static_cast<float>(bounds->max_x) * scale < _terrain_clip_left - 4 ||
                tile_x + static_cast<float>(bounds->min_x) * scale > _terrain_clip_right + 4 ||
                tile_y + static_cast<float>(bounds->max_y) * scale < _terrain_clip_top - 4 ||
                tile_y + static_cast<float>(bounds->min_y) * scale > _terrain_clip_bottom + 4)
              return;
          }
          bounds = nullptr;
        }
        else
        {
          bounds->valid = false;
          bounds->geometry_offset = geometry_offset;
          bounds->tile_x = static_cast<uint16_t>(tile.x);
          bounds->tile_y = static_cast<uint16_t>(tile.y);
          bounds->zoom = tile.zoom;
        }
      }
      const uint16_t color = pass == PASS_LANDUSE ? LANDUSE_COLOR : pass == PASS_WATER ? WATER_COLOR :
                                                                                         BUILDING_COLOR;
      renderPolygon(layer, feature, tile_x, tile_y, tile_size, color, bounds);
    }
    else if (feature.type == 2)
    {
      RoadBoundsCacheEntry* bounds = nullptr;
      bool bounds_hit = false;
      uint16_t color = pass == PASS_WATERWAY ? WATERWAY_COLOR : pass == PASS_BOUNDARY ? BOUNDARY_COLOR :
          pass == PASS_RAILWAY                                                        ? RAILWAY_COLOR :
                                                                                        COLOR_WHITE;
      uint8_t thickness = 1;
      if (pass >= PASS_ROAD_MINOR && pass <= PASS_ROAD_PRIMARY)
      {
        const uint32_t geometry_offset = static_cast<uint32_t>(feature.geometry.data - tile.data);
        if (_road_bounds)
        {
          const uint32_t bounds_index = (geometry_offset * 2654435761u ^ tile.x * 2246822519u ^
                                         tile.y * 3266489917u ^ tile.zoom) %
              ROAD_BOUNDS_CACHE_SIZE;
          bounds = &_road_bounds[bounds_index];
          bounds_hit = bounds->valid && bounds->geometry_offset == geometry_offset &&
              bounds->tile_x == tile.x && bounds->tile_y == tile.y && bounds->zoom == tile.zoom;
          if (bounds_hit && _terrain_strip && _drawing_terrain && tile_size <= 4096.0f && layer.extent >= 256 &&
              bounds->min_x >= -32768 && bounds->max_x <= 32768 &&
              bounds->min_y >= -32768 && bounds->max_y <= 32768)
          {
            const float scale = tile_size / static_cast<float>(layer.extent);
            if (tile_x + static_cast<float>(bounds->max_x) * scale < _terrain_clip_left - 4 ||
                tile_x + static_cast<float>(bounds->min_x) * scale > _terrain_clip_right + 4 ||
                tile_y + static_cast<float>(bounds->max_y) * scale < _terrain_clip_top - 4 ||
                tile_y + static_cast<float>(bounds->min_y) * scale > _terrain_clip_bottom + 4)
              return;
          }
        }
        const uint32_t cache_index = (geometry_offset * 2654435761u ^ tile.x * 2246822519u ^ tile.y * 3266489917u) % ROAD_CLASS_CACHE_SIZE;
        RoadClassCacheEntry* cache_entry = _road_classes ? &_road_classes[cache_index] : nullptr;
        RoadClass road_class = RoadClass::OTHER;
        if (cache_entry && cache_entry->valid && cache_entry->geometry_offset == geometry_offset &&
            cache_entry->tile_x == tile.x && cache_entry->tile_y == tile.y)
        {
          road_class = static_cast<RoadClass>(cache_entry->road_class);
        }
        else
        {
          MapVectorTile::Slice class_name;
          const MapVectorTile::Status status = MapVectorTile::getString(layer, feature, ATTRIBUTE_CLASS, class_name);
          if (status == MapVectorTile::Status::INVALID)
          {
            _last_result = MapGenerator::Result::INVALID_ARCHIVE;
            return;
          }
          if (status == MapVectorTile::Status::OK)
          {
            if (MapVectorTile::equals(class_name, ROAD_MOTORWAY) || MapVectorTile::equals(class_name, ROAD_PRIMARY))
              road_class = RoadClass::PRIMARY;
            else if (MapVectorTile::equals(class_name, ROAD_SECONDARY) || MapVectorTile::equals(class_name, ROAD_TERTIARY))
              road_class = RoadClass::SECONDARY;
            else if (MapVectorTile::equals(class_name, ROAD_STREET))
              road_class = RoadClass::STREET;
            else if (MapVectorTile::equals(class_name, ROAD_MINOR))
              road_class = RoadClass::MINOR;
          }
          if (cache_entry)
            *cache_entry = {geometry_offset, static_cast<uint16_t>(tile.x), static_cast<uint16_t>(tile.y), static_cast<uint8_t>(road_class), true};
        }
        uint8_t road_pass = PASS_ROAD_MINOR;
        if (road_class == RoadClass::PRIMARY)
        {
          road_pass = PASS_ROAD_PRIMARY;
          color = PRIMARY_ROAD_COLOR;
          thickness = _controller->getZoom() >= 12 ? 3 : _controller->getZoom() >= 8 ? 2 :
                                                                                       1;
        }
        else if (road_class == RoadClass::SECONDARY)
        {
          road_pass = PASS_ROAD_SECONDARY;
          color = SECONDARY_ROAD_COLOR;
          thickness = _controller->getZoom() >= 13 ? 3 : _controller->getZoom() >= 10 ? 2 :
                                                                                        1;
        }
        else if (road_class == RoadClass::STREET)
        {
          road_pass = PASS_ROAD_STREET;
          thickness = _controller->getZoom() >= 16 ? 3 : _controller->getZoom() >= 14 ? 2 :
                                                                                        1;
        }
        else if (road_class == RoadClass::MINOR)
        {
          color = MINOR_ROAD_COLOR;
          thickness = _controller->getZoom() >= 17 ? 2 : 1;
        }
        if (pass != road_pass)
          return;

        if (bounds && !bounds_hit)
        {
          bounds->valid = false;
          bounds->geometry_offset = geometry_offset;
          bounds->tile_x = static_cast<uint16_t>(tile.x);
          bounds->tile_y = static_cast<uint16_t>(tile.y);
          bounds->zoom = tile.zoom;
        }
      }
      renderLine(layer, feature, tile_x, tile_y, tile_size, color, thickness, bounds_hit ? nullptr : bounds);
    }
  }

  void MapWidget::renderLine(const MapVectorTile::Layer& layer, const MapVectorTile::Feature& feature, float tile_x, float tile_y, float tile_size, uint16_t color, uint8_t thickness, RoadBoundsCacheEntry* bounds)
  {
    MapVectorTile::Geometry geometry(feature.geometry);
    MapVectorTile::Geometry::Command command;
    int32_t x = 0, y = 0;
    int32_t min_x = INT32_MAX, min_y = INT32_MAX, max_x = INT32_MIN, max_y = INT32_MIN;
    float previous_x = 0.0f, previous_y = 0.0f;
    bool has_previous = false;
    const float scale = tile_size / static_cast<float>(layer.extent);
    const float left = fmaxf(getXPos(), tile_x);
    const float top = fmaxf(getYPos(), tile_y);
    const float right = fminf(getXPos() + _width - 1, tile_x + tile_size - 1);
    const float bottom = fminf(getYPos() + _height - 1, tile_y + tile_size - 1);
    if (left > right || top > bottom)
      return;
    MapVectorTile::Status status;
    unsigned long last_yield = millis();
    uint32_t geometry_steps = 0;
    while ((status = geometry.next(command, x, y)) == MapVectorTile::Status::OK)
    {
      if ((++geometry_steps & 255u) == 0 && millis() - last_yield >= YIELD_INTERVAL)
      {
        delay(1);
        last_yield = millis();
      }
      if (bounds && command != MapVectorTile::Geometry::Command::CLOSE_PATH)
      {
        if (x < min_x)
          min_x = x;
        if (x > max_x)
          max_x = x;
        if (y < min_y)
          min_y = y;
        if (y > max_y)
          max_y = y;
      }
      const float current_x = tile_x + static_cast<float>(x) * scale;
      const float current_y = tile_y + static_cast<float>(y) * scale;
      if (command == MapVectorTile::Geometry::Command::LINE_TO && has_previous)
      {
        const float dx = current_x - previous_x;
        const float dy = current_y - previous_y;
        const bool horizontal = fabsf(dx) >= fabsf(dy);
        const int32_t first_offset = -static_cast<int32_t>((thickness - 1u) / 2u);
        for (uint8_t line = 0; line < thickness; ++line)
        {
          const float offset = static_cast<float>(first_offset + line);
          const float x0 = previous_x + (horizontal ? 0.0f : offset);
          const float y0 = previous_y + (horizontal ? offset : 0.0f);
          const float x1 = x0 + dx;
          const float y1 = y0 + dy;
          if (x0 >= left && x0 <= right && y0 >= top && y0 <= bottom &&
              x1 >= left && x1 <= right && y1 >= top && y1 <= bottom)
          {
            drawClippedLine(static_cast<int16_t>(x0), static_cast<int16_t>(y0),
                            static_cast<int16_t>(x1), static_cast<int16_t>(y1), color);
            continue;
          }
          float low = 0.0f, high = 1.0f;
          const float p[] = {-dx, dx, -dy, dy};
          const float q[] = {x0 - left, right - x0, y0 - top, bottom - y0};
          bool visible = true;
          for (uint8_t i = 0; i < 4 && visible; ++i)
          {
            if (p[i] == 0.0f)
              visible = q[i] >= 0.0f;
            else
            {
              const float ratio = q[i] / p[i];
              if (p[i] < 0.0f)
                low = fmaxf(low, ratio);
              else
                high = fminf(high, ratio);
              visible = low <= high;
            }
          }
          if (visible)
          {
            const float clipped_x0 = fmaxf(left, fminf(right, x0 + low * dx));
            const float clipped_y0 = fmaxf(top, fminf(bottom, y0 + low * dy));
            const float clipped_x1 = fmaxf(left, fminf(right, x0 + high * dx));
            const float clipped_y1 = fmaxf(top, fminf(bottom, y0 + high * dy));
            drawClippedLine(static_cast<int16_t>(clipped_x0), static_cast<int16_t>(clipped_y0),
                            static_cast<int16_t>(clipped_x1), static_cast<int16_t>(clipped_y1), color);
          }
        }
      }
      previous_x = current_x;
      previous_y = current_y;
      has_previous = command != MapVectorTile::Geometry::Command::CLOSE_PATH;
    }
    if (status == MapVectorTile::Status::INVALID)
      _last_result = MapGenerator::Result::INVALID_ARCHIVE;
    else if (bounds && min_x <= max_x && min_y <= max_y)
    {
      bounds->min_x = min_x;
      bounds->min_y = min_y;
      bounds->max_x = max_x;
      bounds->max_y = max_y;
      bounds->valid = true;
    }
  }

  void MapWidget::renderPolygon(const MapVectorTile::Layer& layer, const MapVectorTile::Feature& feature, float tile_x, float tile_y, float tile_size, uint16_t color, BuildingBoundsCacheEntry* bounds)
  {
    const float scale = tile_size / static_cast<float>(layer.extent);
    const int32_t left = static_cast<int32_t>(fmaxf(_drawing_terrain ? _terrain_clip_left : getXPos(), ceilf(tile_x - 0.5f)));
    const int32_t top = static_cast<int32_t>(fmaxf(_drawing_terrain ? _terrain_clip_top : getYPos(), ceilf(tile_y - 0.5f)));
    const int32_t right = static_cast<int32_t>(fminf(_drawing_terrain ? _terrain_clip_right : getXPos() + _width - 1, ceilf(tile_x + tile_size - 0.5f) - 1.0f));
    const int32_t bottom = static_cast<int32_t>(fminf(_drawing_terrain ? _terrain_clip_bottom : getYPos() + _height - 1, ceilf(tile_y + tile_size - 0.5f) - 1.0f));
    if (left > right || top > bottom)
      return;
    MapVectorTile::Geometry bounds_geometry(feature.geometry);
    MapVectorTile::Geometry::Command bounds_command;
    int32_t bounds_x = 0, bounds_y = 0;
    int32_t min_x = INT32_MAX, max_x = INT32_MIN, min_y = INT32_MAX, max_y = INT32_MIN;
    float first_x = 0.0f, first_y = 0.0f, previous_x = 0.0f, previous_y = 0.0f;
    bool active = false;
    bool cache_edges = _polygon_edges != nullptr;
    uint32_t edge_count = 0;
    MapVectorTile::Status bounds_status;
    unsigned long last_yield = millis();
    uint32_t geometry_steps = 0;
    while ((bounds_status = bounds_geometry.next(bounds_command, bounds_x, bounds_y)) == MapVectorTile::Status::OK)
    {
      if ((++geometry_steps & 255u) == 0 && millis() - last_yield >= YIELD_INTERVAL)
      {
        delay(1);
        last_yield = millis();
      }
      float px = tile_x + static_cast<float>(bounds_x) * scale;
      float py = tile_y + static_cast<float>(bounds_y) * scale;
      if (bounds_command != MapVectorTile::Geometry::Command::CLOSE_PATH)
      {
        if (bounds_x < min_x)
          min_x = bounds_x;
        if (bounds_x > max_x)
          max_x = bounds_x;
        if (bounds_y < min_y)
          min_y = bounds_y;
        if (bounds_y > max_y)
          max_y = bounds_y;
      }
      if (bounds_command == MapVectorTile::Geometry::Command::MOVE_TO)
      {
        first_x = px;
        first_y = py;
        active = true;
      }
      else if (active)
      {
        if (bounds_command == MapVectorTile::Geometry::Command::CLOSE_PATH)
        {
          px = first_x;
          py = first_y;
        }
        if (cache_edges && previous_y != py)
        {
          if (edge_count == MAX_POLYGON_EDGES)
            cache_edges = false;
          else
            _polygon_edges[edge_count++] = {previous_x, previous_y, px, py};
        }
        if (bounds_command == MapVectorTile::Geometry::Command::CLOSE_PATH)
          active = false;
      }
      previous_x = px;
      previous_y = py;
    }
    if (bounds_status == MapVectorTile::Status::INVALID)
    {
      _last_result = MapGenerator::Result::INVALID_ARCHIVE;
      return;
    }
    if (min_x > max_x || min_y > max_y)
      return;
    if (bounds)
    {
      bounds->min_x = min_x;
      bounds->min_y = min_y;
      bounds->max_x = max_x;
      bounds->max_y = max_y;
      bounds->valid = true;
    }
    const float screen_min_x = tile_x + static_cast<float>(min_x) * scale;
    const float screen_max_x = tile_x + static_cast<float>(max_x) * scale;
    const float screen_min_y = tile_y + static_cast<float>(min_y) * scale;
    const float screen_max_y = tile_y + static_cast<float>(max_y) * scale;
    if (screen_max_x < left || screen_min_x > right || screen_max_y < top || screen_min_y > bottom)
      return;
    float* intersections = _intersections;
    const int32_t first_row = static_cast<int32_t>(fmaxf(static_cast<float>(top), floorf(screen_min_y)));
    const int32_t last_row = static_cast<int32_t>(fminf(static_cast<float>(bottom), ceilf(screen_max_y)));
    for (int32_t row = first_row; row <= last_row; ++row)
    {
      int32_t row_left = 0, row_right = 0;
      if (!getRowBounds(row, row_left, row_right))
        continue;
      if (row_left < left)
        row_left = left;
      if (row_right > right)
        row_right = right;
      if (row_left > row_right)
        continue;
      if (cache_edges)
      {
        uint32_t count = 0;
        const float scan = static_cast<float>(row) + 0.5f;
        for (uint32_t edge_index = 0; edge_index < edge_count; ++edge_index)
        {
          const PolygonEdge& edge = _polygon_edges[edge_index];
          if ((edge.y0 <= scan && edge.y1 > scan) || (edge.y1 <= scan && edge.y0 > scan))
          {
            if (count == MAX_INTERSECTIONS)
            {
              _last_result = MapGenerator::Result::TOO_LARGE;
              break;
            }
            const float intersection = edge.x0 + (scan - edge.y0) * (edge.x1 - edge.x0) / (edge.y1 - edge.y0);
            uint32_t index = count++;
            while (index && intersections[index - 1] > intersection)
            {
              intersections[index] = intersections[index - 1];
              --index;
            }
            intersections[index] = intersection;
          }
        }
        if (_last_result != MapGenerator::Result::OK)
          break;
        fillPolygonRow(row, row_left, row_right, count, color);
        if (millis() - last_yield >= YIELD_INTERVAL)
        {
          delay(1);
          last_yield = millis();
        }
        continue;
      }
      MapVectorTile::Geometry geometry(feature.geometry);
      MapVectorTile::Geometry::Command command;
      int32_t x = 0, y = 0;
      float first_x = 0.0f, first_y = 0.0f, previous_x = 0.0f, previous_y = 0.0f;
      bool active = false;
      uint32_t count = 0;
      const float scan = static_cast<float>(row) + 0.5f;
      MapVectorTile::Status status;
      while ((status = geometry.next(command, x, y)) == MapVectorTile::Status::OK)
      {
        if ((++geometry_steps & 255u) == 0 && millis() - last_yield >= YIELD_INTERVAL)
        {
          delay(1);
          last_yield = millis();
        }
        float current_x = tile_x + static_cast<float>(x) * scale;
        float current_y = tile_y + static_cast<float>(y) * scale;
        if (command == MapVectorTile::Geometry::Command::MOVE_TO)
        {
          first_x = current_x;
          first_y = current_y;
          active = true;
        }
        else if (active)
        {
          if (command == MapVectorTile::Geometry::Command::CLOSE_PATH)
          {
            current_x = first_x;
            current_y = first_y;
          }
          if ((previous_y <= scan && current_y > scan) || (current_y <= scan && previous_y > scan))
          {
            if (count == MAX_INTERSECTIONS)
            {
              _last_result = MapGenerator::Result::TOO_LARGE;
              break;
            }
            const float intersection = previous_x + (scan - previous_y) * (current_x - previous_x) / (current_y - previous_y);
            uint32_t index = count++;
            while (index && intersections[index - 1] > intersection)
            {
              intersections[index] = intersections[index - 1];
              --index;
            }
            intersections[index] = intersection;
          }
          if (command == MapVectorTile::Geometry::Command::CLOSE_PATH)
            active = false;
        }
        previous_x = current_x;
        previous_y = current_y;
      }
      if (status == MapVectorTile::Status::INVALID)
        _last_result = MapGenerator::Result::INVALID_ARCHIVE;
      if (_last_result != MapGenerator::Result::OK)
        break;
      fillPolygonRow(row, row_left, row_right, count, color);
      if (millis() - last_yield >= YIELD_INTERVAL)
      {
        delay(1);
        last_yield = millis();
      }
    }
  }

  void MapWidget::renderLabel(const MapVectorTile::Layer& layer, const MapVectorTile::Feature& feature, float tile_x, float tile_y, float tile_size, const char* key)
  {
    MapVectorTile::Slice value;
    const MapVectorTile::Status value_status = MapVectorTile::getString(layer, feature, key, value);
    if (value_status == MapVectorTile::Status::INVALID)
    {
      _last_result = MapGenerator::Result::INVALID_ARCHIVE;
      return;
    }
    if (value_status != MapVectorTile::Status::OK || !value.size)
      return;
    const bool place = MapVectorTile::equals(layer.name, LAYER_PLACE);
    if (_label_cache_collecting)
    {
      size_t text_size = value.size < 127 ? value.size : 127;
      if (text_size < value.size)
        while (text_size && (value.data[text_size] & 0xc0) == 0x80)
          --text_size;

      if (_cached_label_count == MAX_CACHED_LABELS || feature.geometry.size > LABEL_CACHE_BYTES - _label_data_size ||
          text_size > LABEL_CACHE_BYTES - _label_data_size - feature.geometry.size)
      {
        _label_cache_collecting = false;
        _label_cache_valid = false;
      }
      else
      {
        CachedLabel& label = _cached_labels[_cached_label_count++];
        label.tile_x = tile_x;
        label.tile_y = tile_y;
        label.tile_index_x = _label_current_tile_x;
        label.tile_index_y = _label_current_tile_y;
        label.extent = layer.extent;
        label.type = feature.type;
        label.pass = _label_cache_pass;
        label.place = place;
        label.geometry_offset = _label_data_size;
        label.geometry_size = feature.geometry.size;
        if (feature.geometry.size)
          memcpy(_label_data + _label_data_size, feature.geometry.data, feature.geometry.size);
        _label_data_size += feature.geometry.size;
        label.text_offset = _label_data_size;
        label.text_size = static_cast<uint16_t>(text_size);
        if (text_size)
          memcpy(_label_data + _label_data_size, value.data, text_size);
        _label_data_size += text_size;
      }
    }
    drawMapLabel(feature.geometry, value, feature.type, layer.extent, place, tile_x, tile_y, tile_size);
  }

  void MapWidget::drawMapLabel(MapVectorTile::Slice geometry_data,
                               MapVectorTile::Slice value,
                               uint32_t type,
                               uint32_t extent,
                               bool place,
                               float tile_x,
                               float tile_y,
                               float tile_size)
  {
    MapVectorTile::Geometry geometry(geometry_data);
    MapVectorTile::Geometry::Command command;
    int32_t x = 0, y = 0;
    if (geometry.next(command, x, y) != MapVectorTile::Status::OK || command != MapVectorTile::Geometry::Command::MOVE_TO)
    {
      _last_result = MapGenerator::Result::INVALID_ARCHIVE;
      return;
    }
    const float scale = tile_size / static_cast<float>(extent);
    float px = tile_x + static_cast<float>(x) * scale;
    float py = tile_y + static_cast<float>(y) * scale;
    float min_x = px, max_x = px, min_y = py, max_y = py;
    bool found_visible = px >= getXPos() && px < getXPos() + _width && py >= getYPos() && py < getYPos() + _height;
    MapVectorTile::Status geometry_status;
    while ((geometry_status = geometry.next(command, x, y)) == MapVectorTile::Status::OK)
    {
      if (command == MapVectorTile::Geometry::Command::CLOSE_PATH)
        continue;
      const float point_x = tile_x + static_cast<float>(x) * scale;
      const float point_y = tile_y + static_cast<float>(y) * scale;
      min_x = fminf(min_x, point_x);
      max_x = fmaxf(max_x, point_x);
      min_y = fminf(min_y, point_y);
      max_y = fmaxf(max_y, point_y);
      if (!found_visible && point_x >= getXPos() && point_x < getXPos() + _width && point_y >= getYPos() && point_y < getYPos() + _height)
      {
        px = point_x;
        py = point_y;
        found_visible = true;
      }
    }
    if (geometry_status == MapVectorTile::Status::INVALID)
    {
      _last_result = MapGenerator::Result::INVALID_ARCHIVE;
      return;
    }
    if (type == 3)
    {
      px = (min_x + max_x) * 0.5f;
      py = (min_y + max_y) * 0.5f;
    }
    if (px < INT16_MIN || px > INT16_MAX || py < INT16_MIN || py > INT16_MAX ||
        px < tile_x || px >= tile_x + tile_size || py < tile_y || py >= tile_y + tile_size)
      return;
    char text[128];
    size_t count = value.size < sizeof(text) - 1 ? value.size : sizeof(text) - 1;
    if (count < value.size)
    {
      while (count && (value.data[count] & 0xc0) == 0x80)
        --count;
    }
    memcpy(text, value.data, count);
    text[count] = '\0';
    _display.setFont(_detail_font && !place ? _detail_font : _font);
    _display.setTextSize(_text_size);
    int16_t text_x = 0, text_y = 0;
    uint16_t text_width = 0, text_height = 0;
    _display.calcTextBounds(text, 0, 0, text_x, text_y, text_width, text_height);
    if (!text_width || !text_height || _label_count >= MAX_LABELS)
      return;
    const int32_t text_left = static_cast<int32_t>(px) + text_x;
    const int32_t text_top = static_cast<int32_t>(py) + text_y;
    const int32_t text_right = text_left + text_width;
    const int32_t text_bottom = text_top + text_height;
    const int32_t view_left = getXPos();
    const int32_t view_top = getYPos();
    const int32_t view_right = view_left + _width;
    const int32_t view_bottom = view_top + _height;
    const int32_t label_left = text_left > view_left ? text_left : view_left;
    const int32_t label_top = text_top > view_top ? text_top : view_top;
    const int32_t label_right = text_right < view_right ? text_right : view_right;
    const int32_t label_bottom = text_bottom < view_bottom ? text_bottom : view_bottom;
    if (label_left >= label_right || label_top >= label_bottom)
      return;
    if (_text_size > 1 && text_top < view_top)
      return;
    for (uint16_t i = 0; i < _label_count; ++i)
    {
      const LabelRect& label = _labels[i];
      if (label_left < label.right && label_right > label.left && label_top < label.bottom && label_bottom > label.top)
        return;
    }
    _labels[_label_count++] = {label_left, label_top, label_right, label_bottom};
    _display.setTextColor(COLOR_BLACK);
    _display.setTextBound(getXPos(), getYPos(), _width, _height);
    _display.setCursor(static_cast<int16_t>(px), static_cast<int16_t>(py));
    _display.print(text);
    _display.resetTextBound();
  }
}  // namespace pixeler

#endif
