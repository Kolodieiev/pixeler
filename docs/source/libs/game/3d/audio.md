### Просторовий 3D-звук (`Audio3D` та `SoundSource3D`)

Менеджер просторового звуку `Audio3D` вбудований у `IGameScene3D` (доступний через `_audio3d` / `getAudio3D()`) і працює поверх мікшера `SfxPlayer`.

Можливості:
* Плавне квадратичне затухання гучності за відстанню `(1 - d/R)²`.
* Стереопанорама (ліво/право) відносно положення й напрямку камери.
* До **8 одночасних 3D-джерел** (`config3d::MAX_SOUND_SOURCES`).

#### 1. Додавання 3D-джерел звуку в коді

```cpp
// У конструкторі сцени (після _i2s_out.init(16000) + _i2s_out.enable()):
_sfx_player.startMix();

// 1. Постійний зациклений звук (озеро, вогнище, генератор):
SFX* water_sfx = new SFX(pcm_data, pcm_bytes);
int8_t lake_snd = _audio3d.addSource(
    water_sfx,
    {0.0f, -0.35f, 0.0f},  // Позиція у світі
    34.0f,                 // max_dist: далі 34 м не чутно
    8.0f,                  // min_dist: ближче 8 м грає на повну гучність
    65,                    // max_volume [0..100]
    true,                  // loop = true
    true);                 // enable_pan = true (стерео)

// 2. Одноразовий звук у точці (вибух, плескіт, удар — слот звільняється сам):
_audio3d.playOneShot(splash_template, car->getPos(), 25.0f, 2.0f, 90);

// 3. Рухоме джерело (оновлення позиції в onPreRender):
if (SoundSource3D* src = _audio3d.getSource(fox_steps_slot))
  src->position = fox->getPos();

// 4. Керування загальною гучністю та гучністю джерела (0..100%):
_audio3d.setMasterVolume(60);
_audio3d.setSourceVolume(lake_snd, 40);
```

`IGameScene3D::update()` автоматично викликає `_audio3d.update(_camera)` щокадру — вручну оновлювати його не потрібно.

#### 2. Імпорт 3D-джерел звуку з Blender (`.glb` → `.p3s`)

1. Поставте у Blender `Empty` (або оберіть наявний об'єкт — центр озера, вогнище) у потрібній точці сцени.
2. У правій панелі відкрийте **Object Properties → Custom Properties → New** і додайте потрібні поля вручну:
   * `sound` *(рядок, обов'язковий)* — ім'я `.wav`-файлу відносно папки асетів (наприклад, `"water_loop.wav"`).
   * `sound_radius` *(float, за замовчуванням `24.0`)* — максимальна дальність чутності.
   * `sound_min_dist` *(float, за замовчуванням `2.0`)* — радіус повної гучності.
   * `sound_volume` *(int `0..100`, за замовчуванням `80`)* — базова гучність.
   * `sound_loop` *(bool, за замовчуванням `true`)* — зациклення.
   * `sound_pan` *(bool, за замовчуванням `true`)* — стереопанорама.
3. Експортуйте `.glb` із увімкненою опцією `Custom Properties` і конвертуйте через `src/lib/game/3D/tools/glb_to_pixeler.py`.
4. Покладіть `.wav`-файл (16-біт PCM, 16 кГц) поруч із `.p3s` у папку `assets_dir` — `SceneLoader3D::loadScene()` автоматично завантажить його через `ResManager` (`AudioResource`) і запустить у `scene.getAudio3D()`.
