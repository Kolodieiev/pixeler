#include "DemoScene3D.h"

#if ENGINE3D_DEMO_ENABLED

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "../mesh/AnimatedMesh3D.h"
#include "../mesh/MeshPrimitives.h"
#include "bus/I2S_Out_Bus.h"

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
      TYPE_SPHERE,
      TYPE_LAMP_POST,
      TYPE_LAMP_ARM,
      TYPE_LAMP_BULB,
      TYPE_CLIFF_LEDGE,
      TYPE_ANIMAL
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
      VIEW_RAYCAST,
      VIEW_MODE_COUNT
    };

    // Параметри діагностичного стенда рейкастингу, просторових запитів та зондування рельєфу
    static constexpr uint8_t SENSOR_RAY_COUNT{9};
    static constexpr float SENSOR_RAY_HALF_FOV_RAD{1.0471976f};  // 60°
    static constexpr float SENSOR_RAY_MAX_DIST{28.0f};
    static constexpr float SENSOR_RAY_Y_OFFSET{0.55f};
    static constexpr float SENSOR_CAM_RAY_DIST{45.0f};
    static constexpr float SENSOR_SPHERE_RADIUS{14.0f};
    static constexpr float SENSOR_BOX_HALF_W{4.5f};
    static constexpr float SENSOR_BOX_HALF_H{2.5f};
    static constexpr float SENSOR_BOX_DEPTH{14.0f};
    static constexpr uint8_t TERRAIN_PROBE_COUNT{8};
    static constexpr float TERRAIN_PROBE_RADIUS{18.0f};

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

    // Параметри ландшафту та центрального озера
    static constexpr uint16_t TERRAIN_GRID_W{27};
    static constexpr uint16_t TERRAIN_GRID_D{27};
    static constexpr uint16_t TERRAIN_CHUNK_CELLS{8};
    static constexpr float TERRAIN_CELL_SIZE{3.0f};
    static constexpr float TERRAIN_FREQ{0.42f};
    static constexpr float TERRAIN_AMP_X{1.4f};
    static constexpr float TERRAIN_AMP_Z{1.1f};

    static constexpr float WATER_LEVEL{-0.35f};
    static constexpr float WATER_SIZE{20.0f};
    static constexpr uint16_t WATER_CELLS{10};
    static constexpr float LAKE_SHORE_RADIUS{11.5f};
    static constexpr float LAKE_RIM_OUTER_RADIUS{17.5f};
    static constexpr float LAKE_BLEND_RADIUS{23.5f};
    static constexpr float LAKE_BED_DEPTH{-2.4f};
    static constexpr float LAKE_RIM_HEIGHT{0.55f};
    static constexpr float LAKE_CLEAR_RADIUS_SQ{16.5f * 16.5f};
    static constexpr float RIVER_START_X{9.0f};
    static constexpr float RIVER_END_X{32.5f};
    static constexpr float RIVER_CENTER_X{(RIVER_START_X + RIVER_END_X) * 0.5f};
    static constexpr float RIVER_LENGTH{RIVER_END_X - RIVER_START_X};
    static constexpr float RIVER_WATER_WIDTH{4.4f};
    static constexpr float RIVER_CHANNEL_HALF_W{2.8f};
    static constexpr float RIVER_BANK_OUTER_W{5.8f};
    static constexpr float RIVER_BLEND_W{9.5f};
    static constexpr float RIVER_BED_DEPTH{-1.65f};
    static constexpr uint16_t RIVER_CELLS_X{8};
    static constexpr uint16_t RIVER_CELLS_Z{3};
    static constexpr float RIVER_WAVE_AMP{0.07f};
    static constexpr float RIVER_WAVE_FREQ{0.65f};
    static constexpr float RIVER_WAVE_SPEED{2.4f};
    static constexpr Vec3 RIVER_FLOW_VEL{-3.8f, 0.0f, 0.0f};

    static constexpr float CLIFF_START_X{30.5f};
    static constexpr float CLIFF_TOP_X{33.0f};
    static constexpr float CLIFF_HALF_Z{11.0f};
    static constexpr float CLIFF_HEIGHT{5.5f};
    static constexpr float LEDGE_WIDTH{4.4f};
    static constexpr float LEDGE_HEIGHT{1.1f};
    static constexpr float LEDGE_DEPTH{5.2f};
    static constexpr Vec3 LEDGE_POS{31.8f, 4.95f, 0.0f};
    static constexpr uint16_t COLOR_CLIFF_ROCK{0x528A};
    static constexpr Vec3 WATERFALL_TOP_POS{29.85f, 5.15f, 0.0f};
    static constexpr float WATERFALL_WIDTH{3.8f};
    static constexpr float WATERFALL_HEIGHT{5.65f};
    static constexpr float WATERFALL_YAW_DEG{-90.0f};
    static constexpr uint16_t WATERFALL_CELLS_X{5};
    static constexpr uint16_t WATERFALL_CELLS_Y{7};
    static constexpr Vec3 WATERFALL_FLOW_VEL{-2.5f, 0.0f, 0.0f};

    static constexpr float CAR_WATER_SPEED_MULT{0.62f};
    static constexpr uint32_t WATER_SFX_SAMPLES{64000};
    static constexpr float WATER_SFX_MIN_DIST{10.0f};
    static constexpr float WATER_SFX_MAX_DIST{38.0f};
    static constexpr uint8_t WATER_SFX_VOLUME{95};
    static constexpr float WATER_SFX_GAIN{140000.0f};
    static constexpr float VOL_STEP_PER_SEC{60.0f};

    // Розміри моделей
    static constexpr float CAR_WIDTH{1.3f};
    static constexpr float CAR_HEIGHT{0.55f};
    static constexpr float CAR_LENGTH{2.4f};
    static constexpr float CAR_SUSPENSION_Y{0.35f};
    static constexpr float CAR_SUSPENSION_SMOOTH{12.0f};
    static constexpr float CAR_TERRAIN_MARGIN{2.0f};
    static constexpr float CAR_MAX_SLOPE_DEG{42.0f};
    static constexpr float CAR_MAX_SLOPE_SIN{0.9f};
    static constexpr float CAR_SPAWN_X{-29.5f};
    static constexpr float CAR_SPAWN_Z{-32.5f};
    static constexpr float CAR_SPAWN_YAW{-137.8f};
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

    // Вуличний ліхтар на стовпі біля берега озера
    static constexpr float LAMP_POST_X{-10.5f};
    static constexpr float LAMP_POST_Z{-9.5f};
    static constexpr float LAMP_POST_WIDTH{0.28f};
    static constexpr float LAMP_POST_HEIGHT{5.2f};
    static constexpr float LAMP_ARM_WIDTH{0.20f};
    static constexpr float LAMP_ARM_HEIGHT{0.20f};
    static constexpr float LAMP_ARM_LENGTH{1.5f};
    static constexpr float LAMP_BULB_SIZE{0.48f};
    static constexpr float LAMP_LIGHT_Y_OFFSET{4.65f};
    static constexpr float LAMP_LIGHT_RADIUS{17.0f};
    static constexpr float LAMP_LIGHT_INNER_DEG{22.0f};
    static constexpr float LAMP_LIGHT_OUTER_DEG{54.0f};
    static constexpr float LAMP_LIGHT_INTENSITY{1.15f};
    static constexpr uint16_t COLOR_LAMP_POLE{0x4A49};

    // Анімована тваринка біля озера (AnimatedMesh3D)
    static constexpr Vec3 ANIMAL_POINT_A{-6.5f, 0.0f, -13.5f};
    static constexpr Vec3 ANIMAL_POINT_B{7.5f, 0.0f, -13.0f};
    static constexpr float ANIMAL_WALK_SPEED{3.2f};
    static constexpr float ANIMAL_IDLE_DURATION{2.4f};
    static constexpr float ANIMAL_COLLIDER_RADIUS{0.75f};
    static constexpr uint16_t COLOR_ANIMAL_COAT{0xEB60};

    // Стрес-сітка об'єктів та білборди
    static constexpr uint8_t STRESS_GRID_COLS{8};
    static constexpr uint8_t STRESS_GRID_ROWS{8};
    static constexpr uint8_t OBSTACLE_KIND_COUNT{3};
    static constexpr uint8_t DYNAMIC_OBSTACLE_STEP{4};
    static constexpr float STRESS_GRID_ORIGIN{-33.0f};
    static constexpr float STRESS_GRID_STEP{9.2f};
    static constexpr float START_CLEAR_RADIUS_SQ{20.0f};

    static constexpr uint8_t BILLBOARD_COUNT{16};
    static constexpr float BILLBOARD_RING_RADIUS{33.5f};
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
    static constexpr float LIGHT_AMBIENT{0.18f};
    static constexpr float LIGHT_DIFFUSE{0.46f};
    static constexpr uint16_t COLOR_HEADLIGHT{0xFFFA};
    static constexpr float HEADLIGHT_FWD_OFFSET{0.4f};
    static constexpr float HEADLIGHT_Y_OFFSET{0.65f};
    static constexpr float HEADLIGHT_RADIUS{42.0f};
    static constexpr float HEADLIGHT_INNER_DEG{16.0f};
    static constexpr float HEADLIGHT_OUTER_DEG{46.0f};
    static constexpr float HEADLIGHT_TILT_Y{0.08f};
    static constexpr float HEADLIGHT_INTENSITY{1.45f};
    static constexpr float TAILLIGHT_BACK_OFFSET{0.55f};
    static constexpr float TAILLIGHT_Y_OFFSET{1.15f};
    static constexpr float TAILLIGHT_RADIUS{10.0f};
    static constexpr float TAILLIGHT_INNER_DEG{25.0f};
    static constexpr float TAILLIGHT_OUTER_DEG{68.0f};
    static constexpr float TAILLIGHT_TILT_Y{0.22f};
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
    static constexpr int16_t HUD_W{232};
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
      DemoHudUI(const float& draw_dist,
                const float& fog_level,
                const float& master_vol,
                const uint8_t& view_mode,
                const bool& light_on,
                const bool& shadows_on)
          : _draw_dist{draw_dist},
            _fog_level{fog_level},
            _master_vol{master_vol},
            _view_mode{view_mode},
            _light_on{light_on},
            _shadows_on{shadows_on}
      {
      }

      void onDraw() override
      {
        static constexpr const char* MODE_TAGS[VIEW_MODE_COUNT] = {"", " WF", " HVY", " RAY"};
        char buf[64];
        const int dist_i = static_cast<int>(_draw_dist + 0.5f);
        const int fog_pct = static_cast<int>(_fog_level * 100.0f + 0.5f);
        const int vol_pct = static_cast<int>(_master_vol + 0.5f);
        snprintf(buf, sizeof(buf), "D:%d F:%d V:%d L%dS%d%s", dist_i, fog_pct, vol_pct, _light_on ? 1 : 0, _shadows_on ? 1 : 0, MODE_TAGS[_view_mode % VIEW_MODE_COUNT]);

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
      const float& _master_vol;
      const uint8_t& _view_mode;
      const bool& _light_on;
      const bool& _shadows_on;
    };

    class DemoCarObj : public IGameObject3D
    {
    public:
      DemoCarObj(uint32_t id,
                 IGameScene3D& scene,
                 SfxPlayer& audio,
                 const bool& block_input,
                 const Water3D& lake,
                 const Water3D& river,
                 const Water3D& waterfall,
                 float start_yaw)
          : IGameObject3D(id, TYPE_CAR, scene, audio),
            _block_input{block_input},
            _lake{lake},
            _river{river},
            _waterfall{waterfall},
            _yaw{start_yaw}
      {
        setMeshVariant(0);
        setMaterialVariant(0);
        setColliderVariant(0);
        _physics.is_rigid = true;
        _physics.max_slope_deg = CAR_MAX_SLOPE_DEG;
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
        // Поки утримується BTN_OK або BTN_BACK, стрілки керують налаштуваннями, а не машинкою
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

        const Vec3 prev_pos = _transform.getPosition();
        const Vec3 flow = _river.getFlowAt(prev_pos) + _waterfall.getFlowAt(prev_pos);
        const bool in_water = _lake.isUnderwater(prev_pos) || (flow.lengthSq() > 0.0f);

        if (move_dir != 0.0f || flow.lengthSq() > 0.0f)
        {
          const float water_mult = in_water ? CAR_WATER_SPEED_MULT : 1.0f;
          Vec3 next_pos = prev_pos + _transform.getForward() * (CAR_SPEED_PER_SEC * water_mult * move_dir * dt) + flow * dt;
          const Terrain3D& terrain = _scene.getTerrain();
          terrain.clampToBounds(next_pos, CAR_TERRAIN_MARGIN);
          next_pos.y = terrain.getHeightAt(next_pos.x, next_pos.z) + CAR_SUSPENSION_Y;

          // Перевірка допустимої крутизни схилу та колізій із твердими тілами (з ковзанням по X та Z)
          auto canPlaceAt = [&](const Vec3& p) -> bool
          {
            if (!canMoveToOnTerrain(p.x, p.z))
              return false;

            const AABB box{p - CAR_COLLIDER_HALF_EXT, p + CAR_COLLIDER_HALF_EXT};
            return !_scene.hasCollisionInBox(box, this);
          };

          if (canPlaceAt(next_pos))
          {
            _transform.setPosition(next_pos);
          }
          else
          {
            const Vec3 slide_x{next_pos.x, terrain.getHeightAt(next_pos.x, prev_pos.z) + CAR_SUSPENSION_Y, prev_pos.z};
            if (canPlaceAt(slide_x))
            {
              _transform.setPosition(slide_x);
            }
            else
            {
              const Vec3 slide_z{prev_pos.x, terrain.getHeightAt(prev_pos.x, next_pos.z) + CAR_SUSPENSION_Y, next_pos.z};
              if (canPlaceAt(slide_z))
                _transform.setPosition(slide_z);
            }
          }
        }

        const Vec3 pos = _transform.getPosition();
        const Vec3 normal = _scene.getTerrain().getNormalAt(pos.x, pos.z);
        const Vec3 fwd = _transform.getForward();
        const Vec3 right = _transform.getRight();

        const float target_pitch = asinf(fmaxf(-CAR_MAX_SLOPE_SIN, fminf(CAR_MAX_SLOPE_SIN, -normal.dot(fwd)))) * RAD_TO_DEG_F;
        const float target_roll = asinf(fmaxf(-CAR_MAX_SLOPE_SIN, fminf(CAR_MAX_SLOPE_SIN, -normal.dot(right)))) * RAD_TO_DEG_F;
        const float blend = fminf(1.0f, CAR_SUSPENSION_SMOOTH * dt);
        _pitch += (target_pitch - _pitch) * blend;
        _roll += (target_roll - _roll) * blend;
        _transform.setRotation(_pitch, _yaw, _roll);
      }

    private:
      const bool& _block_input;
      const Water3D& _lake;
      const Water3D& _river;
      const Water3D& _waterfall;
      float _yaw{0.0f};
      float _pitch{0.0f};
      float _roll{0.0f};
    };

    class DemoPartObj : public IGameObject3D
    {
    public:
      DemoPartObj(uint32_t id, IGameScene3D& scene, SfxPlayer& audio, uint16_t type_id)
          : IGameObject3D(id, type_id, scene, audio)
      {
        setMeshVariant(0);
        setMaterialVariant(0);
      }

      ~DemoPartObj() override = default;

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

    /**
     * @brief Анімована 3D-тваринка (лисичка) біля озера на базі AnimatedMesh3D.
     * Періодично ходить туди-сюди вздовж берега, плавно перемикаючи кліпи "Walk" та "Idle".
     */
    class DemoAnimalObj : public IGameObject3D
    {
    public:
      DemoAnimalObj(uint32_t id, IGameScene3D& scene, SfxPlayer& audio)
          : IGameObject3D(id, TYPE_ANIMAL, scene, audio)
      {
        buildAnimatedFox();
        _mat.color = COLOR_ANIMAL_COAT;
        _mat.mode = RENDER_GOURAUD_SHADED;

        _mesh.mesh = &_anim.getMesh();
        _mesh.material = &_mat;
        _mesh.is_visible = _anim.isValid();
        _physics.is_rigid = true;
        _physics.collider_radius = ANIMAL_COLLIDER_RADIUS;
      }

      ~DemoAnimalObj() override = default;

      size_t getDataSize() const override
      {
        return 0;
      }

      void serialize(DataStream&) const override {}
      void deserialize(DataStream&) override {}

    protected:
      void __update() override
      {
        const float dt = _scene.getDeltaTime();

        if (_is_idle)
        {
          _idle_timer -= dt;
          if (_idle_timer <= 0.0f)
          {
            _is_idle = false;
            _going_to_b = !_going_to_b;
            _anim.play(1, true, 0.2f);  // "Walk"
          }
        }
        else
        {
          const Vec3 target_xz = _going_to_b ? ANIMAL_POINT_B : ANIMAL_POINT_A;
          Vec3 pos = _transform.getPosition();
          const float dx = target_xz.x - pos.x;
          const float dz = target_xz.z - pos.z;
          const float dist_sq = dx * dx + dz * dz;
          const float step = ANIMAL_WALK_SPEED * dt;

          if (dist_sq <= step * step)
          {
            pos.x = target_xz.x;
            pos.z = target_xz.z;
            _is_idle = true;
            _idle_timer = ANIMAL_IDLE_DURATION;
            _anim.play(0, true, 0.22f);  // "Idle"
          }
          else
          {
            const float inv_d = 1.0f / sqrtf(dist_sq);
            pos.x += dx * inv_d * step;
            pos.z += dz * inv_d * step;
            const float yaw = atan2f(-dx, -dz) * RAD_TO_DEG_F;
            _transform.setRotation(0.0f, yaw, 0.0f);
          }

          pos.y = _scene.getTerrain().getHeightAt(pos.x, pos.z);
          _transform.setPosition(pos);
        }

#if ENGINE3D_DIAGNOSTICS_ENABLED
        _anim.update(dt, &_scene.getDiagnostics());
#else
        _anim.update(dt);
#endif
      }

    private:
      static void writeBoxToFrame(P3AFrameVert* dst,
                                  uint16_t& v_off,
                                  const Vec3& pivot,
                                  const Vec3& local_center,
                                  const Vec3& size,
                                  float rot_x_rad,
                                  float rot_y_rad)
      {
        const Mesh3D box = MeshPrimitives::createBox(size.x, size.y, size.z);
        const Vertex3D* src = box.getVertices();
        const uint16_t cnt = box.getVertexCount();
        const float cx = cosf(rot_x_rad);
        const float sx = sinf(rot_x_rad);
        const float cy = cosf(rot_y_rad);
        const float sy = sinf(rot_y_rad);

        for (uint16_t i = 0; i < cnt; ++i)
        {
          const Vec3 p = src[i].pos + local_center;
          // Поворот навколо X, потім Y відносно суглоба pivot
          const float py1 = p.y * cx - p.z * sx;
          const float pz1 = p.y * sx + p.z * cx;
          const float px2 = p.x * cy + pz1 * sy;
          const float pz2 = -p.x * sy + pz1 * cy;

          const Vec3& n = src[i].normal;
          const float ny1 = n.y * cx - n.z * sx;
          const float nz1 = n.y * sx + n.z * cx;
          const float nx2 = n.x * cy + nz1 * sy;
          const float nz2 = -n.x * sy + nz1 * cy;

          dst[v_off].pos = {pivot.x + px2, pivot.y + py1, pivot.z + pz2};
          dst[v_off].normal = {nx2, ny1, nz2};
          ++v_off;
        }
      }

      void buildAnimatedFox()
      {
        constexpr uint16_t PARTS = 7;  // тулуб, голова, хвіст, 4 лапи
        constexpr uint16_t VERTS_PER_BOX = 24;
        constexpr uint16_t INDS_PER_BOX = 36;
        constexpr uint16_t IDLE_FRAMES = 4;
        constexpr uint16_t WALK_FRAMES = 8;
        constexpr uint16_t TOTAL_FRAMES = IDLE_FRAMES + WALK_FRAMES;

        if (!_anim.allocate(PARTS * VERTS_PER_BOX, PARTS * INDS_PER_BOX, TOTAL_FRAMES))
          return;

        // Заповнюємо спільні індекси та UV для 7 коробок
        const Mesh3D unit_box = MeshPrimitives::createBox(1.0f, 1.0f, 1.0f);
        const Vertex3D* u_verts = unit_box.getVertices();
        const uint16_t* u_inds = unit_box.getIndices();
        Vertex3D* dst_verts = _anim.getMutableMesh().getMutableVertices();
        uint16_t* dst_inds = _anim.getMutableMesh().getMutableIndices();

        for (uint16_t p = 0; p < PARTS; ++p)
        {
          const uint16_t v_base = static_cast<uint16_t>(p * VERTS_PER_BOX);
          const uint16_t i_base = static_cast<uint16_t>(p * INDS_PER_BOX);
          for (uint16_t v = 0; v < VERTS_PER_BOX; ++v)
            dst_verts[v_base + v].uv = u_verts[v].uv;
          for (uint16_t i = 0; i < INDS_PER_BOX; ++i)
            dst_inds[i_base + i] = static_cast<uint16_t>(v_base + u_inds[i]);
        }

        // Кліп 0: Idle (легке дихання, поворот голови, виляння хвостом)
        for (uint16_t f = 0; f < IDLE_FRAMES; ++f)
        {
          const float phase = (static_cast<float>(f) / static_cast<float>(IDLE_FRAMES)) * TWO_PI_F;
          const float breathe = sinf(phase) * 0.03f;
          const float head_yaw = sinf(phase) * 0.25f;
          const float tail_yaw = cosf(phase) * 0.35f;

          P3AFrameVert* frame = _anim.getMutableFrame(f);
          uint16_t v_off = 0;
          writeBoxToFrame(frame, v_off, {0.0f, 0.62f + breathe, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.55f, 0.42f, 1.15f}, 0.0f, 0.0f);
          writeBoxToFrame(frame, v_off, {0.0f, 0.85f + breathe, -0.58f}, {0.0f, 0.08f, -0.18f}, {0.42f, 0.36f, 0.48f}, 0.0f, head_yaw);
          writeBoxToFrame(frame, v_off, {0.0f, 0.72f + breathe, 0.56f}, {0.0f, 0.04f, 0.28f}, {0.20f, 0.20f, 0.62f}, 0.22f, tail_yaw);
          writeBoxToFrame(frame, v_off, {-0.18f, 0.46f, -0.38f}, {0.0f, -0.23f, 0.0f}, {0.16f, 0.46f, 0.16f}, 0.0f, 0.0f);
          writeBoxToFrame(frame, v_off, {0.18f, 0.46f, -0.38f}, {0.0f, -0.23f, 0.0f}, {0.16f, 0.46f, 0.16f}, 0.0f, 0.0f);
          writeBoxToFrame(frame, v_off, {-0.18f, 0.46f, 0.38f}, {0.0f, -0.23f, 0.0f}, {0.16f, 0.46f, 0.16f}, 0.0f, 0.0f);
          writeBoxToFrame(frame, v_off, {0.18f, 0.46f, 0.38f}, {0.0f, -0.23f, 0.0f}, {0.16f, 0.46f, 0.16f}, 0.0f, 0.0f);
        }

        // Кліп 1: Walk (природна хода 4 лапами + підстрибування тулуба + махи хвостом)
        for (uint16_t f = 0; f < WALK_FRAMES; ++f)
        {
          const float phase = (static_cast<float>(f) / static_cast<float>(WALK_FRAMES)) * TWO_PI_F;
          const float swing = sinf(phase) * 0.55f;
          const float bounce = fabsf(sinf(phase)) * 0.06f;
          const float head_nod = cosf(phase * 2.0f) * 0.08f;
          const float tail_sway = sinf(phase) * 0.28f;

          P3AFrameVert* frame = _anim.getMutableFrame(static_cast<uint16_t>(IDLE_FRAMES + f));
          uint16_t v_off = 0;
          writeBoxToFrame(frame, v_off, {0.0f, 0.62f + bounce, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.55f, 0.42f, 1.15f}, 0.0f, 0.0f);
          writeBoxToFrame(frame, v_off, {0.0f, 0.85f + bounce, -0.58f}, {0.0f, 0.08f, -0.18f}, {0.42f, 0.36f, 0.48f}, head_nod, 0.0f);
          writeBoxToFrame(frame, v_off, {0.0f, 0.72f + bounce, 0.56f}, {0.0f, 0.04f, 0.28f}, {0.20f, 0.20f, 0.62f}, 0.25f, tail_sway);
          writeBoxToFrame(frame, v_off, {-0.18f, 0.46f + bounce * 0.5f, -0.38f}, {0.0f, -0.23f, 0.0f}, {0.16f, 0.46f, 0.16f}, swing, 0.0f);
          writeBoxToFrame(frame, v_off, {0.18f, 0.46f + bounce * 0.5f, -0.38f}, {0.0f, -0.23f, 0.0f}, {0.16f, 0.46f, 0.16f}, -swing, 0.0f);
          writeBoxToFrame(frame, v_off, {-0.18f, 0.46f + bounce * 0.5f, 0.38f}, {0.0f, -0.23f, 0.0f}, {0.16f, 0.46f, 0.16f}, -swing, 0.0f);
          writeBoxToFrame(frame, v_off, {0.18f, 0.46f + bounce * 0.5f, 0.38f}, {0.0f, -0.23f, 0.0f}, {0.16f, 0.46f, 0.16f}, swing, 0.0f);
        }

        _anim.addClip("Idle", 0, IDLE_FRAMES, 4.0f);
        _anim.addClip("Walk", IDLE_FRAMES, WALK_FRAMES, 10.0f);
        _anim.finalize();
        _anim.play(1, true, 0.0f);
      }

    private:
      AnimatedMesh3D _anim{};
      Material3D _mat{};
      float _idle_timer{0.0f};
      bool _going_to_b{true};
      bool _is_idle{false};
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
      _headlight_idx = _light.addSpotLight({}, {0.0f, 0.0f, -1.0f}, HEADLIGHT_RADIUS, HEADLIGHT_INNER_DEG, HEADLIGHT_OUTER_DEG, HEADLIGHT_INTENSITY, COLOR_HEADLIGHT);
      _taillight_idx = _light.addSpotLight({}, {0.0f, 0.0f, 1.0f}, TAILLIGHT_RADIUS, TAILLIGHT_INNER_DEG, TAILLIGHT_OUTER_DEG, TAILLIGHT_INTENSITY, COLOR_RED);
      if (_headlight_idx >= 0)
        _light.point_lights[_headlight_idx].cast_shadows = true;
      if (_taillight_idx >= 0)
        _light.point_lights[_taillight_idx].cast_shadows = true;

      const float aspect = static_cast<float>(_renderer.getViewWidth()) /
          static_cast<float>(_renderer.getViewHeight());
      _camera.setPerspective(CAM_FOV_DEG, aspect, CAM_NEAR_Z, CAM_FAR_Z);

      applyLodAndFog();

      _game_UI = new DemoHudUI(_draw_dist, _fog_level, _master_vol, _debug_view_mode, _headlight_on, _shadows_on);

      generateTextures();
      generateWaterSound();
      registerTemplates();
      buildHillsTerrain();
      spawnObjects();
      updateFollowCamera();
    }

    DemoScene3D::~DemoScene3D()
    {
      _input.setHoldLockTime(HOLD_LOCK_TIME_MS);
      _audio3d.clear();
      _sfx_player.clear();
      free(_water_pcm);
      free(_crate_tex);
      free(_tree_tex);
    }

    void DemoScene3D::generateWaterSound()
    {
      if (!_i2s_out.isInited())
        return;

      const size_t bytes = WATER_SFX_SAMPLES * sizeof(int16_t);
      _water_pcm = static_cast<uint8_t*>(psramInit() ? ps_malloc(bytes) : malloc(bytes));
      if (!_water_pcm)
        return;

      // Процедурний повільний, природний шум води (4 с, 2-каскадний фільтр + багатогармонійна хвиля)
      uint32_t rng = 0x12345678u;
      float lp1 = 0.0f;
      float lp2 = 0.0f;
      float slow_drift = 0.0f;
      int16_t* samples = reinterpret_cast<int16_t*>(_water_pcm);
      const float inv_n = 1.0f / static_cast<float>(WATER_SFX_SAMPLES);

      auto nextWaterSample = [&](uint32_t idx) -> float
      {
        rng = rng * 1664525u + 1013904223u;
        const float white = (static_cast<float>((rng >> 16) & 0xFFFFu) / 32768.0f) - 1.0f;

        slow_drift += (white - slow_drift) * 0.0004f;
        const float phase = static_cast<float>(idx) * inv_n * TWO_PI_F;
        const float cutoff = 0.032f + 0.028f * (0.5f + 0.5f * sinf(phase * 2.0f + 0.9f));

        lp1 += (white - lp1) * cutoff;
        lp2 += (lp1 - lp2) * (cutoff * 0.75f);

        const float swell = 0.58f +
            0.18f * sinf(phase) +
            0.12f * sinf(phase * 2.0f + 1.7f) +
            0.08f * sinf(phase * 3.0f + 4.1f) +
            slow_drift * 3.5f;

        const float clamped_swell = fmaxf(0.25f, fminf(1.05f, swell));
        return fmaxf(-30000.0f, fminf(30000.0f, lp2 * clamped_swell * WATER_SFX_GAIN));
      };

      for (uint32_t i = 0; i < WATER_SFX_SAMPLES; ++i)
        samples[i] = static_cast<int16_t>(nextWaterSample(i));

      // Генеруємо продовження після кінця буфера і плавно вшиваємо його в початок:
      // samples[N-1] -> samples[0] стає точно безперервним без жодного цокання на стику циклу
      constexpr uint32_t FADE_LEN{2048};
      for (uint32_t i = 0; i < FADE_LEN; ++i)
      {
        const float extra_val = nextWaterSample(WATER_SFX_SAMPLES + i);
        const float t = static_cast<float>(i) / static_cast<float>(FADE_LEN);
        samples[i] = static_cast<int16_t>(extra_val * (1.0f - t) + static_cast<float>(samples[i]) * t);
      }

      _audio3d.setMasterVolume(static_cast<uint8_t>(_master_vol));
      _sfx_player.startMix();
      SFX* water_sfx = new SFX(_water_pcm, static_cast<uint32_t>(bytes));
      _audio3d.addSource(water_sfx,
                         {0.0f, WATER_LEVEL, 0.0f},
                         WATER_SFX_MAX_DIST,
                         WATER_SFX_MIN_DIST,
                         WATER_SFX_VOLUME,
                         true,
                         true);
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
      car_mat.mode = RENDER_GOURAUD_SHADED;
      car_tmpl.material_variants.push_back(car_mat);
      car_tmpl.collider_variants.push_back(car_tmpl.mesh_variants[0].getLocalBounds());
      registerMeshTemplate(TYPE_CAR, std::move(car_tmpl));

      MeshTemplate cabin_tmpl;
      cabin_tmpl.mesh_variants.push_back(MeshPrimitives::createBox(CABIN_WIDTH, CABIN_HEIGHT, CABIN_LENGTH));
      Material3D cabin_mat;
      cabin_mat.color = COLOR_CYAN;
      cabin_mat.mode = RENDER_GOURAUD_SHADED;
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
      pyr_mat.mode = RENDER_GOURAUD_SHADED;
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
      sphere_mat.mode = RENDER_GOURAUD_SHADED;
      sphere_tmpl.material_variants.push_back(sphere_mat);
      sphere_tmpl.collider_variants.push_back(sphere_tmpl.mesh_variants[0].getLocalBounds());
      registerMeshTemplate(TYPE_SPHERE, std::move(sphere_tmpl));

      MeshTemplate pole_tmpl;
      pole_tmpl.mesh_variants.push_back(MeshPrimitives::createBox(LAMP_POST_WIDTH, LAMP_POST_HEIGHT, LAMP_POST_WIDTH));
      Material3D pole_mat;
      pole_mat.color = COLOR_LAMP_POLE;
      pole_mat.mode = RENDER_GOURAUD_SHADED;
      pole_tmpl.material_variants.push_back(pole_mat);
      pole_tmpl.collider_variants.push_back(pole_tmpl.mesh_variants[0].getLocalBounds());
      registerMeshTemplate(TYPE_LAMP_POST, std::move(pole_tmpl));

      MeshTemplate arm_tmpl;
      arm_tmpl.mesh_variants.push_back(MeshPrimitives::createBox(LAMP_ARM_WIDTH, LAMP_ARM_HEIGHT, LAMP_ARM_LENGTH));
      arm_tmpl.material_variants.push_back(pole_mat);
      registerMeshTemplate(TYPE_LAMP_ARM, std::move(arm_tmpl));

      MeshTemplate bulb_tmpl;
      bulb_tmpl.mesh_variants.push_back(MeshPrimitives::createBox(LAMP_BULB_SIZE, LAMP_BULB_SIZE * 0.7f, LAMP_BULB_SIZE));
      Material3D bulb_mat;
      bulb_mat.color = COLOR_YELLOW;
      bulb_mat.mode = RENDER_UNLIT_COLOR;
      bulb_tmpl.material_variants.push_back(bulb_mat);
      registerMeshTemplate(TYPE_LAMP_BULB, std::move(bulb_tmpl));

      MeshTemplate ledge_tmpl;
      ledge_tmpl.mesh_variants.push_back(MeshPrimitives::createBox(LEDGE_WIDTH, LEDGE_HEIGHT, LEDGE_DEPTH));
      Material3D ledge_mat;
      ledge_mat.color = COLOR_CLIFF_ROCK;
      ledge_mat.mode = RENDER_GOURAUD_SHADED;
      ledge_tmpl.material_variants.push_back(ledge_mat);
      ledge_tmpl.collider_variants.push_back(ledge_tmpl.mesh_variants[0].getLocalBounds());
      registerMeshTemplate(TYPE_CLIFF_LEDGE, std::move(ledge_tmpl));
    }

    void DemoScene3D::buildHillsTerrain()
    {
      if (!_terrain.allocateGrid(TERRAIN_GRID_W, TERRAIN_GRID_D, TERRAIN_CELL_SIZE))
        return;

      float* heights = _terrain.getMutableHeights();
      const float half_w = static_cast<float>(TERRAIN_GRID_W - 1) * TERRAIN_CELL_SIZE * 0.5f;
      const float half_d = static_cast<float>(TERRAIN_GRID_D - 1) * TERRAIN_CELL_SIZE * 0.5f;

      for (uint16_t z = 0; z < TERRAIN_GRID_D; ++z)
      {
        const float wz = static_cast<float>(z) * TERRAIN_CELL_SIZE - half_d;
        for (uint16_t x = 0; x < TERRAIN_GRID_W; ++x)
        {
          const float wx = static_cast<float>(x) * TERRAIN_CELL_SIZE - half_w;
          const float fx = static_cast<float>(x) * TERRAIN_FREQ;
          const float fz = static_cast<float>(z) * TERRAIN_FREQ;
          const float hill_y = sinf(fx) * TERRAIN_AMP_X + cosf(fz) * TERRAIN_AMP_Z;

          // 1. Вирізаємо природну похилу чашу озера з піднятим сухим берегом
          const float dist = sqrtf(wx * wx + wz * wz);
          float final_y = hill_y;
          if (dist < LAKE_SHORE_RADIUS)
          {
            const float t = dist / LAKE_SHORE_RADIUS;
            const float smooth = t * t * (3.0f - 2.0f * t);
            final_y = LAKE_BED_DEPTH + (LAKE_RIM_HEIGHT - LAKE_BED_DEPTH) * smooth;
          }
          else if (dist < LAKE_RIM_OUTER_RADIUS)
          {
            final_y = LAKE_RIM_HEIGHT;
          }
          else if (dist < LAKE_BLEND_RADIUS)
          {
            const float t = (dist - LAKE_RIM_OUTER_RADIUS) / (LAKE_BLEND_RADIUS - LAKE_RIM_OUTER_RADIUS);
            const float smooth = t * t * (3.0f - 2.0f * t);
            final_y = LAKE_RIM_HEIGHT + (hill_y - LAKE_RIM_HEIGHT) * smooth;
          }

          // 2. Вирізаємо вузьке русло річки від водоспаду (+X) прямо в озеро (з сухими берегами по боках)
          const float abs_z = fabsf(wz);
          if (wx >= LAKE_SHORE_RADIUS * 0.7f && wx <= RIVER_END_X && abs_z < RIVER_BLEND_W)
          {
            float river_y = final_y;
            if (abs_z < RIVER_CHANNEL_HALF_W)
            {
              const float t = abs_z / RIVER_CHANNEL_HALF_W;
              const float smooth = t * t * (3.0f - 2.0f * t);
              river_y = RIVER_BED_DEPTH + (LAKE_RIM_HEIGHT - RIVER_BED_DEPTH) * smooth;
            }
            else if (abs_z < RIVER_BANK_OUTER_W)
            {
              river_y = LAKE_RIM_HEIGHT;
            }
            else
            {
              const float t = (abs_z - RIVER_BANK_OUTER_W) / (RIVER_BLEND_W - RIVER_BANK_OUTER_W);
              const float smooth = t * t * (3.0f - 2.0f * t);
              river_y = LAKE_RIM_HEIGHT + (final_y - LAKE_RIM_HEIGHT) * smooth;
            }

            // У місці впадіння в озеро беремо нижче дно (без сходинки)
            if (dist < LAKE_SHORE_RADIUS)
              final_y = fminf(final_y, river_y);
            else
              final_y = river_y;
          }

          // 3. Скелястий уступ для водоспаду на східному краю мапи
          if (wx >= CLIFF_START_X && abs_z < CLIFF_HALF_Z)
          {
            const float tx = fminf(1.0f, (wx - CLIFF_START_X) / (CLIFF_TOP_X - CLIFF_START_X));
            const float tz = 1.0f - fminf(1.0f, abs_z / CLIFF_HALF_Z);
            const float sx = tx * tx * (3.0f - 2.0f * tx);
            const float sz = tz * tz * (3.0f - 2.0f * tz);
            const float cliff_y = final_y + (CLIFF_HEIGHT - final_y) * sx * sz;
            if (cliff_y > final_y)
              final_y = cliff_y;
          }

          heights[z * TERRAIN_GRID_W + x] = final_y;
        }
      }

      _terrain.rebuildChunks(TERRAIN_CHUNK_CELLS);

      Material3D ground_mat;
      ground_mat.color = COLOR_DARKGREEN;
      ground_mat.mode = RENDER_GOURAUD_SHADED;
      _terrain.setMaterial(ground_mat);

      _lake.create(0.0f, 0.0f, WATER_SIZE, WATER_SIZE, WATER_LEVEL, WATER_CELLS, WATER_CELLS);
      _river.create(RIVER_CENTER_X, 0.0f, RIVER_LENGTH, RIVER_WATER_WIDTH, WATER_LEVEL, RIVER_CELLS_X, RIVER_CELLS_Z);
      _river.setWaveParams(RIVER_WAVE_AMP, RIVER_WAVE_FREQ, RIVER_WAVE_SPEED);
      _river.setFlowVelocity(RIVER_FLOW_VEL);
      _waterfall.createWaterfall(WATERFALL_TOP_POS, WATERFALL_WIDTH, WATERFALL_HEIGHT, WATERFALL_YAW_DEG, WATERFALL_CELLS_X, WATERFALL_CELLS_Y);
      _waterfall.setFlowVelocity(WATERFALL_FLOW_VEL);
    }

    void DemoScene3D::spawnObjects()
    {
      DemoCarObj* car = createObject<DemoCarObj>(_block_car_input, _lake, _river, _waterfall, CAR_SPAWN_YAW);
      car->setPos(CAR_SPAWN_X, _terrain.getHeightAt(CAR_SPAWN_X, CAR_SPAWN_Z) + CAR_SUSPENSION_Y, CAR_SPAWN_Z);
      addObject(*car);
      _car = car;
      _main_obj = car;

      if (_headlight_idx >= 0)
        _light.point_lights[_headlight_idx].ignore_owner_id = car->getID();
      if (_taillight_idx >= 0)
        _light.point_lights[_taillight_idx].ignore_owner_id = car->getID();

      DemoPartObj* cabin = createObject<DemoPartObj>(TYPE_CAR_CABIN);
      cabin->setParent(car);
      cabin->setPos(CABIN_LOCAL_POS);
      addObject(*cabin);

      // Вуличний ліхтар на стовпі з теплим жовтим світлом, спрямованим униз
      const float pole_ground_y = _terrain.getHeightAt(LAMP_POST_X, LAMP_POST_Z);
      DemoRigidObstacleObj* pole = createObject<DemoRigidObstacleObj>(TYPE_LAMP_POST, false);
      pole->setPos(LAMP_POST_X, pole_ground_y + LAMP_POST_HEIGHT * 0.5f, LAMP_POST_Z);
      addObject(*pole);

      DemoPartObj* arm = createObject<DemoPartObj>(TYPE_LAMP_ARM);
      arm->setParent(pole);
      arm->setPos(0.0f, LAMP_POST_HEIGHT * 0.5f - LAMP_ARM_HEIGHT * 0.5f, LAMP_ARM_LENGTH * 0.5f);
      addObject(*arm);

      DemoPartObj* bulb = createObject<DemoPartObj>(TYPE_LAMP_BULB);
      bulb->setParent(pole);
      bulb->setPos(0.0f, LAMP_POST_HEIGHT * 0.5f - LAMP_ARM_HEIGHT - LAMP_BULB_SIZE * 0.35f, LAMP_ARM_LENGTH - LAMP_BULB_SIZE * 0.3f);
      addObject(*bulb);

      const Vec3 lamp_light_pos{LAMP_POST_X, pole_ground_y + LAMP_LIGHT_Y_OFFSET, LAMP_POST_Z + LAMP_ARM_LENGTH - LAMP_BULB_SIZE * 0.3f};
      _streetlamp_idx = _light.addSpotLight(lamp_light_pos,
                                            {0.0f, -1.0f, 0.0f},
                                            LAMP_LIGHT_RADIUS,
                                            LAMP_LIGHT_INNER_DEG,
                                            LAMP_LIGHT_OUTER_DEG,
                                            LAMP_LIGHT_INTENSITY,
                                            COLOR_YELLOW);
      if (_streetlamp_idx >= 0)
        _light.point_lights[_streetlamp_idx].cast_shadows = true;

      // Нависаючий скелястий виступ над річкою, з якого зривається водоспад
      DemoRigidObstacleObj* cliff_ledge = createObject<DemoRigidObstacleObj>(TYPE_CLIFF_LEDGE, false);
      cliff_ledge->setPos(LEDGE_POS);
      addObject(*cliff_ledge);

      // Анімована лисичка, яка гуляє туди-сюди берегом озера
      DemoAnimalObj* animal = createObject<DemoAnimalObj>();
      animal->setPos(ANIMAL_POINT_A.x, _terrain.getHeightAt(ANIMAL_POINT_A.x, ANIMAL_POINT_A.z), ANIMAL_POINT_A.z);
      addObject(*animal);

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
          const float ldx = wx - LAMP_POST_X;
          const float ldz = wz - LAMP_POST_Z;
          const float lake_dist_sq = wx * wx + wz * wz;
          const bool in_river_or_cliff = (wx > RIVER_START_X - 2.0f) && (fabsf(wz) < CLIFF_HALF_Z);
          if (lake_dist_sq < LAKE_CLEAR_RADIUS_SQ ||
              in_river_or_cliff ||
              dx * dx + dz * dz < START_CLEAR_RADIUS_SQ ||
              ldx * ldx + ldz * ldz < START_CLEAR_RADIUS_SQ)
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
      _lake.render(_renderer);
      _river.render(_renderer);
      _waterfall.render(_renderer);

      if (_tree_tex)
      {
        for (const Vec3& pos : _billboard_pos)
          _renderer.submitBillboard(pos, BILLBOARD_WIDTH, BILLBOARD_HEIGHT, _tree_billboard_mat);
      }

      runSensorBenchmark();
    }

    void DemoScene3D::runSensorBenchmark()
    {
      if (!_car)
        return;

      const bool draw_debug = (_debug_view_mode == VIEW_RAYCAST);
      const Vec3 car_pos = _car->getPos();
      const Vec3 car_fwd = _car->getTransform().getForward();
      const Vec3 car_right = _car->getTransform().getRight();
      const Vec3 ray_origin = car_pos + Vec3{0.0f, SENSOR_RAY_Y_OFFSET, 0.0f};

      // 1. Віяловий лідар-рейкастинг із бампера машинки (тестує AABB та сферичні колайдери)
      const float step_rad = (SENSOR_RAY_COUNT > 1)
          ? (2.0f * SENSOR_RAY_HALF_FOV_RAD / static_cast<float>(SENSOR_RAY_COUNT - 1))
          : 0.0f;

      for (uint8_t i = 0; i < SENSOR_RAY_COUNT; ++i)
      {
        const float angle = -SENSOR_RAY_HALF_FOV_RAD + static_cast<float>(i) * step_rad;
        const Vec3 dir = (car_fwd * cosf(angle) + car_right * sinf(angle)).normalized();

        RayHit3D hit{};
        if (raycast(ray_origin, dir, SENSOR_RAY_MAX_DIST, hit, {}, true, _car))
        {
          if (draw_debug)
          {
            _renderer.drawLine3D(ray_origin, hit.point, COLOR_RED);
            _renderer.drawAABB3D(hit.obj->getWorldAABB(), COLOR_YELLOW);
          }
        }
        else if (draw_debug)
        {
          _renderer.drawLine3D(ray_origin, ray_origin + dir * SENSOR_RAY_MAX_DIST, COLOR_GREEN);
        }
      }

      // 2. Промінь із центру екрана через Camera3D::screenToRay
      const int16_t view_w = static_cast<int16_t>(_renderer.getViewWidth());
      const int16_t view_h = static_cast<int16_t>(_renderer.getViewHeight());
      const Vec3 cam_pos = _camera.getPosition();
      const Vec3 cam_ray = _camera.screenToRay(static_cast<int16_t>(view_w / 2), static_cast<int16_t>(view_h / 2), view_w, view_h);
      RayHit3D cam_hit{};
      if (raycast(cam_pos, cam_ray, SENSOR_CAM_RAY_DIST, cam_hit, {}, true, _car) && draw_debug)
      {
        _renderer.drawLine3D(cam_pos + cam_ray * 1.5f, cam_hit.point, COLOR_CYAN);
        _renderer.drawAABB3D(cam_hit.obj->getWorldAABB(), COLOR_MAGENTA);
      }

      // 3. Просторові запити навколо машинки (тестують AABB/Sphere-запити та heap-алокації)
      const uint16_t obstacle_types[4] = {TYPE_CRATE, TYPE_PYRAMID, TYPE_SPHERE, TYPE_ANIMAL};
      const uint16_t rare_type[1] = {TYPE_LAMP_BULB};
      const Vec3 box_center = car_pos + car_fwd * (SENSOR_BOX_DEPTH * 0.5f);
      const AABB ahead_box{
          {box_center.x - SENSOR_BOX_HALF_W, box_center.y - SENSOR_BOX_HALF_H, box_center.z - SENSOR_BOX_HALF_W},
          {box_center.x + SENSOR_BOX_HALF_W, box_center.y + SENSOR_BOX_HALF_H, box_center.z + SENSOR_BOX_HALF_W}};

      const auto nearby_objs = getObjByTypeInSphere(obstacle_types, car_pos, SENSOR_SPHERE_RADIUS, _car);
      const auto ahead_objs = getObjByTypeInBox(obstacle_types, ahead_box, _car);
      const auto empty_probe = getObjByTypeInBox(rare_type, ahead_box, _car);
      const bool has_ahead_collision = hasCollisionInBox(ahead_box, _car);
      (void)nearby_objs;
      (void)ahead_objs;
      (void)empty_probe;

      if (draw_debug)
        _renderer.drawAABB3D(ahead_box, has_ahead_collision ? COLOR_ORANGE : COLOR_CYAN);

      // 4. Зондування рельєфу (висота, нормаль, ray-march оклюзії)
#if ENGINE3D_DIAGNOSTICS_ENABLED
      const uint32_t t_tq = diagnostic3DMicros();
      Diagnostics3D& diag = getDiagnostics();
#endif
      const float probe_step = TWO_PI_F / static_cast<float>(TERRAIN_PROBE_COUNT);
      for (uint8_t i = 0; i < TERRAIN_PROBE_COUNT; ++i)
      {
        const float a = static_cast<float>(i) * probe_step;
        const float px = car_pos.x + cosf(a) * TERRAIN_PROBE_RADIUS;
        const float pz = car_pos.z + sinf(a) * TERRAIN_PROBE_RADIUS;
        const float py = _terrain.getHeightAt(px, pz);
        const Vec3 nrm = _terrain.getNormalAt(px, pz);
        const Vec3 target{px, py + 0.5f, pz};
        const Vec3 delta = target - cam_pos;
        const bool occluded = _terrain.isRayOccluded(cam_pos, delta, delta.length());

        if (draw_debug)
          _renderer.drawLine3D(target, target + nrm * 1.2f, occluded ? COLOR_RED : COLOR_WHITE);
      }
#if ENGINE3D_DIAGNOSTICS_ENABLED
      diag.physics.terrain_probes += TERRAIN_PROBE_COUNT;
      diag.timings.terrain_query_us += diagnostic3DMicros() - t_tq;
#endif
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
            if (_streetlamp_idx >= 0)
              _light.point_lights[_streetlamp_idx].cast_shadows = _shadows_on;
          }
        }
        else
        {
          _back_up_was_down = false;
        }

        const float dt = getDeltaTime();
        if (_input.isHolded(BtnID::BTN_RIGHT))
        {
          _master_vol = fminf(100.0f, _master_vol + VOL_STEP_PER_SEC * dt);
          _audio3d.setMasterVolume(static_cast<uint8_t>(_master_vol + 0.5f));
          _back_used_as_modifier = true;
        }
        else if (_input.isHolded(BtnID::BTN_LEFT))
        {
          _master_vol = fmaxf(0.0f, _master_vol - VOL_STEP_PER_SEC * dt);
          _audio3d.setMasterVolume(static_cast<uint8_t>(_master_vol + 0.5f));
          _back_used_as_modifier = true;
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
      const float dt = getDeltaTime();
#if ENGINE3D_DIAGNOSTICS_ENABLED
      Diagnostics3D& diag = getDiagnostics();
      _lake.update(dt, &diag, &_camera);
      _river.update(dt, &diag, &_camera);
      _waterfall.update(dt, &diag, &_camera);
#else
      _lake.update(dt, &_camera);
      _river.update(dt, &_camera);
      _waterfall.update(dt, &_camera);
#endif
      IGameScene3D::update();
    }
  }  // namespace demo3d
}  // namespace pixeler

#endif  // ENGINE3D_DEMO_ENABLED
