### Сцена та 3D-об'єкти (`IGameScene3D`, `IGameObject3D`)

`IGameScene3D` та `IGameObject3D` зберігають ту саму архітектуру, що й у 2D-рушії: фабрика `createObject<T>()`, тригери (`onTriggered`), пауза (`_game_menu`), 2D HUD (`_game_UI`), асинхронна черга `post()` та бінарна серіалізація `DataStream`.

#### 1. Цикл одного кадру в `IGameScene3D::update()`

1. Якщо `_is_paused == true` — малюється `_game_menu` і цикл завершується.
2. Виконуються відкладені задачі з черги `post()`.
3. Для кожного об'єкта в `_game_objs`:
   * якщо `_is_alive == false` — об'єкт видаляється через швидкий swap-and-pop;
   * викликається `obj->__update()`;
   * якщо `_is_triggered == true` — викликається `onTriggered(obj->_trigger_ID)`.
4. Починається 3D-кадр: `_renderer.beginFrame(_camera, _light)`.
5. Для кожного об'єкта викликається `obj->__onDraw()` (подання меша в рендерер).
6. Автоматично малюється `_terrain`, після чого викликається `onRenderExtra()` (додаткові меші, вода, відлагоджувальні лінії).
7. `_renderer.endFrame()` виконує тайлову растеризацію та вивід у `_display`.
8. Поверх готового 3D-кадру малюється 2D-інтерфейс `_game_UI->onDraw()`.

#### 2. Створення власного 3D-об'єкта

Використовуйте `_scene.getDeltaTime()` (час кадру в секундах), щоб швидкість руху була однаковою на ПК і на ESP32 незалежно від FPS:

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

Один 3D-об'єкт можна прив'язати до іншого (наприклад, фари або колеса до кузова):

```cpp
wheel->setParent(car);
wheel->setPos(-0.8f, 0.3f, 1.2f);  // Координати тепер відносно машини
```

Коли батьківський об'єкт рухається й повертається, дочірні слідують за ним автоматично. Власником усіх об'єктів, доданих через `addObject()`, залишається сцена — вручну їх видаляти не потрібно.

#### 4. Колізії та Raycast

| 2D-метод (`IGameScene2D`) | 3D-метод (`IGameScene3D`) |
| :--- | :--- |
| `getObjByTypeInRect(...)` | `getObjByTypeInBox(types, AABB, exclude)` |
| `getObjByTypeInCircle(...)` | `getObjByTypeInSphere(types, center, radius, exclude)` |
| `hasCollisionInRect(...)` | `hasCollisionInBox(AABB, exclude)` |
| — | `raycast(origin, dir, max_dist, out_hit, types, rigid_only, exclude)` |

##### Сферичний колайдер (`_physics.collider_radius`)
За замовчуванням колізії обчислюються по коробці `AABB`. Для круглих або обертових об'єктів (кулі, бочки, монети) задайте радіус сфери:

```cpp
_physics.is_rigid = true;
_physics.collider_radius = 0.85f;
```

##### Приклад `raycast` (стрільба або перевірка перешкоди попереду)

```cpp
RayHit3D hit;
if (_scene.raycast(_transform.getPosition(), _transform.getForward(), 30.0f, hit, {}, true, this))
{
  // Перед нами об'єкт hit.obj на відстані hit.distance у точці hit.point
}
```
