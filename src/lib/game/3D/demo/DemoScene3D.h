#pragma once

#include "../config.hpp"

#if ENGINE3D_DEMO_ENABLED

#include <cstdint>
#include <vector>

#include "../IGameObject3D.h"
#include "../IGameScene3D.h"
#include "../terrain/Water3D.h"

namespace pixeler
{
  namespace demo3d
  {
    class DemoCarLightObj;

    /**
     * @brief Демонстраційна 3D-сцена з ландшафтом по карті висот, керованою машинкою,
     * камерою переслідування, фарою та стрес-тестом твердих об'єктів.
     *
     * Керування:
     *  - BTN_UP / BTN_DOWN          : газ / задній хід
     *  - BTN_LEFT / BTN_RIGHT       : поворот вліво / вправо
     *  - BTN_OK (клік)              : перемикання режиму (Звичайний / Wireframe / Heavy / Raycast)
     *  - BTN_OK + BTN_UP / BTN_DOWN : збільшити / зменшити дальність промальовки
     *  - BTN_OK + BTN_LEFT / RIGHT  : зменшити / збільшити інтенсивність туману
     *  - BTN_BACK (клік)            : увімкнути / вимкнути фару машинки
     *  - BTN_BACK + BTN_UP          : увімкнути / вимкнути тіні від фар
     *  - BTN_BACK + BTN_LEFT / RIGHT: зменшити / збільшити загальну гучність звуку
     *  - BTN_BACK (утримання)       : завершення демо-сцени (_is_finished = true)
     */
    class DemoScene3D : public IGameScene3D
    {
    public:
      explicit DemoScene3D(DataStream& stored_objs);
      ~DemoScene3D() override;

      /**
       * @brief Оновлює керування, параметри сцени та виконує кадр 3D-рендерингу.
       */
      void update() override;

    protected:
      /**
       * @brief Синхронізує камеру переслідування та позицію фари перед рендерингом кадру.
       */
      void onPreRender() override;

      /**
       * @brief Подає білборди дерев на відмальовку.
       */
      void onRenderExtra() override;

    private:
      void generateTextures();
      void generateWaterSound();
      void registerTemplates();
      void buildHillsTerrain();
      void spawnObjects();
      void updateFollowCamera();
      void applyLodAndFog();
      void handleTuningInput();
      void runSensorBenchmark();

    private:
      Water3D _lake{};
      Water3D _river{};
      Water3D _waterfall{};
      std::vector<Vec3> _billboard_pos;
      std::vector<DemoCarLightObj*> _car_lights;
      Material3D _tree_billboard_mat{};
      uint16_t* _crate_tex{nullptr};
      uint16_t* _tree_tex{nullptr};
      uint8_t* _water_pcm{nullptr};
      IGameObject3D* _car{nullptr};
      uint32_t _back_down_ms{0};
      float _draw_dist{0.0f};
      float _fog_level{0.0f};
      float _master_vol{100.0f};
      int8_t _headlight_idx{-1};
      int8_t _taillight_idx{-1};
      int8_t _streetlamp_idx{-1};
      uint8_t _debug_view_mode{0};
      bool _headlight_on{true};
      bool _shadows_on{true};
      bool _ok_was_down{false};
      bool _ok_used_as_modifier{false};
      bool _back_was_down{false};
      bool _back_used_as_modifier{false};
      bool _back_up_was_down{false};
      bool _block_car_input{false};
    };
  }  // namespace demo3d
}  // namespace pixeler

#endif  // ENGINE3D_DEMO_ENABLED
