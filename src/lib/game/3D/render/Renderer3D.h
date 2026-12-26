#pragma once

#include <cstdint>

#include "../Diagnostics3D.h"
#include "../config.hpp"
#include "../math/AABB.h"
#include "../math/Mat4.h"
#include "../mesh/Material3D.h"
#include "../mesh/Mesh3D.h"
#include "Camera3D.h"
#include "Light3D.h"

namespace pixeler
{
  class Terrain3D;

  /**
   * @brief Налаштування відсікання та спрощення якості (LOD) за відстанню від камери.
   * Значення 0.0f вимикає відповідну оптимізацію.
   */
  struct RenderLod3D
  {
    float max_draw_distance{0.0f};        // Максимальна дальність малювання мешів (0 = без обмеження, тільки camera.far_z)
    float billboard_draw_distance{0.0f};  // Максимальна дальність малювання білбордів (0 = використовувати max_draw_distance)
    float texture_lod_distance{0.0f};     // Дальність, після якої текстуровані меші спрощуються до суцільного/плоского кольору
    float small_object_cull_ratio{0.0f};  // Відсікати дрібні далекі об'єкти, якщо (radius / distance) < ratio (напр. 0.025f)
  };

  /**
   * @brief Тайловий програмний 3D-растеризатор з 16-бітним Z-буфером у внутрішній SRAM.
   * Розбиває екран на тайли 32x32 пікселі (4 КБ SRAM) і виводить кожен тайл у _display.
   */
  class Renderer3D
  {
  public:
    Renderer3D();
    ~Renderer3D();

    Renderer3D(const Renderer3D&) = delete;
    Renderer3D& operator=(const Renderer3D&) = delete;

    /**
     * @brief Ініціалізує внутрішні пули трикутників та біннінгу тайлів.
     * За замовчуванням автоматично обирає оптимальний ліміт залежно від наявності PSRAM.
     *
     * @param max_triangles Максимальна кількість видимих трикутників на кадр (0 = авто).
     * @param max_bin_entries Максимальна кількість записів у тайлових списках (0 = авто, максимум 32767).
     * @return true - Якщо всі буфери успішно виділено. false - Інакше.
     */
    bool init(uint16_t max_triangles = 0, uint16_t max_bin_entries = 0);

    /**
     * @brief Звільняє динамічні пули рендерера.
     */
    void deinit();

    /**
     * @brief Розпочинає новий кадр: фіксує камеру, світло та очищає списки тайлів.
     *
     * @param camera Активна камера сцени.
     * @param light Параметри світла, неба та туману.
     */
    void beginFrame(const Camera3D& camera, const Light3D& light);

    /**
     * @brief Подає 3D-меш на відмальовку з вказаною матрицею моделі та матеріалом.
     * Виконує Frustum Culling, кешування вершин, Backface Culling, Near-Plane Clipping та Tile Binning.
     *
     * @param mesh Геометрія об'єкта.
     * @param material Матеріал об'єкта.
     * @param model_matrix Світова матриця моделі.
     * @param owner_id Ідентифікатор об'єкта для уникнення самозатінення (0 для рельєфу/декору).
     */
    void submitMesh(const Mesh3D& mesh, const Material3D& material, const Mat4& model_matrix, uint32_t owner_id = 0);

    /**
     * @brief Повертає true, якщо на сцені є хоча б одне активне джерело світла з увімкненими тінями.
     *
     * @return true - Потрібно передати перешкоди через addShadowBox/addShadowSphere. false - Тіні вимкнені.
     */
    bool hasShadowCastingLights() const;

    /**
     * @brief Реєструє прямокутну перешкоду (AABB), що перекриває промені джерел світла з cast_shadows = true.
     *
     * @param world_box Світовий AABB перешкоди.
     * @param owner_id Ідентифікатор об'єкта (щоб не затіняв сам себе).
     */
    void addShadowBox(const AABB& world_box, uint32_t owner_id);

    /**
     * @brief Реєструє сферичну перешкоду, що перекриває промені джерел світла з cast_shadows = true.
     *
     * @param center Центр сфери у світі.
     * @param radius Радіус сфери.
     * @param owner_id Ідентифікатор об'єкта (щоб не затіняв сам себе).
     */
    void addShadowSphere(const Vec3& center, float radius, uint32_t owner_id);

    /**
     * @brief Прив'язує ландшафт для швидкої перевірки перекриття світла пагорбами та скелями.
     *
     * @param terrain Вказівник на активний Terrain3D або nullptr.
     */
    void setShadowTerrain(const Terrain3D* terrain);

    /**
     * @brief Подає 3D-білборд (спрайт, завжди повернутий до камери) з повноцінним Z-буфером.
     * Ідеально підходить для дерев, частинок, диму, монет та орієнтирів.
     *
     * @param world_pos Світова позиція центру білборда.
     * @param width Ширина у світових одиницях.
     * @param height Висота у світових одиницях.
     * @param material Матеріал (текстура з has_transparency = true або колір).
     */
    void submitBillboard(const Vec3& world_pos, float width, float height, const Material3D& material);

    /**
     * @brief Додає 3D-відрізок для відлагоджувальної відмальовки поверх кадру (осі, промені, траєкторії).
     *
     * @param a Початкова точка у світі.
     * @param b Кінцева точка у світі.
     * @param color Колір лінії RGB565.
     */
    void drawLine3D(const Vec3& a, const Vec3& b, uint16_t color);

    /**
     * @brief Малює каркас світового AABB для відлагодження колізій.
     *
     * @param box Світовий AABB.
     * @param color Колір ребер RGB565.
     */
    void drawAABB3D(const AABB& box, uint16_t color);

    /**
     * @brief Виконує потайлову растеризацію накопичених трикутників і виводить кадр у _display.
     */
    void endFrame();

    /**
     * @brief Повертає ширину в'юпорту в пікселях.
     *
     * @return uint16_t Ширина екрана.
     */
    uint16_t getViewWidth() const;

    /**
     * @brief Повертає висоту в'юпорту в пікселях.
     *
     * @return uint16_t Висота екрана.
     */
    uint16_t getViewHeight() const;

    /**
     * @brief Повертає кількість трикутників, що потрапили в кадр після відсікання.
     *
     * @return uint16_t Лічильник видимих трикутників останнього кадру.
     */
    uint16_t getSubmittedTriCount() const;

    /**
     * @brief Повертає кількість записів у тайлових списках останнього кадру.
     *
     * @return uint16_t Кількість записів біннінгу.
     */
    uint16_t getBinCount() const;

    /**
     * @brief Повертає обсяг внутрішньої SRAM, зайнятої гарячими буферами рендерера (у байтах).
     *
     * @return uint32_t Розмір у байтах.
     */
    uint32_t getSramUsageBytes() const;

    /**
     * @brief Повертає обсяг пам'яті пулів рендерера (у PSRAM або SRAM, у байтах).
     *
     * @return uint32_t Розмір у байтах.
     */
    uint32_t getPoolUsageBytes() const;

    /**
     * @brief Встановлює налаштування відсікання та зниження якості текстур за відстанню (LOD).
     *
     * @param lod Параметри дальності промальовки та LOD.
     */
    void setLod(const RenderLod3D& lod);

    /**
     * @brief Повертає поточні налаштування дальності промальовки та LOD.
     *
     * @return const RenderLod3D& Поточні параметри LOD.
     */
    const RenderLod3D& getLod() const;

    /**
     * @brief Примусово перемикає всю сцену в каркасний режим (лише ребра, без текстур і заливки).
     *
     * @param enabled true — увімкнути глобальний wireframe, false — звичайний рендер.
     */
    void setForceWireframe(bool enabled);

    /**
     * @brief Повертає стан глобального каркасного режиму.
     *
     * @return true - Якщо увімкнено глобальний wireframe. false - Інакше.
     */
    bool isForceWireframe() const;

#if ENGINE3D_DIAGNOSTICS_ENABLED
    /**
     * @brief Прив'язує об'єкт діагностики для збору метрик рендерера.
     *
     * @param diag Вказівник на Diagnostics3D або nullptr для відключення збору.
     */
    void setDiagnostics(Diagnostics3D* diag);

    /**
     * @brief Вмикає візуальну підсвітку найважчих об'єктів у кадрі 3D-рамками AABB.
     * Об'єкти з кількістю видимих трикутників менше min_tris ігноруються.
     * Жовта рамка — середнє навантаження (>= warn_bins тайл-записів), червона — важкий об'єкт (>= crit_bins).
     *
     * @param enabled true — увімкнути підсвітку, false — вимкнути.
     * @param warn_bins Поріг тайл-записів для жовтої рамки.
     * @param crit_bins Поріг тайл-записів для червоної рамки.
     * @param min_tris Мінімальна кількість видимих трикутників мешу для спрацювання підсвітки.
     */
    void setHighlightHeavy(bool enabled, uint16_t warn_bins = 80, uint16_t crit_bins = 200, uint16_t min_tris = 24);

    /**
     * @brief Повертає стан візуальної підсвітки важких об'єктів.
     *
     * @return true - Якщо підсвітка увімкнена. false - Інакше.
     */
    bool isHighlightHeavy() const;

    /**
     * @brief Тимчасово призупиняє підсвітку важких об'єктів без скидання її налаштувань (наприклад, для чанків ландшафту).
     *
     * @param suspended true — призупинити підсвітку, false — відновити.
     */
    void setHighlightHeavySuspended(bool suspended);
#endif

  private:
    struct ScreenVert
    {
      float x;
      float y;
      float inv_w;
      float u_over_w;
      float v_over_w;
      Vec3 color;
    };

    struct ScreenTri
    {
      const uint16_t* texture;
      float x0;
      float y0;
      float x1;
      float y1;
      float x2;
      float y2;
      float dx_02;
      float dx_01;
      float dx_12;
      float z0;
      float z_dx;
      float z_dy;
      int32_t dz_dx_fp;
      union
      {
        struct
        {
          float inv_w0;
          float inv_w_dx;
          float inv_w_dy;
          float uow0;
          float uow_dx;
          float uow_dy;
          float vow0;
          float vow_dx;
          float vow_dy;
        } tex;
        struct
        {
          float r0;
          float r_dx;
          float r_dy;
          float g0;
          float g_dx;
          float g_dy;
          float b0;
          float b_dx;
          float b_dy;
        } gouraud;
      };
      uint16_t color;
      uint16_t tex_w;
      uint16_t tex_h;
      uint8_t shade_u8;
      RenderMode mode;
      bool has_transparency;
      bool is_translucent;
      bool use_fog;
      bool is_textured;
      bool is_gouraud;
      bool pow2_tex;
    };

    struct LocalPointLight
    {
      Vec3 pos;
      Vec3 dir;
      float radius_sq;
      float inv_radius;
      float intensity;
      float spot_cos_outer;
      float spot_inv_range;
      float r;
      float g;
      float b;
      bool is_white;
      bool cast_shadows;
    };

    struct ShadowCaster
    {
      AABB box;
      Vec3 center;
      float radius;
      float radius_sq;
      uint32_t owner_id;
      uint8_t light_mask;
      bool is_sphere;
    };

    struct BinEntry
    {
      uint16_t tri_idx;
      int16_t next;
    };

    struct DebugLine
    {
      int16_t x0;
      int16_t y0;
      int16_t x1;
      int16_t y1;
      uint16_t color;
    };

    struct ClipVert
    {
      Vec4 clip;
      Vec2 uv;
      Vec3 color;
    };

    bool ensureClipCache(uint16_t vertex_count);
    Vec3 computeVertexLightRGB(const Vec3& local_pos,
                               const Vec3& local_normal,
                               const Material3D& mat,
                               const Vec3& local_light_dir,
                               const Mat4* model_for_point_lights) const;
    Vec3 getOrComputeVertColor(uint16_t vert_idx,
                               const Vertex3D* verts,
                               bool use_cache,
                               const Material3D& mat,
                               const Vec3& local_light_dir,
                               const Mat4* model_for_point_lights);

    void clipAndPushTriangle(const ClipVert& cv0,
                             const ClipVert& cv1,
                             const ClipVert& cv2,
                             const Material3D& mat,
                             const Vec3& local_v0,
                             const Vec3& local_v1,
                             const Vec3& local_v2,
                             const Vec3& local_light_dir,
                             const Mat4* model_for_point_lights,
                             bool compute_shade,
                             uint8_t precomputed_shade = 255);

    void pushClippedTriangle(const ClipVert& a,
                             const ClipVert& b,
                             const ClipVert& c,
                             const Material3D& mat,
                             uint8_t shade_u8,
                             const Vec3* local_v0,
                             const Vec3* local_v1,
                             const Vec3* local_v2,
                             const Vec3* local_light_dir,
                             const Mat4* model_for_point_lights);

    bool isPointOccluded(uint8_t light_idx, const Vec3& light_pos, const Vec3& target_pos, uint32_t target_owner_id, uint32_t light_owner_id) const;
    void binTriangle(uint16_t tri_idx, bool is_translucent, float min_x_f, float max_x_f, float min_y_f, float max_y_f);
    void clearTileBuffers(const uint32_t* sky_row_pairs, int16_t tile_w, int16_t tile_h, bool clear_z);
    void rasterizeTriangleInTile(const ScreenTri& tri, int16_t tile_x, int16_t tile_y, int16_t tile_w, int16_t tile_h);
    void rasterizeWireframeInTile(const ScreenTri& tri, int16_t tile_x, int16_t tile_y, int16_t tile_w, int16_t tile_h);
    void drawLineInTile(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t tile_x, int16_t tile_y, int16_t tile_w, int16_t tile_h, uint16_t color);

  private:
    const Camera3D* _camera{nullptr};
    const Light3D* _light{nullptr};
    const Terrain3D* _shadow_terrain{nullptr};
#if ENGINE3D_DIAGNOSTICS_ENABLED
    Diagnostics3D* _diag{nullptr};
#endif

    // Гарячі тайлові буфери у швидкій внутрішній SRAM (2 КБ + 2 КБ = 4 КБ)
    uint16_t* _tile_color_buf{nullptr};
    uint16_t* _tile_z_buf{nullptr};
    int16_t* _tile_heads{nullptr};
    int16_t* _tile_trans_heads{nullptr};

    // Пули кадру (PSRAM з fallback на SRAM)
    ScreenTri* _tri_pool{nullptr};
    BinEntry* _bin_pool{nullptr};
    Vec4* _clip_cache{nullptr};
    Vec3* _color_cache{nullptr};
    DebugLine* _line_pool{nullptr};

    RenderLod3D _lod{};
    Vec3 _light_to_sun{0.4f, 0.8f, 0.4f};
    float _near_z{0.2f};
    float _z_scale{13107.0f};
    float _tex_lod_dist_sq{0.0f};
    float _small_cull_ratio_sq{0.0f};
    uint32_t _fog_z_scale_fp{0};
    uint16_t _fog_z_start_u16{0};

    const uint16_t _VIEW_W;
    const uint16_t _VIEW_H;
    const uint16_t _TILES_X;
    const uint16_t _TILES_Y;
    const uint16_t _TILE_COUNT;

    uint16_t _max_tris{0};
    uint16_t _max_bins{0};
    uint16_t _clip_cache_cap{0};
    uint16_t _tri_count{0};
    uint16_t _bin_count{0};
    uint16_t _line_count{0};

#if ENGINE3D_DIAGNOSTICS_ENABLED
    uint16_t _heavy_warn_bins{80};
    uint16_t _heavy_crit_bins{200};
    uint16_t _heavy_min_tris{24};
    bool _highlight_heavy{false};
    bool _highlight_heavy_suspended{false};
#endif

    ShadowCaster _shadow_casters[config3d::MAX_SHADOW_CASTERS]{};
    LocalPointLight _mesh_local_pls[config3d::MAX_POINT_LIGHTS]{};
    uint32_t _cur_mesh_owner_id{0};
    uint8_t _mesh_pl_indices[config3d::MAX_POINT_LIGHTS]{};
    uint8_t _mesh_pl_count{0};
    uint8_t _active_pl_count{0};
    uint8_t _shadow_caster_count{0};
    bool _mesh_pl_local{false};
    bool _has_shadow_lights{false};

    bool _force_wireframe{false};
    bool _is_initialized{false};
  };
}  // namespace pixeler
