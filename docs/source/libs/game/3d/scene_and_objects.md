### Сцена та 3D-об'єкти (`IGameScene3D`, `IGameObject3D`)

`IGameScene3D` та `IGameObject3D` зберігають ту саму архітектуру, що й у 2D-рушії: фабрика `createObject<T>()`, тригери (`onTriggered`), пауза (`_game_menu`), 2D HUD (`_game_UI`), асинхронна черга `post()` та бінарна серіалізація `DataStream`.

#### 1. Цикл одного кадру в `IGameScene3D::update()`

Щокадру сцена виконує фіксовану послідовність кроків — спочатку оновлює ігрову логіку, потім збирає всю 3D-геометрію, растеризує кадр на дисплей і в кінці малює 2D-інтерфейс (HUD) поверх 3D-картинки:

```mermaid
flowchart TD
    S["IGameScene3D::update()"] --> P{"На паузі?<br/>(_is_paused)"}
    P -- Так --> M["Малюємо _game_menu<br/>і виходимо"]
    P -- Ні --> Q["1. Черга post()"]
    Q --> U["2. Оновлення об'єктів<br/>__update(), видалення мертвих, onTriggered()"]
    U --> B["3. _renderer.beginFrame(_camera, _light)"]
    B --> D["4. Подання геометрії<br/>obj->__onDraw(), _terrain, onRenderExtra()"]
    D --> E["5. _renderer.endFrame()<br/>Тайлова растеризація → _display"]
    E --> H["6. 2D HUD<br/>_game_UI->onDraw() поверх 3D"]
```

Детальніше по кроках:
1. Якщо `_is_paused == true` — малюється `_game_menu` і цикл завершується.
2. Виконуються відкладені задачі з черги `post()`.
3. Для кожного об'єкта в `_game_objs`:
   * якщо `_is_alive == false` — об'єкт видаляється через швидкий swap-and-pop;
   * викликається `obj->__update()`;
   * якщо `_is_triggered == true` — викликається `onTriggered(obj->_trigger_ID)`.
4. Починається 3D-кадр: `_renderer.beginFrame(_camera, _light)`.
5. Для кожного об'єкта викликається `obj->__onDraw()` (подання меша в рендерер).
6. Автоматично малюється `_terrain`, після чого викликається `onRenderExtra()` (додаткові меші, вода `Water3D`, білборди, відлагоджувальні лінії).
7. `_renderer.endFrame()` виконує тайлову растеризацію та вивід у `_display`.
8. Поверх готового 3D-кадру малюється 2D-інтерфейс `_game_UI->onDraw()`.

#### 2. Що таке `Delta Time` і створення власного 3D-об'єкта

На різних сценах FPS може змінюватися (наприклад, 25 FPS у густому лісі й 50 FPS у чистому полі). Якщо рухати машину просто на `+0.5f` щокадру, у полі вона поїде вдвічі швидше!

Щоб швидкість гри не залежала від FPS, використовуйте **`dt = _scene.getDeltaTime()`** — це час (у секундах), який минув з попереднього кадру (наприклад, `0.033f` с при 30 FPS). Множте швидкість (в одиницях за секунду) на `dt`:
* `12.0f * dt` — машина завжди проїжджатиме рівно `12 метрів за секунду`;
* `110.0f * dt` — поворот завжди відбуватиметься зі швидкістю `110 градусів за секунду`.

```cpp
class CarObj : public pixeler::IGameObject3D
{
public:
  CarObj(uint32_t id, IGameScene3D& scene, SfxPlayer& audio)
      : IGameObject3D(id, TYPE_CAR, scene, audio)
  {
    setMeshVariant(0);
    setMaterialVariant(0);
    setColliderVariant(0);
    _physics.is_rigid = true;
  }

  size_t getDataSize() const override { return 0; }
  void serialize(DataStream&) const override {}
  void deserialize(DataStream&) override {}

protected:
  void __update() override
  {
    const float dt = _scene.getDeltaTime();

    if (_input.isHolded(BtnID::BTN_LEFT))
      _transform.rotate({0.0f, 110.0f * dt, 0.0f});

    if (_input.isHolded(BtnID::BTN_UP))
      _transform.translate(_transform.getForward() * (12.0f * dt));
  }
};
```

#### 3. Ієрархія об'єктів (`setParent`)

Один 3D-об'єкт можна прив'язати до іншого як дочірній — уявіть фари, колеса або турель, прикручені до корпусу машини:

```cpp
wheel->setParent(car);
wheel->setPos(-0.8f, 0.3f, 1.2f);  // Координати тепер відносно центру машини
```

Коли батьківський об'єкт їде, повертається або масштабується, усі дочірні об'єкти рухаються разом із ним автоматично (їхні локальні координати перераховуються відносно батька). Власником усіх об'єктів, доданих через `addObject()`, залишається сцена — вручну їх видаляти не потрібно.

#### 4. Колізії, тригери та Raycast

У 3D-іграх фізичні об'єкти зазвичай поділяються на два типи:
* **Тверді перешкоди (`_physics.is_rigid = true`)** — стіни, ящики, машини, які блокують рух і враховуються в перевірках `hasCollisionInBox()` та `raycast(..., rigid_only = true)`.
* **Тригери (`_trigger_ID`)** — невидимі або декоративні зони (чекпойнт, фініш, монета, двері), крізь які можна пройти, викликавши обробник сцени `onTriggered(trigger_id)`.

| 2D-метод (`IGameScene2D`) | 3D-метод (`IGameScene3D`) |
| :--- | :--- |
| `getObjByTypeInRect(...)` | `getObjByTypeInBox(types, AABB, exclude)` |
| `getObjByTypeInCircle(...)` | `getObjByTypeInSphere(types, center, radius, exclude)` |
| `hasCollisionInRect(...)` | `hasCollisionInBox(AABB, exclude)` |
| — | `raycast(origin, dir, max_dist, out_hit, types, rigid_only, exclude)` |

##### Сферичний колайдер (`_physics.collider_radius`)
За замовчуванням колізії обчислюються по коробці `AABB`. Для круглих або обертових об'єктів (кулі, бочки, монети, персонажі) задайте радіус сфери — тоді зіткнення перевірятимуться рівномірно з усіх боків:

```cpp
_physics.is_rigid = true;
_physics.collider_radius = 0.85f;
```

##### Що таке `raycast` (трасування променя)
Уявіть лазерну указку: ви світите тонким невидимим променем із точки `origin` у напрямку `dir` на довжину `max_dist`, і рушій повертає **перший об'єкт**, у який влучив промінь, точну відстань `hit.distance` і 3D-координати точки влучання `hit.point`:

```text
  [Гравець] ══════════════════════════► X [Стіна / Ворог]
   origin       промінь (dir)        hit.point (hit.distance)
```

Це універсальний інструмент для стрільби, перевірки «чи бачить ворог гравця», визначення перешкоди перед бампером або пошуку землі під ногами:

```cpp
RayHit3D hit;
if (_scene.raycast(_transform.getPosition(), _transform.getForward(), 30.0f, hit, {}, true, this))
{
  // Перед нами об'єкт hit.obj на відстані hit.distance у точці hit.point
}
```
