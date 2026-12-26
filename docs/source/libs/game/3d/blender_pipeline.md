### Пайплайн Blender / Blockbench

Цей посібник описує створення 3D-моделей або цілих рівнів із текстурами, світлом, камерами та звуком у **Blender** або **Blockbench** і їх завантаження у Pixeler 3D.

* **Blender** — оптимальний для цілих рівнів/сцен (розстановка об'єктів, траси, камери, лампи, точки спавну, анімації).
* **Blockbench** — простий редактор для low-poly моделей із піксельними текстурами.

Обидва редактори підтримують вбудований експорт у `.glb` (glTF 2.0) без сторонніх плагінів.

#### 1. Підготовка моделі або рівня в Blender

1. Накладіть кольори або текстури через `Principled BSDF → Base Color`. Підтримуються багатоматеріальні об'єкти (наприклад, будинок, де стіни й дах мають різні матеріали на одному меші).
2. Ієрархія батьківства (parenting), матриці вузлів і від'ємний масштаб автоматично розгортаються у світові координати під час конвертації `glb_to_pixeler.py` (включно з лампами, камерами та джерелами звуку). Кольори `Base Color` і ламп автоматично конвертуються з лінійного простору glTF у sRGB. Для чистоти сітки все одно бажано виконувати `Ctrl+A → Apply Scale`.
3. Тримайте моделі low-poly: комфортна межа для ESP32-S3 — **~300–600 видимих трикутників** у кадрі (20–30+ FPS) і текстури `32×32` або `64×64`.
4. Щоб позначити ігрові властивості об'єкта (наприклад, що це «ворог» або «фінішний тригер»), у правій панелі Blender відкрийте **Object Properties → Custom Properties → New** та додайте потрібні поля вручну:
   * `type_id` — ціле число для фабрики сцени (наприклад, `1` = гравець, `2` = ворог, `3` = чекпойнт);
   * `is_rigid` (`true`/`false`) та `collider_radius` (`float > 0` — сферичний колайдер замість AABB);
   * `gouraud` (`true` — плавне затінення `RENDER_GOURAUD_SHADED`);
   * `is_translucent` (`true` — 50% напівпрозорість для води/скла; також підхоплюється автоматично при `Alpha < 1.0`);
   * `cast_shadows` (`true` на лампі `Point`/`Spot` — тіні від твердих об'єктів);
   * `trigger_id` — ціле число, якщо об'єкт викликає `onTriggered()`;
   * `sound`, `sound_radius`, `sound_min_dist`, `sound_volume`, `sound_loop`, `sound_pan` — 3D-джерела звуку (див. [Просторовий 3D-звук](audio.md)).

#### 2. Експорт у `.glb` і конвертація

У меню `File → Export → glTF 2.0 (.glb/.gltf)` увімкніть:
* **Format:** `glTF Binary (.glb)`;
* **Include:** `Custom Properties`, `Cameras`, `Punctual Lights` (Сонце `Sun` + до 4 ламп `Point`/`Spot` із кольором, інтенсивністю, напрямком і кутом конуса) та `Animation` за потреби;
* **Transform:** `+Y Up`;
* **Mesh:** `Apply Modifiers`, `UVs`, `Normals`.

Встановіть `pillow` для конвертації текстур у 16-бітні RGB565 `.bmp` і запустіть конвертер:

```bash
sudo apt install python3-pil
python3 src/lib/game/3D/tools/glb_to_pixeler.py my_level.glb ./out_level/ --tex-size 64
```

Скрипт створить у `./out_level/`:
* `my_level.p3s` — бінарний файл сцени (формат `P3S4`: об'єкти, камера, сонце, до 4 ламп `Point`/`Spot`, до 8 3D-джерел звуку);
* `mesh_0.p3m`, `mesh_1.p3m`, ... — компактні бінарні меші;
* `my_level_anim_0.p3a`, ... — запечені вершинні анімації (частота задається `--anim-fps 12`);
* `tex_0.bmp`, ... — 16-бітні RGB565 текстури `64×64` для `ResManager`.

Прапор `--header` додатково генерує `.h`-файл із C++ масивами для вбудовування моделі прямо у Flash без SD-карти.

#### 3. Завантаження сцени в C++ (`SceneLoader3D`)

Зберігайте `SceneLoader3D` як поле класу сцени, щоб завантажені меші жили протягом усього існування рівня:

```cpp
SceneLoader3D _loader;

// У конструкторі сцени:
_loader.loadScene("/levels/my_level.p3s", "/levels/", *this,
    [this](const P3SObjectDesc& desc, const Mesh3D* mesh, const Material3D& mat) -> IGameObject3D*
    {
      if (desc.type_id == TYPE_PLAYER_CAR)
      {
        auto* car = createObject<CarObj>();
        return car;
      }

      // Повертаємо nullptr -> SceneLoader3D автоматично створить StaticObject3D (декорацію)
      return nullptr;
    });
```

#### 4. Завантаження однієї моделі `.obj` або `.p3m`

```cpp
Mesh3D car_mesh;
MeshLoader3D::load("/models/car.p3m", car_mesh);  // Або "/models/car.obj"
```
