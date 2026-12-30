#include "BoxObj.h"

#include "../../ResID.h"
#include "../TypeID.h"
#include "lib/game/2D/IGameScene2D.h"

namespace sokoban
{
  static const uint8_t VARIANT_BOX_NORMAL = 0;
  static const uint8_t VARIANT_BOX_DOCKED = 1;

  BoxObj::BoxObj(uint32_t id, IGameScene2D& game_scene, SfxPlayer& audio) : IGameObject2D(id, TYPE_BOX, game_scene, audio)
  {
    _layer = 1;  // Об'єкт повинен бути вище об'єктів точок щоб перекривати їх
    _sprite.has_img = true;
    setImgVariant(VARIANT_BOX_NORMAL);
    setGeometryVariant(0);
    _physics.pass_ability_mask = TILE_TYPE_GROUND;
    _physics.is_rigid = true;
  }

  void BoxObj::__update()
  {
  }

  void BoxObj::serialize(DataStream& ds) const
  {
  }

  void BoxObj::deserialize(DataStream& ds)
  {
  }

  size_t BoxObj::getDataSize() const
  {
    return 0;
  }

  bool BoxObj::moveTo(uint16_t x, uint16_t y)
  {
    bool has_point = false;  // Прапор який вказує, чи маємо ключову точку в координатах переміщення

    const std::array types = {(uint16_t)TYPE_BOX, (uint16_t)TYPE_BOX_DOCK};

    // Вибрати об'єкти ящиків та ключових точок на плитці куди повинен бути встановлений ящик
    std::vector<IGameObject2D*> objs = _scene.getObjByTypeAt(types, x, y, this);

    for (auto it = objs.begin(), last_it = objs.end(); it != last_it; ++it)
    {
      if ((*it)->getTypeID() == TYPE_BOX)  // Якщо знайдено об'єкт ящика, рух продовжувати не можна
        return false;

      if ((*it)->getTypeID() == TYPE_BOX_DOCK)  // Якщо об'єкт належить до типу BoxPointObj
        has_point = true;                       // Підіймаємо прапор, але не перериваємо цикл, щоб переконатися у відсутності ящика
    }

    if (!has_point && !_scene.canPass(*this, x, y))
      return false;

    _is_ok = has_point;
    setImgVariant(has_point ? VARIANT_BOX_DOCKED : VARIANT_BOX_NORMAL);

    // Якщо всі перевірки пройдено переміщуємо цей об'єкт ящика на нову плитку
    _x_global = x;
    _y_global = y;

    return true;
  }
}  // namespace sokoban
