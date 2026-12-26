/**
 * @file MapWidget.h
 * @brief Віджет для відображення офлайн-мапи.
 */
#pragma once

#include <sdkconfig.h>

#if defined(CONFIG_IDF_TARGET_ESP32S3) || defined(CONFIG_IDF_TARGET_ESP32P4) || defined(CONFIG_IDF_TARGET_ESP32S31)

#include <vector>

#include "MapController.h"
#include "MapVectorTile.h"
#include "widget/IWidget.h"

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
    /**
     * @brief Копіює налаштування віджета в його клон.
     *
     * @param[out] widget Віджет-отримувач.
     */
    void copyTo(IWidget* widget) const override;

  private:
    struct TerrainReuse
    {
      int32_t dx;
      int32_t dy;
      bool reuse;
    };

    struct LabelCacheView
    {
      int32_t min_x;
      int32_t max_x;
      int32_t min_y;
      int32_t max_y;
      int32_t origin_x;
      int32_t origin_y;
      float screen_x;
      float screen_y;
      float tile_size;
    };

    struct LabelCacheState
    {
      int32_t dx;
      int32_t dy;
      bool reuse;
      bool update;
    };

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

    /**
     * @brief Звільняє тимчасові буфери поточного перемальовування.
     */
    void clearBuffers();
    /**
     * @brief Звільняє буфери та кеші, що зберігаються між перемальовуваннями.
     */
    void clearTerrainBuffers();
    /**
     * @brief Перевіряє стан віджета та готує параметри нового кадру.
     *
     * @param[out] coverage Стан покриття центру мапи.
     * @param[out] zoom Масштаб відображення.
     * @param[out] source_zoom Масштаб тайлів архіву.
     * @param[out] map_revision Ревізія мапи.
     * @return true Якщо кадр можна малювати; false якщо малювання не потрібне або неможливе.
     */
    bool prepareFrame(MapController::Coverage& coverage, uint8_t& zoom, uint8_t& source_zoom, uint32_t& map_revision);
    /**
     * @brief Виділяє буфер, за потреби поступово звільняючи кеші мапи.
     *
     * @param size Розмір буфера в байтах.
     * @return Вказівник на буфер або nullptr, якщо пам'яті недостатньо.
     */
    void* allocateDrawBuffer(size_t size);
    /**
     * @brief Виділяє обов'язкові робочі буфери кадру.
     *
     * @return true Якщо буфери доступні; false якщо пам'яті недостатньо.
     */
    bool prepareRequiredBuffers();
    /**
     * @brief Створює необов'язкові буфери та оновлює кеші для перемальовування.
     *
     * @param map_revision Поточна ревізія відкритої мапи.
     */
    void prepareOptionalBuffers(uint32_t map_revision);
    /**
     * @brief Готує повторне використання попереднього буфера рельєфу.
     *
     * @param center_x Світова координата X центру.
     * @param center_y Світова координата Y центру.
     * @param display_scale Масштаб світових координат.
     * @param map_revision Поточна ревізія мапи.
     * @param zoom Масштаб відображення.
     * @param layers Маска видимих шарів.
     * @return Зсув і ознака повторного використання буфера.
     */
    TerrainReuse prepareTerrainReuse(uint32_t center_x, uint32_t center_y, uint32_t display_scale,
                                     uint32_t map_revision, uint8_t zoom, uint16_t layers);
    /**
     * @brief Готує повторне використання кешу підписів у новому viewport.
     *
     * @param view Межі та положення видимих тайлів.
     * @param center_x Світова координата X центру.
     * @param center_y Світова координата Y центру.
     * @param map_revision Ревізія мапи.
     * @param zoom Масштаб відображення.
     * @param layers Маска видимих шарів.
     * @return Стан повторного використання та зсув підписів.
     */
    LabelCacheState prepareLabelCache(const LabelCacheView& view, uint32_t center_x, uint32_t center_y,
                                      uint32_t map_revision, uint8_t zoom, uint16_t layers);
    /**
     * @brief Зберігає параметри зібраного кешу підписів.
     *
     * @param center_x Світова координата X центру.
     * @param center_y Світова координата Y центру.
     * @param map_revision Ревізія мапи.
     * @param zoom Масштаб відображення.
     * @param layers Маска видимих шарів.
     * @param min_x Перший стовпець тайлів.
     * @param max_x Останній стовпець тайлів.
     * @param min_y Перший рядок тайлів.
     * @param max_y Останній рядок тайлів.
     */
    void finishLabelCache(uint32_t center_x, uint32_t center_y, uint32_t map_revision, uint8_t zoom, uint16_t layers,
                          int32_t min_x, int32_t max_x, int32_t min_y, int32_t max_y);
    /**
     * @brief Зберігає намальований terrain-буфер для наступного кадру.
     *
     * @param center_x Світова координата X центру.
     * @param center_y Світова координата Y центру.
     * @param map_revision Ревізія мапи.
     * @param zoom Масштаб відображення.
     * @param layers Маска видимих шарів.
     */
    void finishTerrain(uint32_t center_x, uint32_t center_y, uint32_t map_revision, uint8_t zoom, uint16_t layers);
    /**
     * @brief Малює повідомлення, маркери, атрибуцію та рамку поверх мапи.
     *
     * @param coverage Стан покриття центру мапи.
     */
    void drawOverlays(MapController::Coverage coverage);
    /**
     * @brief Отримує тайл, за потреби поступово звільняючи необов'язкові кеші.
     *
     * @param zoom Масштаб тайла.
     * @param x Номер стовпця.
     * @param y Номер рядка.
     * @param[out] tile Отриманий тайл або nullptr у разі помилки.
     * @return Результат завантаження тайла.
     */
    MapGenerator::Result acquireTileWithFallback(uint8_t zoom, uint32_t x, uint32_t y, const MapGenerator::Tile*& tile);
    /**
     * @brief Перевіряє, чи потрібно малювати прохід мапи.
     *
     * @param pass Номер проходу.
     * @param zoom Поточний масштаб.
     * @return true Якщо прохід увімкнений; false інакше.
     */
    bool isPassVisible(uint8_t pass, uint8_t zoom) const;
    /**
     * @brief Малює маркер поточної позиції.
     */
    void drawMarker();
    /**
     * @brief Малює власні точки та їхні підписи.
     */
    void drawPoints();
    /**
     * @brief Малює хрестик у центрі viewport.
     */
    void drawCenterCrosshair();
    /**
     * @brief Перетворює світові координати Z17 на координати екрана.
     *
     * @param world_x Світова координата X.
     * @param world_y Світова координата Y.
     * @param[out] x Координата X на екрані.
     * @param[out] y Координата Y на екрані.
     */
    void worldToScreen(uint32_t world_x, uint32_t world_y, float& x, float& y) const;
    /**
     * @brief Перетворює видиму точку на координати екрана.
     *
     * @param point Точка у світових координатах.
     * @param[out] x Координата X на екрані.
     * @param[out] y Координата Y на екрані.
     * @return true Якщо точка видима; false інакше.
     */
    bool pointToScreen(const Point& point, int32_t& x, int32_t& y) const;
    /**
     * @brief Малює повідомлення на мапі.
     *
     * @param text Текст повідомлення.
     */
    void drawMessage(const char* text);
    /**
     * @brief Малює повідомлення про помилку відображення мапи.
     *
     * @param result Результат роботи генератора.
     */
    void drawError(MapGenerator::Result result);
    /**
     * @brief Малює атрибуцію джерела мапи.
     */
    void drawAttribution();
    /**
     * @brief Визначає горизонтальні межі видимого рядка віджета.
     *
     * @param y Координата рядка на екрані.
     * @param[out] left Ліва межа включно.
     * @param[out] right Права межа включно.
     * @return true Якщо рядок видимий; false інакше.
     */
    bool getRowBounds(int32_t y, int32_t& left, int32_t& right) const;
    /**
     * @brief Малює лінію з урахуванням меж віджета.
     *
     * @param x0 Початкова координата X.
     * @param y0 Початкова координата Y.
     * @param x1 Кінцева координата X.
     * @param y1 Кінцева координата Y.
     * @param color Колір лінії.
     */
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
    /**
     * @brief Заповнює відрізки між відсортованими перетинами полігона.
     *
     * @param row Координата рядка.
     * @param left Ліва межа малювання.
     * @param right Права межа малювання.
     * @param count Кількість перетинів у буфері.
     * @param color Колір заповнення.
     */
    void fillPolygonRow(int32_t row, int32_t left, int32_t right, uint32_t count, uint16_t color);
    /**
     * @brief Малює потрібні шари тайла для одного проходу.
     *
     * @param tile Дані тайла.
     * @param pass Номер проходу.
     * @param tile_x Координата X тайла на екрані.
     * @param tile_y Координата Y тайла на екрані.
     * @param tile_size Розмір тайла на екрані.
     */
    void renderTile(const MapGenerator::Tile& tile,
                    uint8_t pass,
                    float tile_x,
                    float tile_y,
                    float tile_size);
    /**
     * @brief Малює об'єкт тайла для одного проходу.
     *
     * @param tile Дані тайла.
     * @param layer Шар об'єкта.
     * @param feature Об'єкт шару.
     * @param pass Номер проходу.
     * @param tile_x Координата X тайла на екрані.
     * @param tile_y Координата Y тайла на екрані.
     * @param tile_size Розмір тайла на екрані.
     */
    void renderFeature(const MapGenerator::Tile& tile,
                       const MapVectorTile::Layer& layer,
                       const MapVectorTile::Feature& feature,
                       uint8_t pass,
                       float tile_x,
                       float tile_y,
                       float tile_size);
    /**
     * @brief Малює лінійну геометрію об'єкта.
     *
     * @param layer Шар об'єкта.
     * @param feature Об'єкт шару.
     * @param tile_x Координата X тайла на екрані.
     * @param tile_y Координата Y тайла на екрані.
     * @param tile_size Розмір тайла на екрані.
     * @param color Колір лінії.
     * @param thickness Товщина лінії.
     * @param[out] bounds Необов'язковий запис кешу меж.
     */
    void renderLine(const MapVectorTile::Layer& layer,
                    const MapVectorTile::Feature& feature,
                    float tile_x,
                    float tile_y,
                    float tile_size,
                    uint16_t color,
                    uint8_t thickness,
                    RoadBoundsCacheEntry* bounds);
    /**
     * @brief Малює полігональну геометрію об'єкта.
     *
     * @param layer Шар об'єкта.
     * @param feature Об'єкт шару.
     * @param tile_x Координата X тайла на екрані.
     * @param tile_y Координата Y тайла на екрані.
     * @param tile_size Розмір тайла на екрані.
     * @param color Колір заповнення.
     * @param[out] bounds Необов'язковий запис кешу меж.
     */
    void renderPolygon(const MapVectorTile::Layer& layer,
                       const MapVectorTile::Feature& feature,
                       float tile_x,
                       float tile_y,
                       float tile_size,
                       uint16_t color,
                       BuildingBoundsCacheEntry* bounds);
    /**
     * @brief Знаходить і малює підпис об'єкта.
     *
     * @param layer Шар об'єкта.
     * @param feature Об'єкт шару.
     * @param tile_x Координата X тайла на екрані.
     * @param tile_y Координата Y тайла на екрані.
     * @param tile_size Розмір тайла на екрані.
     * @param key Назва атрибута підпису.
     */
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
    void drawMapLabel(MapVectorTile::Slice geometry_data, MapVectorTile::Slice value, uint32_t type, uint32_t extent, bool place, float tile_x, float tile_y, float tile_size);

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
    bool _terrain_buffer_enabled{false};
    bool _drawing_terrain{false};
    bool _terrain_valid{false};
    bool _terrain_strip{false};
    bool _label_cache_valid{false};
    bool _label_cache_collecting{false};
  };
}  // namespace pixeler

#endif
