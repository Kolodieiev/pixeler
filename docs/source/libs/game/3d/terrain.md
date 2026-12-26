### 3D-ландшафт по карті висот (`Terrain3D`)

Клас `Terrain3D` будує тривимірний рельєф (пагорби, спуски, трампліни) на основі **карти висот (Heightmap)** та автоматично інтегрований у `IGameScene3D` (поле `_terrain`).

#### 1. Карта висот та чанки

Карта висот — це 2D-сітка (`grid_w × grid_d`), де в кожній клітинці записано висоту поверхні `Y`:

```text
0  0  1  2  1  0
0  1  3  4  2  0   -->  Terrain3D піднімає вершини сітки на вказану висоту
0  0  1  2  1  0        та з'єднує їх трикутниками у 3D-рельєф
```

Для економії ресурсів `Terrain3D` автоматично розбиває карту на квадратні **чанки** (за замовчуванням `8×8` клітинок). Кожен чанк — окремий `Mesh3D`, тому невидимі ділянки миттєво відсікаються через Frustum Culling.

#### 2. Створення ландшафту

Ландшафт можна побудувати з масиву `float` (`buildFromFloats`) або компактного масиву `uint8_t` (`0..255`, `buildFromBytes`):

```cpp
// Приклад процедурних пагорбів 17x17 вершин (крок 4 м -> траса 64x64 м):
constexpr uint16_t W = 17;
constexpr uint16_t D = 17;
float heights[W * D];

for (uint16_t z = 0; z < D; ++z)
  for (uint16_t x = 0; x < W; ++x)
    heights[z * W + x] = sinf(x * 0.5f) * 1.5f + cosf(z * 0.4f) * 1.2f;

_terrain.buildFromFloats(heights, W, D, 4.0f, 8);

Material3D grass;
grass.color = COLOR_DARKGREEN;
grass.mode = RENDER_FLAT_SHADED;
_terrain.setMaterial(grass);
```

`IGameScene3D::update()` малює `_terrain` автоматично — додатково викликати рендеринг не потрібно.

#### 3. Позиціонування на схилі (`getHeightAt`, `getNormalAt`, `canClimb`)

* `_terrain.getHeightAt(x, z)` — за `O(1)` повертає точну висоту поверхні `Y` у точці `(x, z)`.
* `_terrain.getNormalAt(x, z)` — повертає вектор нормалі схилу (для нахилу корпусу транспорту по Pitch/Roll).
* `_terrain.canClimb(from_pos, to_x, to_z, max_slope_deg)` та `IGameObject3D::canMoveToOnTerrain(x, z)` (використовує `_physics.max_slope_deg`, за замовчуванням `45°`) — забороняють підйом на надто круті схили й скелі, але завжди дозволяють спуск вниз, щоб об'єкт не застрягав.

```cpp
Vec3 pos = car->getPos();
pos.y = _terrain.getHeightAt(pos.x, pos.z) + 0.4f;  // +0.4f — висота підвіски
car->setPos(pos);
```

#### 4. Великі карти в PSRAM і тіні від рельєфу

* Для великих карт на ESP32-S3 уникайте великих масивів на стеку — викликайте `allocateGrid(w, d, cell_size)`, заповнюйте буфер у PSRAM через `getMutableHeights()` і перебудовуйте сітку викликом `rebuildChunks()`.
* `IGameScene3D` автоматично передає `_terrain` у рендерер для розрахунку тіней від точкових і направлених джерел світла (`Terrain3D::isRayOccluded()`): пагорби й береги перекривають промені фар і ліхтарів для об'єктів позаду них.
