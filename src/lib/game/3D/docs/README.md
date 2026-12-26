# Документація 3D-рушія Pixeler (`src/pixeler/src/game/3D`)

Цей набір посібників написаний **для C++-розробника, який знайомий із 2D, але вперше починає роботу з 3D**. Усі складні 3D-поняття пояснюються простими словами, без зайвої академічної математики.

---

## Зміст документації

1. **[math.md](math.md)** — Система координат (`X/Y/Z`), вектори `Vec2`/`Vec3`, матриця `Mat4`, `Transform3D` та коробки колізій `AABB`.
2. **[mesh.md](mesh.md)** — З чого складається 3D-модель: вершини, трикутники, нормалі, UV-текстури, `Mesh3D`, `Material3D`, шаблони `MeshTemplate` та готові фігури `MeshPrimitives`.
3. **[render.md](render.md)** — Як працює 3D-камера (`Camera3D`), освітлення та туман (`Light3D`), Z-буфер і тайловий растеризатор `Renderer3D` для ESP32-S3.
4. **[scene_and_objects.md](scene_and_objects.md)** — `IGameScene3D`, `IGameObject3D`, ієрархія `setParent`, колізії та `raycast`.
5. **[blender_pipeline.md](blender_pipeline.md)** — Як робити моделі, текстури й цілі 3D-сцени в Blender / Blockbench, конвертувати їх скриптом і завантажувати на ESP32-S3.
6. **[terrain.md](terrain.md)** — Створення 3D-ландшафту по карті висот (`Terrain3D`) для гонок та відкритих світів.
7. **[water.md](water.md)** — Анімована напівпрозора вода в стилі Tomb Raider (`Water3D` та `is_translucent`).
8. **[animation.md](animation.md)** — Анімація 3D-персонажів із Blender (`AnimatedMesh3D`, формат `.p3a` та запікання скелета).
9. **[audio.md](audio.md)** — Просторовий 3D-звук (`Audio3D`, стереопанорама, затухання за відстанню та імпорт із Blender).
10. **[profiling.md](profiling.md)** — Профілювання та діагностика 3D-рушія (`config.hpp`, `Diagnostics3D`): таймінги етапів кадру, overdraw, відсікання та контроль пам'яті на ESP32-S3.

---

## Швидкий старт (мінімальна 3D-сцена за 30 рядків)

```cpp
#include "lib/game/3D/IGameScene3D.h"
#include "lib/game/3D/mesh/MeshPrimitives.h"

using namespace pixeler;

enum ObjType : uint16_t { TYPE_CUBE = 1 };

class SpinningCube : public IGameObject3D
{
public:
  SpinningCube(uint32_t id, IGameScene3D& scene, SfxPlayer& audio)
      : IGameObject3D(id, TYPE_CUBE, scene, audio)
  {
    setMeshVariant(0);
    setMaterialVariant(0);
  }

  size_t getDataSize() const override { return 0; }
  void serialize(DataStream&) const override {}
  void deserialize(DataStream&) override {}

protected:
  void __update() override
  {
    _transform.rotate({0.8f, 1.5f, 0.0f});  // Обертаємо куб кожен кадр
  }
};

class MyScene3D : public IGameScene3D
{
public:
  explicit MyScene3D(DataStream& ds) : IGameScene3D(ds)
  {
    // 1. Реєструємо шаблон куба
    MeshTemplate tmpl;
    tmpl.mesh_variants.push_back(MeshPrimitives::createCube(1.5f));
    Material3D mat;
    mat.color = COLOR_CYAN;
    mat.mode = RENDER_FLAT_SHADED;
    tmpl.material_variants.push_back(mat);
    registerMeshTemplate(TYPE_CUBE, std::move(tmpl));

    // 2. Ставимо камеру
    _camera.setPosition(0.0f, 1.5f, 4.5f);
    _camera.lookAt({0.0f, 0.0f, 0.0f});

    // 3. Додаємо куб на сцену
    auto* cube = createObject<SpinningCube>();
    addObject(*cube);
  }

  ~MyScene3D() override = default;

  void update() override
  {
    IGameScene3D::update();
  }
};
```
