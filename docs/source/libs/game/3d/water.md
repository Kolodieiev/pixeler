### Вода та напівпрозорість (`Water3D` і `is_translucent`)

Вода в Pixeler 3D реалізована в стилі класичної PS1-графіки: анімована сітка хвиль із напівпрозорим змішуванням RGB565, крізь яку видно підводний рельєф, береги та занурені об'єкти.

#### 1. Як працює напівпрозорість у `Renderer3D`

Будь-який матеріал (`Material3D`) можна зробити напівпрозорим (вода, віконне скло, силові поля) одним прапором:

```cpp
Material3D water_mat;
water_mat.color = 0x1D5F;                 // Бірюзово-синій (RGB565)
water_mat.mode = RENDER_GOURAUD_SHADED;   // Плавні відблиски хвиль
water_mat.is_translucent = true;          // 50/50 змішування з фоном
water_mat.double_sided = true;            // Видно і зверху, і з-під води
```

**Чому це працює без артефактів?** Щоб змішати колір води з дном озера, дно вже має бути намальоване на екрані. Тому `Renderer3D` автоматично складає напівпрозорі трикутники в окремий тайловий список і малює їх **після всіх непрозорих об'єктів**.

Для змішування використовується швидкий 50% бленд RGB565 (`((dst & 0xF7DE) + (src & 0xF7DE)) >> 1`) без множень і ділень. Z-буфер при цьому гарантує, що береги й об'єкти над водою коректно перекривають водну поверхню, а все під водою просвічується крізь неї.

::: {note}
Не плутайте `is_translucent` (напівпрозоре скло/вода 50/50) з `has_transparency` (вирізні прозорі пікселі `COLOR_TRANSPARENT` для дерев, трави та ґрат). Детальніше — у [Текстури та UV-розгортка](textures.md).
:::

#### 2. Як створюється ілюзія живої води (`Water3D`)

`Water3D` поєднує два легкі для мікроконтролера прийоми:
1. **Геометричні хвилі** — сітка поверхні розбивається на трикутники, і щокадру в `update(dt)` висота кожної вершини плавно коливається за синусоїдою. Одночасно перераховуються нормалі, тому світло сонця створює «живі» відблиски на гребенях хвиль.
2. **Прокрутка текстури (UV-скролінг)** — якщо на воду накладено текстуру, рушій щокадру трохи зсуває її UV-координати, як конвеєрну стрічку. Завдяки автоматичному зацикленню текстур виникає переконливий ефект течії річки або падіння водоспаду.

##### Швидке додавання водойми

```cpp
#include "lib/game/3D/terrain/Water3D.h"

// У класі сцени:
Water3D _lake;

// У конструкторі сцени (після побудови Terrain3D із заглибленням для дна):
_lake.create(0.0f, 0.0f, 26.0f, 26.0f, -0.35f, 12, 12);
_lake.setWaveParams(0.14f, 0.65f, 2.4f);  // Амплітуда, частота, швидкість хвиль

// У update() сцени (оновлює хвилі й нормалі для відблисків):
_lake.update(getDeltaTime(), &getDiagnostics());

// У onRenderExtra() сцени:
_lake.render(_renderer);
```

#### 3. Текстурована вода з прокруткою UV

```cpp
Material3D& mat = _lake.getMaterial();
mat.texture = water_tex_ptr;
mat.tex_w = 32;
mat.tex_h = 32;
mat.mode = RENDER_TEXTURED_FLAT;
mat.is_translucent = true;

_lake.setUvScroll(0.35f, 0.20f);  // Плавна течія текстури по U та V
```

#### 4. Течія та водоспад

##### Річка або підводний потік із течією

```cpp
// Задаємо напрямок і швидкість течії (одиниць/с):
_river.setFlowVelocity({3.0f, 0.0f, 0.0f});

// У __update() персонажа або машинки:
const Vec3 flow = _river.getFlowAt(_transform.getPosition());
if (flow.lengthSq() > 0.0f)
  _transform.translate(flow * dt);
```

##### Водоспад (`createWaterfall`)

```cpp
Water3D _waterfall;
// Верхній центр, ширина 4 м, висота 7 м, поворот 0° (вздовж +Z):
_waterfall.createWaterfall({0.0f, 6.5f, -15.0f}, 4.0f, 7.0f, 0.0f, 6, 8);
_waterfall.setFlowVelocity({0.0f, -4.0f, 1.5f});  // Зносить вниз і вперед під струменем
```

У `update()` викликайте `_waterfall.update(dt)`, а в `onRenderExtra()` — `_waterfall.render(_renderer)`.

#### 5. Додавання озер, річок і водоспадів із Blender

1. **Статична напівпрозора вода або скло (без коду):** додайте площину, у матеріалі `Principled BSDF` зменште `Alpha` (наприклад, до `0.5`) або у правій панелі **Object Properties → Custom Properties → New** додайте поле `is_translucent = true`. `SceneLoader3D` завантажить її напівпрозорою автоматично.
2. **Живе озеро або річка (`Water3D`):** поставте `Empty` (або `Plane` `1×1`, розтягнутий масштабом) у центрі водойми:
   * `Location` — центр і рівень води (`Y`);
   * `Scale X / Z` — ширина й довжина водойми;
   * через **Object Properties → Custom Properties → New** додайте `type_id = TYPE_WATER` (опціонально `sound = "water.wav"` — звук озера причепиться автоматично).
3. **Водоспад (`createWaterfall`):** поставте `Empty` у верхньому центрі уступу:
   * `Location` — верхній край водоспаду;
   * `Scale X` — ширина потоку, `Scale Y` — висота падіння;
   * `Rotation Z` у Blender — напрямок водоспаду (у `.p3s` це `desc.rot[1]`);
   * через **Object Properties → Custom Properties → New** додайте `type_id = TYPE_WATERFALL` (опціонально `sound = "waterfall.wav"` для 3D-шуму водоспаду).
4. **Фабрика в `SceneLoader3D::loadScene()`:**

```cpp
if (desc.type_id == TYPE_WATER)
{
  _lake.create(desc.pos[0], desc.pos[2], desc.scale[0], desc.scale[2], desc.pos[1]);
  _lake.setFlowVelocity({2.0f, 0.0f, 0.0f});  // якщо річка з течією
  return nullptr;
}
if (desc.type_id == TYPE_WATERFALL)
{
  _waterfall.createWaterfall({desc.pos[0], desc.pos[1], desc.pos[2]}, desc.scale[0], desc.scale[1], desc.rot[1]);
  return nullptr;
}
```

#### 6. Перевірка занурення та продуктивність

```cpp
if (_lake.isUnderwater(car_pos))
{
  // Машина у воді — зменшуємо швидкість або програємо плескіт
}
```

Для перевірки точної висоти хвилі в точці є `_lake.getWaveHeightAt(x, z)`. Для ESP32-S3 оптимальна сітка водойми — `8×8`..`12×12` клітинок (128–288 трикутників), що оновлюється за `0.1–0.3 мс`. У звіті `Diagnostics3D` окремо показуються `water` (час оновлення) та `trans` (кількість напівпрозорих пікселів).
