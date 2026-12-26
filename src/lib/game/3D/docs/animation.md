# Анімація 3D-персонажів із Blender (`AnimatedMesh3D` і `.p3a`)

Для мікроконтролера **ESP32-S3** найнадійніший і найшвидший спосіб анімації персонажів (класика Quake 2 / PS1) — **вершинна ключова анімація (Vertex Keyframe Animation, формат `.p3a`)**.

---

## 1. Як це працює?

1. У **Blender** ти створюєш будь-яку анімацію персонажа: звичайний скелет (`Armature` з кістками), інверсну кінематику (IK), кілька дій (`Idle`, `Walk`, `Run`, `Jump`) у **Dope Sheet / NLA Editor**.
2. Експортуєш модель у **`.glb`** із увімкненою галочкою **`Animation`** (у блоці `Include` / `Animation`).
3. Конвертер **`tools/glb_to_pixeler.py`** на ПК сам прораховує скелет і «запікає» всі анімаційні кліпи у компактний бінарний файл **`.p3a` (формат `P3A1`)**:
   ```bash
   python3 src/pixeler/src/game/3D/tools/glb_to_pixeler.py fox.glb ./out_fox/ --tex-size 64 --anim-fps 12
   ```
   Скрипт створить `fox_anim_0.p3a` (усі кліпи в одному файлі!).
4. На **ESP32-S3** клас **`AnimatedMesh3D`** завантажує `.p3a` у PSRAM і щокадру просто робить швидку лінійну інтерполяцію (`lerp`) між двома сусідніми ключовими кадрами — **жодних важких матриць кісток на MCU**, анімація завжди плавна навіть на 60 FPS!

---

## 2. Використання `AnimatedMesh3D` у C++

```cpp
#include "lib/game/3D/mesh/AnimatedMesh3D.h"

class FoxObj : public pixeler::IGameObject3D
{
public:
  FoxObj(uint32_t id, IGameScene3D& scene, SfxPlayer& audio)
      : IGameObject3D(id, TYPE_FOX, scene, audio)
  {
    // Завантажуємо анімацію з SD-карти у PSRAM
    if (_anim.load("/models/fox_anim_0.p3a"))
    {
      _mat.color = 0xEB60;
      _mat.mode = RENDER_GOURAUD_SHADED;

      _mesh.mesh = &_anim.getMesh();
      _mesh.material = &_mat;
      _mesh.is_visible = true;

      // Запускаємо кліп за назвою з Blender (loop = true, плавний перехід 0.2 с)
      _anim.playByName("Walk", true, 0.2f);
    }
  }

  size_t getDataSize() const override { return 0; }
  void serialize(DataStream&) const override {}
  void deserialize(DataStream&) override {}

protected:
  void __update() override
  {
    const float dt = _scene.getDeltaTime();

    // Плавне перемикання кліпів (crossfade) за станом персонажа:
    if (_is_moving)
      _anim.playByName("Walk", true, 0.2f);
    else
      _anim.playByName("Idle", true, 0.2f);

    // Оновлюємо інтерпольовану позу (можна передати &_scene.getDiagnostics() для профілювання)
    _anim.update(dt);
  }

private:
  AnimatedMesh3D _anim;
  Material3D _mat;
  bool _is_moving{true};
};
```

---

## 3. Корисні методи `AnimatedMesh3D`

- `load(path)` — завантаження `.p3a` у PSRAM.
- `play(clip_idx, loop, blend_time)` / `playByName(name, loop, blend_time)` — запуск кліпу з плавним переходом (crossfade) від поточної пози.
- `setSpeed(scale)` — прискорення або сповільнення анімації (наприклад, залежно від швидкості бігу).
- `isFinished()` — перевірка, чи завершився одноразовий кліп (наприклад, удар або стрибок із `loop = false`).
- `allocate(...)` + `addClip(...)` + `getMutableFrame(...)` + `finalize()` — дозволяє створювати анімовані меші програмно прямо в C++ (приклад є в `DemoAnimalObj` у `DemoScene3D.cpp`).

---

## 4. Бюджет пам'яті на ESP32-S3

Кожна вершина в ключовому кадрі займає `24 байти` (`Vec3 pos + Vec3 normal`) у зовнішній **PSRAM**:
- Персонаж на **150 вершин** × **12 кадрів** (1 сек при 12 FPS) = **`43 КБ` PSRAM** і **`0 байт` внутрішньої SRAM**.
- Рекомендація для Blender: роби персонажів на **100–250 вершин** і запікай із `--anim-fps 10` або `12` — завдяки runtime-інтерполяції рух виглядатиме абсолютно плавно!
