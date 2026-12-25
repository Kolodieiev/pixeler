#include "DemoScene3D.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "../mesh/MeshPrimitives.h"

namespace pixeler
{
  namespace demo3d
  {
    enum ObjType : uint16_t
    {
      TYPE_CAR = 1,
      TYPE_CAR_CABIN,
      TYPE_CAR_LIGHT,
      TYPE_PYRAMID,
      TYPE_CRATE,
      TYPE_SPHERE
    };

    enum CarLightMatVariant : uint8_t
    {
      MAT_HEADLIGHT_ON = 0,
      MAT_HEADLIGHT_OFF,
      MAT_TAILLIGHT_ON,
      MAT_TAILLIGHT_OFF
    };

    enum DebugViewMode : uint8_t
    {
      VIEW_NORMAL = 0,
      VIEW_WIREFRAME,
      VIEW_HEAVY,
      VIEW_MODE_COUNT
    };

    // Геометрія та текстури
    static constexpr uint16_t TEX_SIZE{32};
    static constexpr uint16_t TEX_PIXELS{TEX_SIZE * TEX_SIZE};
    static constexpr uint16_t CRATE_BORDER_PX{3};
    static constexpr uint16_t CRATE_PLANK_STEP{8};
    static constexpr int TREE_CENTER_X{16};
    static constexpr int TREE_TRUNK_TOP_Y{24};
    static constexpr int TREE_TRUNK_HALF_W{2};
    static constexpr int TREE_CROWN_TOP_Y{3};
    static constexpr int TREE_CROWN_BOT_Y{25};
    static constexpr int TREE_CROWN_MAX_W{13};
    static constexpr int TREE_CROWN_H{22};

    static constexpr uint16_t COLOR_SKY_TOP{0x3C9F};
    static constexpr uint16_t COLOR_SKY_HORIZON{0xBDF7};
    static constexpr uint16_t COLOR_CRATE_FRAME{0x8260};
    static constexpr uint16_t COLOR_CRATE_PLANK{0xA340};
    static constexpr uint16_t COLOR_CRATE_WOOD{0xCC82};
    static constexpr uint16_t COLOR_CRATE_LOD{0xB3C2};
    static constexpr uint16_t COLOR_TREE_TRUNK{0x79E0};
    static constexpr uint16_t COLOR_TREE_LEAF_LIGHT{0x04A0};
    static constexpr uint16_t COLOR_TREE_LEAF_DARK{0x0360};

    // Параметри ландшафту
    static constexpr uint16_t TERRAIN_GRID_W{21};
    static constexpr uint16_t TERRAIN_GRID_D{21};
    static constexpr uint16_t TERRAIN_CHUNK_CELLS{8};
    static constexpr float TERRAIN_CELL_SIZE{3.0f};
    static constexpr float TERRAIN_FREQ{0.42f};
    static constexpr float TERRAIN_AMP_X{1.4f};
    static constexpr float TERRAIN_AMP_Z{1.1f};

    // Розміри моделей
    static constexpr float CAR_WIDTH{1.3f};
    static constexpr float CAR_HEIGHT{0.55f};
    static constexpr float CAR_LENGTH{2.4f};
    static constexpr float CAR_SUSPENSION_Y{0.35f};
    static constexpr float CAR_SUSPENSION_SMOOTH{12.0f};
    static constexpr float CAR_TERRAIN_MARGIN{2.0f};
    static constexpr float CAR_MAX_SLOPE_SIN{0.9f};
    static constexpr float CAR_SPAWN_X{-22.5f};
    static constexpr float CAR_SPAWN_Z{-27.5f};
    static constexpr float CAR_SPAWN_YAW{-140.7f};
    static constexpr Vec3 CAR_COLLIDER_HALF_EXT{0.65f, 0.45f, 0.9f};

    static constexpr float CABIN_WIDTH{1.0f};
    static constexpr float CABIN_HEIGHT{0.45f};
    static constexpr float CABIN_LENGTH{1.1f};
    static constexpr Vec3 CABIN_LOCAL_POS{0.0f, 0.48f, 0.15f};

    static constexpr float LAMP_WIDTH{0.24f};
    static constexpr float LAMP_HEIGHT{0.14f};
    static constexpr float LAMP_DEPTH{0.08f};
    static constexpr float LAMP_X_OFFSET{0.42f};
    static constexpr float LAMP_Y_OFFSET{0.05f};
    static constexpr float LAMP_Z_OFFSET{1.21f};

    static constexpr float PYRAMID_BASE{1.4f};
    static constexpr float PYRAMID_HEIGHT{2.2f};
    static constexpr float CRATE_SIZE{1.4f};
    static constexpr float CRATE_Y_OFFSET{0.7f};
    static constexpr float SPHERE_RADIUS{0.85f};
    static constexpr uint8_t SPHERE_RINGS{6};
    static constexpr uint8_t SPHERE_SECTORS{8};

    // Стрес-сітка об'єктів та білборди
    static constexpr uint8_t STRESS_GRID_COLS{8};
    static constexpr uint8_t STRESS_GRID_ROWS{8};
    static constexpr uint8_t OBSTACLE_KIND_COUNT{3};
    static constexpr uint8_t DYNAMIC_OBSTACLE_STEP{4};
    static constexpr float STRESS_GRID_ORIGIN{-24.0f};
    static constexpr float STRESS_GRID_STEP{6.8f};
    static constexpr float START_CLEAR_RADIUS_SQ{20.0f};

    static constexpr uint8_t BILLBOARD_COUNT{16};
    static constexpr float BILLBOARD_RING_RADIUS{26.0f};
    static constexpr float BILLBOARD_Y_OFFSET{1.8f};
    static constexpr float BILLBOARD_WIDTH{3.0f};
    static constexpr float BILLBOARD_HEIGHT{3.6f};
    static constexpr float TWO_PI_F{6.2831853f};

    // Камера, світло, туман та LOD
    static constexpr float CAM_FOV_DEG{60.0f};
    static constexpr float CAM_NEAR_Z{0.3f};
    static constexpr float CAM_FAR_Z{120.0f};
    static constexpr float CAM_FOLLOW_DIST{6.5f};
    static constexpr float CAM_FOLLOW_HEIGHT{3.2f};
    static constexpr float CAM_LOOK_HEIGHT{0.7f};

    static constexpr Vec3 SUN_DIR{-0.4f, -0.85f, -0.35f};
    static constexpr float LIGHT_AMBIENT{0.22f};
    static constexpr float LIGHT_DIFFUSE{0.55f};
    static constexpr float HEADLIGHT_FWD_OFFSET{0.85f};
    static constexpr float HEADLIGHT_Y_OFFSET{1.05f};
    static constexpr float HEADLIGHT_RADIUS{24.0f};
    static constexpr float HEADLIGHT_INNER_DEG{16.0f};
    static constexpr float HEADLIGHT_OUTER_DEG{34.0f};
    static constexpr float HEADLIGHT_TILT_Y{0.12f};
    static constexpr float HEADLIGHT_INTENSITY{0.95f};
    static constexpr float TAILLIGHT_BACK_OFFSET{0.85f};
    static constexpr float TAILLIGHT_Y_OFFSET{0.85f};
    static constexpr float TAILLIGHT_RADIUS{10.0f};
    static constexpr float TAILLIGHT_INNER_DEG{25.0f};
    static constexpr float TAILLIGHT_OUTER_DEG{60.0f};
    static constexpr float TAILLIGHT_TILT_Y{0.15f};
    static constexpr float TAILLIGHT_INTENSITY{0.65f};

    static constexpr float MIN_DRAW_DIST{12.0f};
    static constexpr float MAX_DRAW_DIST{110.0f};
    static constexpr float DEFAULT_DRAW_DIST{MAX_DRAW_DIST};
    static constexpr float DEFAULT_FOG_LEVEL{0.65f};
    static constexpr float FOG_DISABLE_EPS{0.01f};
    static constexpr float FOG_START_BASE_RATIO{0.85f};
    static constexpr float FOG_START_LEVEL_SCALE{0.65f};
    static constexpr float FOG_END_BASE_RATIO{2.4f};
    static constexpr float FOG_END_LEVEL_SCALE{1.45f};

    static constexpr float BILLBOARD_LOD_RATIO{0.85f};
    static constexpr float TEXTURE_LOD_RATIO{0.8f};
    static constexpr float SMALL_CULL_RATIO{0.01f};

    static constexpr uint16_t HEAVY_WARN_BINS{80};
    static constexpr uint16_t HEAVY_CRIT_BINS{200};
    static constexpr uint16_t HEAVY_MIN_TRIS{24};

    // Швидкості керування та HUD
    static constexpr float CAR_SPEED_PER_SEC{12.0f};
    static constexpr float CAR_TURN_DEG_PER_SEC{110.0f};
    static constexpr float SPINNER_DEG_PER_SEC{65.0f};
    static constexpr float DRAW_DIST_STEP_PER_SEC{28.0f};
    static constexpr float FOG_STEP_PER_SEC{0.75f};
    static constexpr float RAD_TO_DEG_F{57.2957795f};

    static constexpr int16_t HUD_X{4};
    static constexpr int16_t HUD_Y{4};
    static constexpr int16_t HUD_W{208};
    static constexpr int16_t HUD_H{16};
    static constexpr int16_t HUD_TEXT_X{8};
    static constexpr int16_t HUD_TEXT_Y{16};
    static constexpr uint8_t HUD_TEXT_SIZE{1};

    static uint16_t* allocTextureBuffer()
    {
      const size_t bytes = sizeof(uint16_t) * TEX_PIXELS;
      if (psramInit())
        return static_cast<uint16_t*>(ps_malloc(bytes));

      return static_cast<uint16_t*>(malloc(bytes));
    }

    class DemoHudUI : public IGameUI
    {
    public:
      DemoHudUI(const float& draw_dist, const float& fog_level, const uint8_t& view_mode, const bool& light_on, const bool& shadows_on)
          : _draw_dist{draw_dist},
            _fog_level{fog_level},
            _view_mode{view_mode},
            _light_on{light_on},
            _shadows_on{shadows_on}
      {
      }

      void onDraw() override
      {
        static constexpr const char* MODE_TAGS[VIEW_MODE_COUNT] = {"", " WF", " HVY"};
        char buf[56];
        const int dist_i = static_cast<int>(_draw_dist + 0.5f);
        const int fog_pct = static_cast<int>(_fog_level * 100.0f + 0.5f);
        snprintf(buf, sizeof(buf), "D:%dm F:%d%% L:%d S:%d%s", dist_i, fog_pct, _light_on ? 1 : 0, _shadows_on ? 1 : 0, MODE_TAGS[_view_mode % VIEW_MODE_COUNT]);

        _display.fillRect(HUD_X, HUD_Y, HUD_W, HUD_H, COLOR_BLACK);
        _display.setFont(font_unifont);
        _display.setTextSize(HUD_TEXT_SIZE);
        _display.setTextColor(COLOR_WHITE);
        _display.setCursor(HUD_TEXT_X, HUD_TEXT_Y);
        _display.print(buf);
      }

    private:
      const float& _draw_dist;
      const float& _fog_level;
      const uint8_t& _view_mode;
      const bool& _light_on;
      const bool& _shadows_on;
    };

    class DemoCarObj : public IGameObject3D
    {
    public:
      DemoCarObj(uint32_t id, IGameScene3D& scene, SfxPlayer& audio, const bool& block_input, float start_yaw)
          : IGameObject3D(id, TYPE_CAR, scene, audio),
            _block_input{block_input},
            _yaw{start_yaw}
      {
        setMeshVariant(0);
        setMaterialVariant(0);
        setColliderVariant(0);
        _physics.is_rigid = true;
        _transform.setRotation(0.0f, _yaw, 0.0f);
      }

      ~DemoCarObj() override = default;

      size_t getDataSize() const override
      {
        return 0;
      }

      void serialize(DataStream&) const override {}
      void deserialize(DataStream&) override {}

    protected:
      void __update() override
      {
        // Поки утримується BTN_OK, стрілки керують дальністю та туманом, а не машинкою
        if (_block_input)
          return;

        const float dt = _scene.getDeltaTime();

        if (_input.isHolded(BtnID::BTN_LEFT))
          _yaw += CAR_TURN_DEG_PER_SEC * dt;
        else if (_input.isHolded(BtnID::BTN_RIGHT))
          _yaw -= CAR_TURN_DEG_PER_SEC * dt;

        float move_dir = 0.0f;
        if (_input.isHolded(BtnID::BTN_UP))
          move_dir = 1.0f;
        else if (_input.isHolded(BtnID::BTN_DOWN))
          move_dir = -1.0f;

        _transform.setRotation(0.0f, _yaw, 0.0f);

        if (move_dir != 0.0f)
        {
          const Vec3 prev_pos = _transform.getPosition();
          Vec3 next_pos = prev_pos + _transform.getForward() * (CAR_SPEED_PER_SEC * move_dir * dt);
          const Terrain3D& terrain = _scene.getTerrain();
          terrain.clampToBounds(next_pos, CAR_TERRAIN_MARGIN);
          next_pos.y = terrain.getHeightAt(next_pos.x, next_pos.z) + CAR_SUSPENSION_Y;

          // Перевірка колізій із усіма твердими тілами сцени (з ковзанням по X та Z)
          const AABB full_box{next_pos - CAR_COLLIDER_HALF_EXT, next_pos + CAR_COLLIDER_HALF_EXT};
          if (!_scene.hasCollisionInBox(full_box, this))
          {
            _transform.setPosition(next_pos);
          }
          else
          {
            const Vec3 slide_x{next_pos.x, terrain.getHeightAt(next_pos.x, prev_pos.z) + CAR_SUSPENSION_Y, prev_pos.z};
            const AABB box_x{slide_x - CAR_COLLIDER_HALF_EXT, slide_x + CAR_COLLIDER_HALF_EXT};
            if (!_scene.hasCollisionInBox(box_x, this))
            {
              _transform.setPosition(slide_x);
            }
            else
            {
              const Vec3 slide_z{prev_pos.x, terrain.getHeightAt(prev_pos.x, next_pos.z) + CAR_SUSPENSION_Y, next_pos.z};
              const AABB box_z{slide_z - CAR_COLLIDER_HALF_EXT, slide_z + CAR_COLLIDER_HALF_EXT};
              if (!_scene.hasCollisionInBox(box_z, this))
                _transform.setPosition(slide_z);
            }
          }
        }

        const Vec3 pos = _transform.getPosition();
        const Vec3 normal = _scene.getTerrain().getNormalAt(pos.x, pos.z);
        const Vec3 fwd = _transform.getForward();
        const Vec3 right = _transform.getRight();

        const float target_pitch = asinf(fmaxf(-CAR_MAX_SLOPE_SIN, fminf(CAR_MAX_SLOPE_SIN, -normal.dot(fwd)))) * RAD_TO_DEG_F;
        const float target_roll = asinf(fmaxf(-CAR_MAX_SLOPE_SIN, fminf(CAR_MAX_SLOPE_SIN, normal.dot(right)))) * RAD_TO_DEG_F;
        const float blend = fminf(1.0f, CAR_SUSPENSION_SMOOTH * dt);
        _pitch += (target_pitch - _pitch) * blend;
        _roll += (target_roll - _roll) * blend;
        _transform.setRotation(_pitch, _yaw, _roll);
      }

    private:
      const bool& _block_input;
      float _yaw{0.0f};
      float _pitch{0.0f};
      float _roll{0.0f};
    };

    class DemoCabinObj : public IGameObject3D
    {
    public:
      DemoCabinObj(uint32_t id, IGameScene3D& scene, SfxPlayer& audio)
          : IGameObject3D(id, TYPE_CAR_CABIN, scene, audio)
      {
        setMeshVariant(0);
        setMaterialVariant(0);
      }

      ~DemoCabinObj() override = default;

      size_t getDataSize() const override
      {
        return 0;
      }

      void serialize(DataStream&) const override {}
      void deserialize(DataStream&) override {}

    protected:
      void __update() override {}
    };

    class DemoCarLightObj : public IGameObject3D
    {
    public:
      DemoCarLightObj(uint32_t id, IGameScene3D& scene, SfxPlayer& audio, bool is_front)
          : IGameObject3D(id, TYPE_CAR_LIGHT, scene, audio),
            _is_front{is_front}
      {
        setMeshVariant(0);
        setLit(true);
      }

      ~DemoCarLightObj() override = default;

      /**
       * @brief Перемикає візуальний стан ліхтаря (світиться / вимкнений).
       *
       * @param is_lit true — ліхтар світиться, false — вимкнений.
       */
      void setLit(bool is_lit)
      {
        if (_is_front)
          setMaterialVariant(is_lit ? MAT_HEADLIGHT_ON : MAT_HEADLIGHT_OFF);
        else
          setMaterialVariant(is_lit ? MAT_TAILLIGHT_ON : MAT_TAILLIGHT_OFF);
      }

      size_t getDataSize() const override
      {
        return 0;
      }

      void serialize(DataStream&) const override {}
      void deserialize(DataStream&) override {}

    protected:
      void __update() override {}

    private:
      bool _is_front{true};
    };

    class DemoRigidObstacleObj : public IGameObject3D
    {
    public:
      DemoRigidObstacleObj(uint32_t id, IGameScene3D& scene, SfxPlayer& audio, uint16_t type_id, bool is_dynamic)
          : IGameObject3D(id, type_id, scene, audio),
            _is_dynamic{is_dynamic}
      {
        setMeshVariant(0);
        setMaterialVariant(0);
        setColliderVariant(0);
        _physics.is_rigid = true;
        if (type_id == TYPE_SPHERE)
          _physics.collider_radius = SPHERE_RADIUS;
      }

      ~DemoRigidObstacleObj() override = default;

      size_t getDataSize() const override
      {
        return 0;
      }

      void serialize(DataStream&) const override {}
      void deserialize(DataStream&) override {}

    protected:
      void __update() override
      {
        if (_is_dynamic)
          _transform.rotate({0.0f, SPINNER_DEG_PER_SEC * _scene.getDeltaTime(), 0.0f});
      }

    private:
      bool _is_dynamic{false};
    };

    DemoScene3D::DemoScene3D(DataStream& stored_objs)
        : IGameScene3D(stored_objs),
          _draw_dist{DEFAULT_DRAW_DIST},
          _fog_level{DEFAULT_FOG_LEVEL}
    {
      _input.setHoldLockTime(0);

      _light.direction = SUN_DIR.normalized();
      _light.ambient = LIGHT_AMBIENT;
      _light.diffuse = LIGHT_DIFFUSE;
      _light.sky_top_color = COLOR_SKY_TOP;
      _light.sky_bottom_color = COLOR_SKY_HORIZON;
      _light.fog_color = COLOR_SKY_HORIZON;
      _light.enable_sky_gradient = true;
      _headlight_idx = _light.addSpotLight({}, {0.0f, 0.0f, -1.0f}, HEADLIGHT_RADIUS, HEADLIGHT_INNER_DEG, HEADLIGHT_OUTER_DEG, HEADLIGHT_INTENSITY, COLOR_WHITE);
      _taillight_idx = _light.addSpotLight({}, {0.0f, 0.0f, 1.0f}, TAILLIGHT_RADIUS, TAILLIGHT_INNER_DEG, TAILLIGHT_OUTER_DEG, TAILLIGHT_INTENSITY, COLOR_RED);
      if (_headlight_idx >= 0)
        _light.point_lights[_headlight_idx].cast_shadows = true;
      if (_taillight_idx >= 0)
        _light.point_lights[_taillight_idx].cast_shadows = true;

      const float aspect = static_cast<float>(_renderer.getViewWidth()) /
          static_cast<float>(_renderer.getViewHeight());
      _camera.setPerspective(CAM_FOV_DEG, aspect, CAM_NEAR_Z, CAM_FAR_Z);

      applyLodAndFog();

      _game_UI = new DemoHudUI(_draw_dist, _fog_level, _debug_view_mode, _headlight_on, _shadows_on);

      generateTextures();
      registerTemplates();
      buildHillsTerrain();
      spawnObjects();
      updateFollowCamera();
    }

    DemoScene3D::~DemoScene3D()
    {
      _input.setHoldLockTime(HOLD_LOCK_TIME_MS);
      free(_crate_tex);
      free(_tree_tex);
    }

    void DemoScene3D::generateTextures()
    {
      _crate_tex = allocTextureBuffer();
      _tree_tex = allocTextureBuffer();
      if (!_crate_tex || !_tree_tex)
        return;

      for (uint16_t y = 0; y < TEX_SIZE; ++y)
      {
        for (uint16_t x = 0; x < TEX_SIZE; ++x)
        {
          const bool border = (x < CRATE_BORDER_PX || y < CRATE_BORDER_PX ||
                               x >= TEX_SIZE - CRATE_BORDER_PX || y >= TEX_SIZE - CRATE_BORDER_PX);
          const bool diag = (abs(static_cast<int>(x) - static_cast<int>(y)) <= 1);
          const bool plank = (y % CRATE_PLANK_STEP == 0);

          if (border || diag)
            _crate_tex[y * TEX_SIZE + x] = COLOR_CRATE_FRAME;
          else if (plank)
            _crate_tex[y * TEX_SIZE + x] = COLOR_CRATE_PLANK;
          else
            _crate_tex[y * TEX_SIZE + x] = COLOR_CRATE_WOOD;
        }
      }

      for (uint16_t y = 0; y < TEX_SIZE; ++y)
      {
        for (uint16_t x = 0; x < TEX_SIZE; ++x)
        {
          uint16_t col = COLOR_TRANSPARENT;
          const int dx = abs(static_cast<int>(x) - TREE_CENTER_X);

          if (y >= TREE_TRUNK_TOP_Y && dx <= TREE_TRUNK_HALF_W)
          {
            col = COLOR_TREE_TRUNK;
          }
          else if (y >= TREE_CROWN_TOP_Y && y < TREE_CROWN_BOT_Y)
          {
            const int half_w = (static_cast<int>(y) - (TREE_CROWN_TOP_Y - 1)) * TREE_CROWN_MAX_W / TREE_CROWN_H;
            if (dx <= half_w)
              col = ((x + y) & 1) ? COLOR_TREE_LEAF_LIGHT : COLOR_TREE_LEAF_DARK;
          }

          _tree_tex[y * TEX_SIZE + x] = col;
        }
      }

      _tree_billboard_mat.texture = _tree_tex;
      _tree_billboard_mat.tex_w = TEX_SIZE;
      _tree_billboard_mat.tex_h = TEX_SIZE;
      _tree_billboard_mat.mode = RENDER_TEXTURED_FLAT;
      _tree_billboard_mat.has_transparency = true;
      _tree_billboard_mat.double_sided = true;
    }

    void DemoScene3D::registerTemplates()
    {
      MeshTemplate car_tmpl;
      car_tmpl.mesh_variants.push_back(MeshPrimitives::createBox(CAR_WIDTH, CAR_HEIGHT, CAR_LENGTH));
      Material3D car_mat;
      car_mat.color = COLOR_RED;
      car_mat.mode = RENDER_FLAT_SHADED;
      car_tmpl.material_variants.push_back(car_mat);
      car_tmpl.collider_variants.push_back(car_tmpl.mesh_variants[0].getLocalBounds());
      registerMeshTemplate(TYPE_CAR, std::move(car_tmpl));

      MeshTemplate cabin_tmpl;
      cabin_tmpl.mesh_variants.push_back(MeshPrimitives::createBox(CABIN_WIDTH, CABIN_HEIGHT, CABIN_LENGTH));
      Material3D cabin_mat;
      cabin_mat.color = COLOR_CYAN;
      cabin_mat.mode = RENDER_FLAT_SHADED;
      cabin_tmpl.material_variants.push_back(cabin_mat);
      registerMeshTemplate(TYPE_CAR_CABIN, std::move(cabin_tmpl));

      MeshTemplate lamp_tmpl;
      lamp_tmpl.mesh_variants.push_back(MeshPrimitives::createBox(LAMP_WIDTH, LAMP_HEIGHT, LAMP_DEPTH));
      Material3D head_on;
      head_on.color = COLOR_WHITE;
      head_on.mode = RENDER_UNLIT_COLOR;
      Material3D head_off;
      head_off.color = COLOR_LIGHTGREY;
      head_off.mode = RENDER_FLAT_SHADED;
      Material3D tail_on;
      tail_on.color = COLOR_RED;
      tail_on.mode = RENDER_UNLIT_COLOR;
      Material3D tail_off;
      tail_off.color = COLOR_MAROON;
      tail_off.mode = RENDER_FLAT_SHADED;
      lamp_tmpl.material_variants.push_back(head_on);
      lamp_tmpl.material_variants.push_back(head_off);
      lamp_tmpl.material_variants.push_back(tail_on);
      lamp_tmpl.material_variants.push_back(tail_off);
      registerMeshTemplate(TYPE_CAR_LIGHT, std::move(lamp_tmpl));

      MeshTemplate pyr_tmpl;
      pyr_tmpl.mesh_variants.push_back(MeshPrimitives::createPyramid(PYRAMID_BASE, PYRAMID_HEIGHT));
      Material3D pyr_mat;
      pyr_mat.color = COLOR_GOLD;
      pyr_mat.mode = RENDER_FLAT_SHADED;
      pyr_tmpl.material_variants.push_back(pyr_mat);
      pyr_tmpl.collider_variants.push_back(pyr_tmpl.mesh_variants[0].getLocalBounds());
      registerMeshTemplate(TYPE_PYRAMID, std::move(pyr_tmpl));

      MeshTemplate crate_tmpl;
      crate_tmpl.mesh_variants.push_back(MeshPrimitives::createCube(CRATE_SIZE));
      Material3D crate_mat;
      crate_mat.color = COLOR_CRATE_LOD;
      crate_mat.texture = _crate_tex;
      crate_mat.tex_w = TEX_SIZE;
      crate_mat.tex_h = TEX_SIZE;
      crate_mat.mode = _crate_tex ? RENDER_TEXTURED_FLAT : RENDER_FLAT_SHADED;
      crate_tmpl.material_variants.push_back(crate_mat);
      crate_tmpl.collider_variants.push_back(crate_tmpl.mesh_variants[0].getLocalBounds());
      registerMeshTemplate(TYPE_CRATE, std::move(crate_tmpl));

      MeshTemplate sphere_tmpl;
      sphere_tmpl.mesh_variants.push_back(MeshPrimitives::createSphere(SPHERE_RADIUS, SPHERE_RINGS, SPHERE_SECTORS));
      Material3D sphere_mat;
      sphere_mat.color = COLOR_VIOLET;
      sphere_mat.mode = RENDER_FLAT_SHADED;
      sphere_tmpl.material_variants.push_back(sphere_mat);
      sphere_tmpl.collider_variants.push_back(sphere_tmpl.mesh_variants[0].getLocalBounds());
      registerMeshTemplate(TYPE_SPHERE, std::move(sphere_tmpl));
    }

    void DemoScene3D::buildHillsTerrain()
    {
      if (!_terrain.allocateGrid(TERRAIN_GRID_W, TERRAIN_GRID_D, TERRAIN_CELL_SIZE))
        return;

      float* heights = _terrain.getMutableHeights();
      for (uint16_t z = 0; z < TERRAIN_GRID_D; ++z)
      {
        for (uint16_t x = 0; x < TERRAIN_GRID_W; ++x)
        {
          const float fx = static_cast<float>(x) * TERRAIN_FREQ;
          const float fz = static_cast<float>(z) * TERRAIN_FREQ;
          heights[z * TERRAIN_GRID_W + x] = sinf(fx) * TERRAIN_AMP_X + cosf(fz) * TERRAIN_AMP_Z;
        }
      }

      _terrain.rebuildChunks(TERRAIN_CHUNK_CELLS);

      Material3D ground_mat;
      ground_mat.color = COLOR_DARKGREEN;
      ground_mat.mode = RENDER_FLAT_SHADED;
      _terrain.setMaterial(ground_mat);
    }

    void DemoScene3D::spawnObjects()
    {
      DemoCarObj* car = createObject<DemoCarObj>(_block_car_input, CAR_SPAWN_YAW);
      car->setPos(CAR_SPAWN_X, _terrain.getHeightAt(CAR_SPAWN_X, CAR_SPAWN_Z) + CAR_SUSPENSION_Y, CAR_SPAWN_Z);
      addObject(*car);
      _car = car;
      _main_obj = car;

      if (_headlight_idx >= 0)
        _light.point_lights[_headlight_idx].ignore_owner_id = car->getID();
      if (_taillight_idx >= 0)
        _light.point_lights[_taillight_idx].ignore_owner_id = car->getID();

      DemoCabinObj* cabin = createObject<DemoCabinObj>();
      cabin->setParent(car);
      cabin->setPos(CABIN_LOCAL_POS);
      addObject(*cabin);

      const Vec3 lamp_positions[4] = {
          {-LAMP_X_OFFSET, LAMP_Y_OFFSET, -LAMP_Z_OFFSET},
          {LAMP_X_OFFSET, LAMP_Y_OFFSET, -LAMP_Z_OFFSET},
          {-LAMP_X_OFFSET, LAMP_Y_OFFSET, LAMP_Z_OFFSET},
          {LAMP_X_OFFSET, LAMP_Y_OFFSET, LAMP_Z_OFFSET}};

      _car_lights.reserve(4);
      for (uint8_t i = 0; i < 4; ++i)
      {
        const bool is_front = (i < 2);
        DemoCarLightObj* lamp = createObject<DemoCarLightObj>(is_front);
        lamp->setParent(car);
        lamp->setPos(lamp_positions[i]);
        addObject(*lamp);
        _car_lights.push_back(lamp);
      }

      uint16_t idx = 0;
      for (uint8_t r = 0; r < STRESS_GRID_ROWS; ++r)
      {
        for (uint8_t c = 0; c < STRESS_GRID_COLS; ++c)
        {
          const float wx = STRESS_GRID_ORIGIN + static_cast<float>(c) * STRESS_GRID_STEP;
          const float wz = STRESS_GRID_ORIGIN + static_cast<float>(r) * STRESS_GRID_STEP;

          const float dx = wx - CAR_SPAWN_X;
          const float dz = wz - CAR_SPAWN_Z;
          if (dx * dx + dz * dz < START_CLEAR_RADIUS_SQ)
            continue;

          const uint8_t kind = idx % OBSTACLE_KIND_COUNT;
          uint16_t type_id = TYPE_CRATE;
          float y_off = CRATE_Y_OFFSET;

          if (kind == 1)
          {
            type_id = TYPE_PYRAMID;
            y_off = 0.0f;
          }
          else if (kind == 2)
          {
            type_id = TYPE_SPHERE;
            y_off = SPHERE_RADIUS;
          }

          const bool is_dynamic = (idx % DYNAMIC_OBSTACLE_STEP == 0);
          DemoRigidObstacleObj* obs = createObject<DemoRigidObstacleObj>(type_id, is_dynamic);
          obs->setPos(wx, _terrain.getHeightAt(wx, wz) + y_off, wz);
          addObject(*obs);
          ++idx;
        }
      }

      _billboard_pos.reserve(BILLBOARD_COUNT);
      const float angle_step = TWO_PI_F / static_cast<float>(BILLBOARD_COUNT);
      for (uint8_t i = 0; i < BILLBOARD_COUNT; ++i)
      {
        const float angle = static_cast<float>(i) * angle_step;
        const float wx = cosf(angle) * BILLBOARD_RING_RADIUS;
        const float wz = sinf(angle) * BILLBOARD_RING_RADIUS;
        _billboard_pos.push_back({wx, _terrain.getHeightAt(wx, wz) + BILLBOARD_Y_OFFSET, wz});
      }
    }

    void DemoScene3D::updateFollowCamera()
    {
      if (!_car)
        return;

      const Vec3 car_pos = _car->getPos();
      const Vec3 car_fwd = _car->getTransform().getForward();
      Vec3 flat_fwd{car_fwd.x, 0.0f, car_fwd.z};
      if (flat_fwd.lengthSq() > 1e-6f)
        flat_fwd = flat_fwd.normalized();
      else
        flat_fwd = car_fwd;

      const Vec3 cam_pos = car_pos - flat_fwd * CAM_FOLLOW_DIST + Vec3{0.0f, CAM_FOLLOW_HEIGHT, 0.0f};
      _camera.setPosition(cam_pos);
      _camera.lookAt(car_pos + Vec3{0.0f, CAM_LOOK_HEIGHT, 0.0f});

      if (_headlight_idx >= 0)
      {
        PointLight3D& hl = _light.point_lights[_headlight_idx];
        hl.position = car_pos + car_fwd * HEADLIGHT_FWD_OFFSET + Vec3{0.0f, HEADLIGHT_Y_OFFSET, 0.0f};
        hl.direction = (car_fwd - Vec3{0.0f, HEADLIGHT_TILT_Y, 0.0f}).normalized();
      }

      if (_taillight_idx >= 0)
      {
        PointLight3D& tl = _light.point_lights[_taillight_idx];
        tl.position = car_pos - car_fwd * TAILLIGHT_BACK_OFFSET + Vec3{0.0f, TAILLIGHT_Y_OFFSET, 0.0f};
        tl.direction = (-car_fwd - Vec3{0.0f, TAILLIGHT_TILT_Y, 0.0f}).normalized();
      }
    }

    void DemoScene3D::applyLodAndFog()
    {
      RenderLod3D lod;
      lod.max_draw_distance = _draw_dist;
      lod.billboard_draw_distance = _draw_dist * BILLBOARD_LOD_RATIO;
      lod.texture_lod_distance = _draw_dist * TEXTURE_LOD_RATIO;
      lod.small_object_cull_ratio = SMALL_CULL_RATIO;
      _renderer.setLod(lod);

      if (_fog_level <= FOG_DISABLE_EPS)
      {
        _light.enable_fog = false;
      }
      else
      {
        _light.enable_fog = true;
        _light.fog_start = _draw_dist * (FOG_START_BASE_RATIO - FOG_START_LEVEL_SCALE * _fog_level);
        _light.fog_end = _draw_dist * (FOG_END_BASE_RATIO - FOG_END_LEVEL_SCALE * _fog_level);
      }
    }

    void DemoScene3D::onPreRender()
    {
      updateFollowCamera();
    }

    void DemoScene3D::onRenderExtra()
    {
      if (!_tree_tex)
        return;

      for (const Vec3& pos : _billboard_pos)
        _renderer.submitBillboard(pos, BILLBOARD_WIDTH, BILLBOARD_HEIGHT, _tree_billboard_mat);
    }

    void DemoScene3D::handleTuningInput()
    {
      if (_input.isHolded(BtnID::BTN_OK))
      {
        _ok_was_down = true;
        const float dt = getDeltaTime();
        bool changed = false;

        if (_input.isHolded(BtnID::BTN_UP))
        {
          _draw_dist = fminf(MAX_DRAW_DIST, _draw_dist + DRAW_DIST_STEP_PER_SEC * dt);
          changed = true;
        }
        else if (_input.isHolded(BtnID::BTN_DOWN))
        {
          _draw_dist = fmaxf(MIN_DRAW_DIST, _draw_dist - DRAW_DIST_STEP_PER_SEC * dt);
          changed = true;
        }

        if (_input.isHolded(BtnID::BTN_RIGHT))
        {
          _fog_level = fminf(1.0f, _fog_level + FOG_STEP_PER_SEC * dt);
          changed = true;
        }
        else if (_input.isHolded(BtnID::BTN_LEFT))
        {
          _fog_level = fmaxf(0.0f, _fog_level - FOG_STEP_PER_SEC * dt);
          changed = true;
        }

        if (changed)
        {
          _ok_used_as_modifier = true;
          applyLodAndFog();
        }
      }
      else if (_ok_was_down)
      {
        _ok_was_down = false;

        if (!_ok_used_as_modifier)
        {
          _debug_view_mode = (_debug_view_mode + 1) % VIEW_MODE_COUNT;
          _renderer.setForceWireframe(_debug_view_mode == VIEW_WIREFRAME);
#if ENGINE3D_DIAGNOSTICS_ENABLED
          _renderer.setHighlightHeavy(_debug_view_mode == VIEW_HEAVY, HEAVY_WARN_BINS, HEAVY_CRIT_BINS, HEAVY_MIN_TRIS);
#endif
        }

        _ok_used_as_modifier = false;
      }
    }

    void DemoScene3D::update()
    {
      if (_input.isHolded(BtnID::BTN_BACK))
      {
        if (!_back_was_down)
        {
          _back_was_down = true;
          _back_down_ms = static_cast<uint32_t>(millis());
          _back_used_as_modifier = false;
        }

        if (_input.isHolded(BtnID::BTN_UP))
        {
          if (!_back_up_was_down)
          {
            _back_up_was_down = true;
            _back_used_as_modifier = true;
            _shadows_on = !_shadows_on;

            if (_headlight_idx >= 0)
              _light.point_lights[_headlight_idx].cast_shadows = _shadows_on;
            if (_taillight_idx >= 0)
              _light.point_lights[_taillight_idx].cast_shadows = _shadows_on;
          }
        }
        else
        {
          _back_up_was_down = false;
        }

        if (!_back_used_as_modifier && (static_cast<uint32_t>(millis()) - _back_down_ms >= PRESS_DURATION_TIME_MS))
        {
          _is_finished = true;
          return;
        }
      }
      else if (_back_was_down)
      {
        _back_was_down = false;
        _back_up_was_down = false;

        if (!_back_used_as_modifier)
        {
          _headlight_on = !_headlight_on;
          if (_headlight_idx >= 0)
            _light.point_lights[_headlight_idx].enabled = _headlight_on;

          if (_taillight_idx >= 0)
            _light.point_lights[_taillight_idx].enabled = _headlight_on;

          for (DemoCarLightObj* lamp : _car_lights)
            lamp->setLit(_headlight_on);
        }

        _back_used_as_modifier = false;
      }

      handleTuningInput();
      _block_car_input = _ok_was_down || _back_was_down;
      IGameScene3D::update();
    }
  }  // namespace demo3d
}  // namespace pixeler
