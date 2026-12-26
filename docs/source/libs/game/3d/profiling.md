### Профілювання та діагностика (`Diagnostics3D`)

Вбудований модуль діагностики `Diagnostics3D` показує, на які етапи кадру витрачається процесорний час, як працює відсікання геометрії та скільки пам'яті займають буфери на ESP32-S3.

#### 1. Увімкнення та налаштування (`config.hpp`)

Параметри знаходяться в `src/lib/game/3D/config.hpp`:

```cpp
#define ENGINE3D_DIAGNOSTICS_ENABLED 1  // 1 — увімкнути профілювання; 0 — повністю вирізати з компіляції
#define ENGINE3D_IRAM_ENABLED 0         // 1 — розмістити гарячі функції растеризатора в IRAM на ESP32
```

::: {important}
При `ENGINE3D_DIAGNOSTICS_ENABLED 0` усі поля, лічильники та вимірювання часу повністю виключаються препроцесором — у релізній прошивці немає жодного байта зайвої RAM та жодного такту CPU на профілювання.
:::

У цьому ж файлі задаються ліміти пулів пам'яті (`TILE_SIZE`, `DEFAULT_TRIS_PSRAM`, `DEFAULT_TRIS_SRAM`, `DIAGNOSTICS_PERIOD_MS`).

#### 2. Читання звіту в журналі

Кожні 2 секунди (`DIAGNOSTICS_PERIOD_MS`) рушій автоматично виводить звіт через `log_i(...)`:

```text
3D diagnostics (80 frames in 2005 ms, 39.9 FPS):
  timings (avg us/frame, max frame 29400 us):
    total: 24800 | update: 420 | terrain: 1850 | objects: 920
    clear: 1200 | raster: 14500 | blit: 5400 | ui: 350
  geometry (avg/frame):
    meshes: 18 submitted, 11 frustum-culled | billboards: 0
    tris: 420 in -> 185 rendered (near-cull: 32, clip: 6, back-cull: 165, screen-cull: 32)
  raster (avg/frame):
    tiles: 54/80 active | bins: 410
    pixels: 62000 tested, 41000 z-passed (overdraw 1.51x) | flat: 41000, tex: 0
  memory: SRAM 4256 B | pools 142080 B | objects 6
```

Значення полів (для 30 FPS бюджет кадру = `33 333` мкс):
1. **`timings` (мкс/кадр):**
   * `update` — ігрова логіка об'єктів (`__update()`), фізика, тригери;
   * `terrain` / `objects` — трансформація вершин, відсікання та binning по тайлах;
   * `clear` — заливка фону неба й очищення Z-буфера тайлів;
   * `raster` — заповнення пікселів, Z-тест, текстури, туман (зазвичай найважчий етап);
   * `blit` — передача тайлів у `_display.drawBitmap(...)`;
   * `ui` — малювання 2D HUD поверх 3D-кадру;
   * `water` / `anim` / `audio` — з'являються, коли активні `Water3D`, `AnimatedMesh3D` або `Audio3D` (`N srcs`).
2. **`geometry`:**
   * `meshes: submitted / frustum-culled / dist-culled / tex-lod` — статистика відсікання камерою, дальністю (`RenderLod3D`) і спрощення текстур;
   * `tris: in -> rendered` — кількість трикутників після `near-cull`, `clip`, `back-cull` і `screen-cull`;
   * `point lights: N active, M tris shaded, T us/frame` — навантаження точкових/направлених ламп;
   * `OVERFLOWS` — попередження про нестачу лімітів `DEFAULT_TRIS_*` або `DEFAULT_BINS_*` у `config.hpp`.
3. **`raster`:**
   * `tiles: active/total` — скільки тайлів `32×32` містили трикутники;
   * `overdraw` — співвідношення `pixels_tested / pixels_z_passed` (`1.0x` — без перекриттів, `3.0x+` — значне перекриття об'єктів);
   * `flat` / `tex` / `trans` — розподіл пікселів між плоским/Gouraud, текстурованим та напівпрозорим рендерингом.
4. **`memory`:** точний обсяг внутрішньої SRAM (тайли) та пулів (PSRAM або SRAM).

#### 3. Чек-лист оптимізації

| Симптом у звіті | Рекомендовані дії |
| :--- | :--- |
| Високий `raster` (`> 15 000` мкс) | Зменште `far_z` + увімкніть туман; використовуйте `RENDER_FLAT_SHADED` і `texture_lod_distance` для далеких/дрібних об'єктів; зменште великі перекриті меші. |
| Високий `objects` або `terrain` | Спростіть моделі в Blender (менше трикутників); зменште кількість чанків або збільште `cell_size` у `Terrain3D`. |
| Високий `overdraw` (`> 2.5x`) | Перевірте, чи немає зайвих `double_sided = true` на закритих моделях; не ставте великі прозорі об'єкти на весь екран. |
| Високий `clear` | Якщо градієнт неба не критичний, вимкніть `_light.enable_sky_gradient = false` — однотонний фон чиститься швидкою 32-бітною заливкою. |
| З'явився `OVERFLOWS` | Збільште `DEFAULT_TRIS_*` / `DEFAULT_BINS_*` у `config.hpp` (або передайте більші ліміти в `_renderer.init(...)`) чи спростіть сцену. |

#### 4. Візуальна діагностика у грі

1. **Глобальний Wireframe** (`_renderer.setForceWireframe(true)`) — показує лише ребра трикутників на всій сцені, щоб швидко виявити занадто густі сітки.
2. **Підсвітка важких об'єктів** (`_renderer.setHighlightHeavy(true, warn_bins, crit_bins, min_tris)`, доступна при `ENGINE3D_DIAGNOSTICS_ENABLED == 1`):
   * об'єкти з `< min_tris` видимих трикутників не підсвічуються;
   * середнє навантаження (`>= warn_bins` тайл-записів) — жовта 3D-рамка AABB;
   * критичне навантаження (`>= crit_bins`) — червона 3D-рамка AABB.

```cpp
_renderer.setHighlightHeavy(true, 80, 200, 24);
```
