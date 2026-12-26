# Вода та напівпрозорість (`Water3D` і `is_translucent`)

У Pixeler 3D вода побудована в стилі класичної **Tomb Raider (PS1)** — жива анімована сітка хвиль із напівпрозорим змішуванням RGB565, крізь яку видно підводний рельєф, береги та занурені об'єкти.

---

## 1. Як працює напівпрозорість у `Renderer3D`

Будь-який матеріал (`Material3D`) можна зробити напівпрозорим (вода, скло, силові поля) одним прапором:

```cpp
Material3D water_mat;
water_mat.color = 0x1D5F;                 // Бірюзово-синій (RGB565)
water_mat.mode = RENDER_GOURAUD_SHADED;   // Плавні відблиски хвиль
water_mat.is_translucent = true;          // 50/50 змішування з фоном
water_mat.double_sided = true;            // Видно і зверху, і з-під води
```

- У рендерері напівпрозорі трикутники потрапляють в окремий тайловий список і **автоматично малюються після всіх непрозорих об'єктів**.
- Для змішування використовується швидкий 3-інструкційний 50% бленд RGB565 (`((dst & 0xF7DE) + (src & 0xF7DE)) >> 1`) — без жодного множення чи ділення.
- Z-буфер гарантує, що пагорби, береги й об'єкти, які виступають над водою, коректно перекривають водну поверхню, а все під водою просвічується крізь неї.

---

## 2. Швидке додавання водойми (`Water3D`)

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

---

## 3. Текстурована вода з прокруткою UV

Якщо хочеш текстуру води (як у Tomb Raider із рухомим візерунком):

```cpp
Material3D& mat = _lake.getMaterial();
mat.texture = water_tex_ptr;
mat.tex_w = 32;
mat.tex_h = 32;
mat.mode = RENDER_TEXTURED_FLAT;
mat.is_translucent = true;

_lake.setUvScroll(0.35f, 0.20f);  // Плавна течія текстури по U та V
```

---

## 4. Течія (потік, що зносить гравця) та Водоспад

### Річка або підводний потік із течією
```cpp
// Задаємо напрямок і швидкість течії (одиниць/с):
_river.setFlowVelocity({3.0f, 0.0f, 0.0f});

// У __update() персонажа або машинки:
const Vec3 flow = _river.getFlowAt(_transform.getPosition());
if (flow.lengthSq() > 0.0f)
  _transform.translate(flow * dt);  // Течія плавно зносить гравця!
```

### Водоспад (`createWaterfall`)
```cpp
Water3D _waterfall;
// Верхній центр, ширина 4 м, висота 7 м, поворот 0° (вздовж +Z):
_waterfall.createWaterfall({0.0f, 6.5f, -15.0f}, 4.0f, 7.0f, 0.0f, 6, 8);
_waterfall.setFlowVelocity({0.0f, -4.0f, 1.5f});  // Зносить вниз і вперед, якщо зайти під струмінь
```
У `update()` викликай `_waterfall.update(dt)`, а в `onRenderExtra()` — `_waterfall.render(_renderer)`.

---

## 5. Як додавати озера, річки та водоспади прямо в Blender?

У Blender ти розставляєш усе **візуально**, а в C++ фабрика сцени створює `Water3D` за координатами з `.p3s`:

1. **Статична напівпрозора вода або скло (взагалі без коду):**
   - У Blender додай площину води (або вікно), у матеріалі **`Principled BSDF`** зменш **`Alpha`** (наприклад, до `0.5`) або додай Custom Property `is_translucent = true`.
   - `SceneLoader3D` автоматично завантажить її напівпрозорою.
2. **Живе озеро або річка з течією (`Water3D`):**
   - Постав у Blender **`Empty`** (або `Plane` розміром `1×1`, розтягнутий масштабом) у центрі водойми:
     - `Location` — центр і висота рівня води (`Y`);
     - `Scale X / Z` — ширина й довжина водойми;
     - Custom Property: `type_id = TYPE_WATER` (плюс за бажанням `sound = "water.wav"` — звук озера причепиться автоматично!).
3. **Водоспад (`createWaterfall`):**
   - Постав **`Empty`** у **верхньому центрі** уступу, звідки падає вода:
     - `Location` — верхній край водоспаду;
     - `Scale X` — ширина потоку, `Scale Y` — висота падіння;
     - `Rotation Z` (у Blender) — напрямок, куди дивиться водоспад (у `.p3s` це `desc.rot[1]`);
     - Custom Property: `type_id = TYPE_WATERFALL` (і `sound = "waterfall.wav"` для 3D-шуму водоспаду!).
4. **У фабриці `SceneLoader3D::loadScene(..., factory)` в C++:**
   ```cpp
   if (desc.type_id == TYPE_WATER)
   {
     _lake.create(desc.pos[0], desc.pos[2], desc.scale[0], desc.scale[2], desc.pos[1]);
     _lake.setFlowVelocity({2.0f, 0.0f, 0.0f});  // якщо це річка з течією
     return nullptr;
   }
   if (desc.type_id == TYPE_WATERFALL)
   {
     _waterfall.createWaterfall({desc.pos[0], desc.pos[1], desc.pos[2]}, desc.scale[0], desc.scale[1], desc.rot[1]);
     return nullptr;
   }
   ```

---

## 6. Перевірка занурення (`isUnderwater` і `getWaveHeightAt`)

```cpp
if (_lake.isUnderwater(car_pos))
{
  // Машина заїхала у воду — зменшуємо швидкість або програємо звук плескоту
}
```

> **Порада для ESP32-S3**: для водойми середнього розміру оптимальна сітка `8×8`..`12×12` клітинок (128–288 трикутників) — оновлення хвиль займає менше `0.1–0.3 мс`, а в лозі діагностики окремо відображаються `water` (час оновлення) та `trans` (кількість напівпрозорих пікселів).
