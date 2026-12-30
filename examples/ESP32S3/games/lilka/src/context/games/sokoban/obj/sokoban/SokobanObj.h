#pragma once

#include "../box/BoxObj.h"
#include "lib/game/2D/IGameObject2D.h"

using namespace pixeler;

namespace sokoban
{
  class SokobanObj : public IGameObject2D
  {
  public:
    SokobanObj(uint32_t id, IGameScene2D& game_scene, SfxPlayer& audio);
    virtual ~SokobanObj() override {}

    virtual void __update() override;
    virtual void serialize(DataStream& ds) const override;
    virtual void deserialize(DataStream& ds) override;
    virtual size_t getDataSize() const override;

    virtual void __onDraw() override;  // Необов'язковий метод

    void move(MovingDirection direction);

    // Додати вказівник на новий ящик на сцені. Комірник зможе перевіряти стан ящика по цьому вказівнику.
    void addBoxPtr(BoxObj* box_ptr);

  private:
    std::vector<BoxObj*> _boxes;

    const uint16_t PIX_PER_STEP{32};

    // Якщо можливо, переміститися самому в задані координати, та перемістити ящик
    void stepTo(uint16_t x, uint16_t y, uint16_t box_x_step, uint16_t box_y_step);
  };
}  // namespace sokoban
