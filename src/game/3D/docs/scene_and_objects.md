# Сцена та 3D-об'єкти (`IGameScene3D` і `IGameObject3D`)

Якщо ти вже писав ігри на `IGameScene2D` та `IGameObject2D`, то тут майже все знайоме — життєвий цикл, фабрика `createObject<T>()`, тригери, пауза, `post()`, UI та серіалізація працюють точно так само.

---

## 1. Цикл одного кадру в `IGameScene3D::update()`

Коли твій контекст викликає `scene->update()`, відбувається наступне:
1. Якщо `_is_paused == true` — малюється `_game_menu` і цикл завершується.
2. Виконуються відкладені задачі з черги `post()`.
3. Для кожного об'єкта в `_game_objs`:
   - Якщо `_is_alive == false` — об'єкт видаляється (через швидкий swap-and-pop).
   - Викликається `obj->__update()` (ігрова логіка).
   - Якщо `_is_triggered == true` — викликається `onTriggered(obj->_trigger_ID)`.
4. Починається 3D-кадр: `_renderer.beginFrame(_camera, _light)`.
5. Для кожного об'єкта викликається `obj->__onDraw()` (він подає свій меш у рендерер).
6. Викликається `onRenderExtra()` (тут малюється ландшафт `Terrain3D` або інші додаткові меші).
7. `_renderer.endFrame()` — тайлова растеризація та вивід у `_display`.
8. Поверх готової 3D-картинки малюється 2D-інтерфейс `_game_UI->onDraw()`.

---

## 2. Створення власного 3D-об'єкта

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
    const float dt = _scene.getDeltaTime();  // Час кадру в секундах (однакова швидкість на ПК і ESP32!)

    // Поворот і рух уперед:
    if (_input.isHolded(BtnID::BTN_LEFT))
      _transform.rotate({0.0f, 110.0f * dt, 0.0f});

    if (_input.isHolded(BtnID::BTN_UP))
      _transform.translate(_transform.getForward() * (12.0f * dt));
  }
};
```

---

## 3. Ієрархія об'єктів (`setParent`)

У 3D часто потрібно «приклеїти» один об'єкт до іншого (наприклад, фари або колеса до кузова машини). Для цього достатньо викликати:
```cpp
wheel->setParent(car);
wheel->setPos(-0.8f, 0.3f, 1.2f);  // Координати тепер ВІДНОСНО машини!
```
Коли машина їде і повертає, колесо автоматично рухається й повертає разом із нею. При цьому **власником усіх об'єктів залишається сцена** (тобі не треба видаляти їх вручну).

---

## 4. Колізії та Raycast

| 2D-метод (`IGameScene2D`) | 3D-метод (`IGameScene3D`) |
| :--- | :--- |
| `getObjByTypeInRect(...)` | `getObjByTypeInBox(types, AABB, exclude)` |
| `getObjByTypeInCircle(...)` | `getObjByTypeInSphere(types, center, radius, exclude)` |
| `hasCollisionInRect(...)` | `hasCollisionInBox(AABB, exclude)` |
| *(новий у 3D)* | `raycast(origin, dir, max_dist, out_hit, types, rigid_only, exclude)` |

### Сферичний колайдер (`_physics.collider_radius`)
За замовчуванням колізії об'єкта рахуються по його прямокутній коробці **AABB** (вирівняній по осях світу). Для круглих або обертових об'єктів (кулі, бочки, монети) AABB має «невидимі кути», які при обертанні ще більше розширюються. Щоб колізія була точною й круглою з усіх боків, достатньо задати радіус сфери:
```cpp
_physics.is_rigid = true;
_physics.collider_radius = 0.85f;  // Точна сфера замість куба AABB
```

### Приклад Raycast (стрільба або перевірка перешкоди попереду):
```cpp
RayHit3D hit;
if (_scene.raycast(_transform.getPosition(), _transform.getForward(), 30.0f, hit, {}, true, this))
{
  // Перед нами об'єкт hit.obj на відстані hit.distance у точці hit.point!
}
```
