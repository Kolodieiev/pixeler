/**
 * @file MapWidget.h
 * @brief Віджет для відображення офлайн-мапи.
 */
#pragma once

#include <sdkconfig.h>

#if defined(CONFIG_IDF_TARGET_ESP32S3) || defined(CONFIG_IDF_TARGET_ESP32P4)

#include <vector>

#include "../IWidget.h"
#include "lib/map/MapController.h"
#include "lib/map/MapVectorTile.h"

namespace pixeler
{
  class MapWidget final : public IWidget
  {
  public:
    struct Point
    {
      uint32_t x{0};
      uint32_t y{0};
      String name;
      uint8_t id{0};
    };

    /**
     * @brief Створює віджет із зовнішнім контролером мапи.
     * Контролер і його генератор повинні існувати довше за віджет та його копії.
     *
     * @param widget_id Ідентифікатор віджета.
     * @param controller Контролер, який не належить віджету.
     */
    explicit MapWidget(uint16_t widget_id, MapController& controller);
    ~MapWidget() override;
    MapWidget(const MapWidget&) = delete;
    MapWidget& operator=(const MapWidget&) = delete;
    MapWidget(MapWidget&&) = delete;
    MapWidget& operator=(MapWidget&&) = delete;

    /**
     * @brief Повертає копію віджета, що використовує той самий контролер.
     *
     * @param id Ідентифікатор нового віджета.
     * @return MapWidget*
     */
    MapWidget* clone(uint16_t id) const override;

    /**
     * @brief Малює віджет, якщо його стан змінився.
     *
     */
    void onDraw() override;

    /**
     * @brief Повертає ідентифікатор типу віджета.
     *
     * @return constexpr TypeID
     */
    static constexpr TypeID getTypeID()
    {
      return TYPE_MAP;
    }

    /**
     * @brief Встановлює радіус маркера позиції в пікселях.
     *
     * @param radius Радіус від 1 до 16 пікселів.
     * @return true Якщо значення допустиме. false - інакше.
     */
    bool setMarkerRadius(uint8_t radius);

    /**
     * @brief Встановлює шрифт для підписів і повідомлень мапи.
     * Вказівник повинен залишатися дійсним протягом роботи віджета.
     *
     * @param font Вказівник на шрифт або nullptr для стандартного font_unifont.
     */
    void setFont(const uint8_t* font);

    /**
     * @brief Встановлює окремий шрифт для назв доріг і номерів будинків.
     * Вказівник повинен залишатися дійсним протягом роботи віджета.
     *
     * @param font Шрифт або nullptr для використання основного шрифту.
     */
    void setDetailFont(const uint8_t* font);

    /**
     * @brief Встановлює множник розміру тексту мапи.
     *
     * @param size Множник від 1 до 4.
     * @return true Якщо значення допустиме. false - інакше.
     */
    bool setTextSize(uint8_t size);

    /**
     * @brief Керує відображенням атрибуції на полотні мапи.
     * Якщо атрибуцію вимкнено, застосунок повинен забезпечити її іншим способом.
     *
     * @param visible Якщо true - атрибуція відображається на мапі.
     */
    void setAttributionVisible(bool visible);

    /**
     * @brief Встановлює зовнішній список власних точок у світових координатах Z17.
     * Список має існувати довше за віджет і його клони. Після зміни списку
     * повторно викличте цей метод для перемальовування.
     *
     * @param points Список або nullptr для вимкнення відображення.
     */
    void setPoints(const std::vector<Point>* points);

    /**
     * @brief Вмикає або вимикає хрестик у центрі viewport.
     *
     * @param visible Стан відображення.
     */
    void setCenterCrosshairVisible(bool visible);

    /**
     * @brief Вмикає або вимикає журналювання часу кадру та стану PSRAM.
     *
     * @param enabled Стан профілювання.
     */
    void setProfilingEnabled(bool enabled);

    /**
     * @brief Вмикає малювання геометрії в окремий буфер PSRAM.
     *
     * @param enabled Стан використання буфера.
     */
    void setTerrainBufferEnabled(bool enabled);

    /**
     * @brief Повертає результат останнього перемальовування.
     *
     * @return MapGenerator::Result
     */
    MapGenerator::Result getLastResult() const;

  protected:
    void copyTo(IWidget* widget) const override;

  private:
    struct LabelRect
    {
      int32_t left;
      int32_t top;
      int32_t right;
      int32_t bottom;
    };

    struct CachedLabel
    {
      float tile_x;
      float tile_y;
      int32_t tile_index_x;
      int32_t tile_index_y;
      uint32_t extent;
      uint32_t geometry_offset;
      uint32_t geometry_size;
      uint32_t text_offset;
      uint32_t type;
      uint16_t text_size;
      uint8_t pass;
      bool place;
    };

    struct PolygonEdge
    {
      float x0;
      float y0;
      float x1;
      float y1;
    };

    struct RoadClassCacheEntry
    {
      uint32_t geometry_offset;
      uint16_t tile_x;
      uint16_t tile_y;
      uint8_t road_class;
      bool valid;
    };

    struct RoadBoundsCacheEntry
    {
      uint32_t geometry_offset;
      int32_t min_x;
      int32_t min_y;
      int32_t max_x;
      int32_t max_y;
      uint16_t tile_x;
      uint16_t tile_y;
      uint8_t zoom;
      bool valid;
    };

    struct BuildingBoundsCacheEntry
    {
      uint32_t geometry_offset;
      int32_t min_x;
      int32_t min_y;
      int32_t max_x;
      int32_t max_y;
      uint16_t tile_x;
      uint16_t tile_y;
      uint8_t zoom;
      bool valid;
    };

    struct LayerCacheEntry
    {
      uint32_t data_offset;
      uint32_t data_size;
      uint32_t name_offset;
      uint32_t name_size;
      uint32_t keys_pos;
      uint32_t values_pos;
      uint32_t extent;
      bool has_keys;
      bool has_values;
    };

    struct TileLayerCache
    {
      uint16_t x;
      uint16_t y;
      uint8_t zoom;
      uint8_t layer_count;
      bool valid;
    };

    void clearBuffers();
    void drawMarker();
    void drawPoints();
    void drawCenterCrosshair();
    bool pointToScreen(const Point& point, int32_t& x, int32_t& y) const;
    void drawMessage(const char* text);
    void drawError(MapGenerator::Result result);
    void drawAttribution();
    bool getRowBounds(int32_t y, int32_t& left, int32_t& right) const;
    void drawClippedLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color);
    /**
     * @brief Малює лінію геометрії в буфер terrain.
     *
     * @param x0 Початкова координата X.
     * @param y0 Початкова координата Y.
     * @param x1 Кінцева координата X.
     * @param y1 Кінцева координата Y.
     * @param color Колір лінії.
     */
    void drawTerrainLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color);
    /**
     * @brief Заповнює горизонтальний відрізок геометрії.
     *
     * @param x Початкова координата X.
     * @param y Координата Y.
     * @param width Довжина відрізка.
     * @param color Колір відрізка.
     */
    void fillTerrainSpan(int32_t x, int32_t y, int32_t width, uint16_t color);
    void renderTile(const MapGenerator::Tile& tile,
                    uint8_t pass,
                    float tile_x,
                    float tile_y,
                    float tile_size);
    void renderFeature(const MapGenerator::Tile& tile,
                       const MapVectorTile::Layer& layer,
                       const MapVectorTile::Feature& feature,
                       uint8_t pass,
                       float tile_x,
                       float tile_y,
                       float tile_size);
    void renderLine(const MapVectorTile::Layer& layer,
                    const MapVectorTile::Feature& feature,
                    float tile_x,
                    float tile_y,
                     float tile_size,
                     uint16_t color,
                     uint8_t thickness,
                     RoadBoundsCacheEntry* bounds);
    void renderPolygon(const MapVectorTile::Layer& layer,
                       const MapVectorTile::Feature& feature,
                       float tile_x,
                       float tile_y,
                       float tile_size,
                       uint16_t color,
                       BuildingBoundsCacheEntry* bounds);
    void renderLabel(const MapVectorTile::Layer& layer,
                     const MapVectorTile::Feature& feature,
                     float tile_x,
                     float tile_y,
                     float tile_size,
                     const char* key);
    /**
     * @brief Малює кандидат підпису за збереженою геометрією і текстом.
     *
     * @param geometry_data Геометрія об'єкта.
     * @param value Текст підпису.
     * @param type Тип геометрії MVT.
     * @param extent Розмір координатної сітки тайла.
     * @param place Чи використовувати основний шрифт.
     * @param tile_x Координата X тайла на екрані.
     * @param tile_y Координата Y тайла на екрані.
     * @param tile_size Розмір тайла на екрані.
     */
    void drawMapLabel(MapVectorTile::Slice geometry_data, MapVectorTile::Slice value, uint32_t type,
                      uint32_t extent, bool place, float tile_x, float tile_y, float tile_size);

  private:
    MapController* _controller;
    const std::vector<Point>* _points{nullptr};
    const uint8_t* _font{font_unifont};
    const uint8_t* _detail_font{nullptr};
    LabelRect* _labels{nullptr};
    float* _intersections{nullptr};
    PolygonEdge* _polygon_edges{nullptr};
    RoadClassCacheEntry* _road_classes{nullptr};
    RoadBoundsCacheEntry* _road_bounds{nullptr};
    BuildingBoundsCacheEntry* _building_bounds{nullptr};
    CachedLabel* _cached_labels{nullptr};
    uint8_t* _label_data{nullptr};
    MapVectorTile::Slice* _value_index{nullptr};
    LayerCacheEntry* _layer_entries{nullptr};
    TileLayerCache* _layer_cache{nullptr};
    uint16_t* _terrain{nullptr};
    uint16_t* _terrain_previous{nullptr};
    uint32_t _terrain_capacity{0};
    uint32_t _terrain_center_x{0};
    uint32_t _terrain_center_y{0};
    uint32_t _terrain_map_revision{0};
    uint32_t _road_bounds_map_revision{0};
    uint32_t _building_bounds_map_revision{0};
    uint32_t _label_cache_map_revision{0};
    uint32_t _label_cache_center_x{0};
    uint32_t _label_cache_center_y{0};
    uint32_t _label_data_size{0};
    int32_t _label_min_tile_x{0};
    int32_t _label_max_tile_x{0};
    int32_t _label_min_tile_y{0};
    int32_t _label_max_tile_y{0};
    int32_t _label_current_tile_x{0};
    int32_t _label_current_tile_y{0};
    int32_t _terrain_clip_left{0};
    int32_t _terrain_clip_top{0};
    int32_t _terrain_clip_right{0};
    int32_t _terrain_clip_bottom{0};
    uint32_t _drawn_revision{0};
    uint32_t _drawn_map_revision{0};
    MapGenerator::Result _last_result{MapGenerator::Result::OK};
    uint16_t _terrain_width{0};
    uint16_t _terrain_height{0};
    uint16_t _terrain_x{0};
    uint16_t _terrain_y{0};
    uint16_t _terrain_layers{0};
    uint16_t _terrain_background{0};
    uint16_t _cached_label_count{0};
    uint16_t _label_cache_layers{0};
    uint16_t _label_cache_width{0};
    uint16_t _label_cache_height{0};
    uint16_t _label_cache_x{0};
    uint16_t _label_cache_y{0};
    uint16_t _label_count{0};
    uint8_t _marker_radius{5};
    uint8_t _text_size{1};
    uint8_t _terrain_zoom{0};
    uint8_t _label_cache_zoom{0};
    uint8_t _label_cache_pass{0};
    bool _has_drawn{false};
    bool _show_attribution{true};
    bool _show_center_crosshair{false};
    bool _profiling_enabled{false};
    bool _terrain_buffer_enabled{false};
    bool _drawing_terrain{false};
    bool _terrain_valid{false};
    bool _terrain_strip{false};
    bool _label_cache_valid{false};
    bool _label_cache_collecting{false};
  };
}  // namespace pixeler

#endif
