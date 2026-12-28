### Анімація 3D-персонажів (`AnimatedMesh3D` і `.p3a`)

Для ESP32-S3 найшвидший спосіб анімації персонажів і тварин — **вершинна ключова анімація (Vertex Keyframe Animation, формат `.p3a`)**.

#### 1. Чому вершинна анімація, а не кістки на MCU?

У сучасних ПК-іграх використовується **скелетна анімація** (*Skeletal Skinning*): на кожному кадрі процесор рахує ієрархію матриць кісток і для кожної вершини змішує вплив 2–4 кісток. На мікроконтролері це занадто важко для CPU.

Натомість Pixeler 3D використовує підхід класичних ігор (як у *Quake II*, формат MD2):
* **На ПК (під час експорту):** ви анімуєте персонажа в Blender зі звичним скелетом (`Armature`). Конвертер `glb_to_pixeler.py` один раз прораховує скелет і зберігає готові «зліпки» позицій вершин — **ключові кадри (keyframes)** (наприклад, 10–12 зліпків на секунду).
* **На ESP32 (під час гри):** `AnimatedMesh3D` бере два сусідні ключові кадри й просто виконує лінійну інтерполяцію (`lerp`) — плавно пересуває кожну вершину від позиції A до позиції B. Навіть при 12 ключових кадрах на секунду рух на 30–60 FPS виглядає абсолютно плавним!

```text
  Ключовий кадр 1 (нога позаду)        Ключовий кадр 2 (нога попереду)
         o                                   o
        /|\    ──── lerp(t = 0.0..1.0) ──── /|\
        / \       (плавні проміжні кадри)   | \
```

А коли персонаж переходить з одного кліпу в інший (наприклад, `Idle → Walk`), рушій робить **кросфейд (crossfade)** — протягом `0.2 с` плавно змішує стару позу з новою, щоб модель не «смикалася» різко.

#### 2. Як працює пайплайн анімації

1. У **Blender** створіть скелет (`Armature`), інверсну кінематику (IK) і потрібні кліпи (`Idle`, `Walk`, `Run`, `Jump`) у Dope Sheet / NLA Editor.
2. Експортуйте модель у `.glb` із увімкненою галочкою `Animation` (у блоці `Include` / `Animation`).
3. Конвертер `src/lib/game/3D/tools/glb_to_pixeler.py` на ПК прораховує скелет і «запікає» всі кліпи в один компактний бінарний файл `fox_anim_0.p3a` (формат `P3A1`):
   ```bash
   python3 src/lib/game/3D/tools/glb_to_pixeler.py fox.glb ./out_fox/ --tex-size 64 --anim-fps 12
   ```
4. На мікроконтролері `AnimatedMesh3D` завантажує `.p3a` в PSRAM і щокадру оновлює вершини меша.

#### 3. Використання `AnimatedMesh3D` у C++

```cpp
#include "lib/game/3D/mesh/AnimatedMesh3D.h"

class FoxObj : public pixeler::IGameObject3D
{
public:
  FoxObj(uint32_t id, IGameScene3D& scene, SfxPlayer& audio)
      : IGameObject3D(id, TYPE_FOX, scene, audio)
  {
    if (_anim.load("/models/fox_anim_0.p3a"))
    {
      _mat.color = 0xEB60;
      _mat.mode = RENDER_GOURAUD_SHADED;

      _mesh.mesh = &_anim.getMesh();
      _mesh.material = &_mat;
      _mesh.is_visible = true;

      // Запуск кліпу за назвою з Blender (loop = true, crossfade = 0.2 с)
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

    if (_is_moving)
      _anim.playByName("Walk", true, 0.2f);
    else
      _anim.playByName("Idle", true, 0.2f);

    // Можна передати &_scene.getDiagnostics() другим аргументом для профілювання
    _anim.update(dt);
  }

private:
  AnimatedMesh3D _anim;
  Material3D _mat;
  bool _is_moving{true};
};
```

#### 4. Основні методи

* `load(path)` — завантаження `.p3a` у PSRAM.
* `play(clip_idx, loop, blend_time)` / `playByName(name, loop, blend_time)` — запуск кліпу з плавним переходом (crossfade) від поточної пози.
* `setSpeed(scale)` — прискорення або сповільнення анімації (наприклад, залежно від швидкості бігу).
* `isFinished()` — перевірка завершення одноразового кліпу (`loop = false`).
* `allocate(...)`, `addClip(...)`, `getMutableFrame(...)`, `finalize()` — програмне створення анімованих мешів у C++ (приклад є в `DemoAnimalObj` у `src/lib/game/3D/demo/DemoScene3D.cpp`).

#### 5. Бюджет пам'яті

Кожна вершина в ключовому кадрі займає `24 байти` (`Vec3 pos + Vec3 normal`) у зовнішній **PSRAM**:
* Персонаж на 150 вершин × 12 кадрів (1 с при 12 FPS) = **43 КБ PSRAM** і **0 байтів внутрішньої SRAM**.
* Оптимально робити персонажів на **100–250 вершин** і запікати з `--anim-fps 10` або `12` — завдяки runtime-інтерполяції рух залишається плавним.
