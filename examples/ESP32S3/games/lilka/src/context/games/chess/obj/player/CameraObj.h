#pragma once

#include "lib/game/2D/IGameObject2D.h"

namespace chess
{
  using namespace pixeler;

  class CameraObj : public IGameObject2D
  {
  public:
    /**
     * @brief Створює нерухому точку прив'язки камери до шахової дошки.
     *
     * @param id Ідентифікатор об'єкта.
     * @param[in,out] game_scene Сцена, якій належить камера.
     * @param[in,out] audio Програвач звукових ефектів сцени.
     */
    explicit CameraObj(uint32_t id, IGameScene2D& game_scene, SfxPlayer& audio);

    /** @brief Звільняє об'єкт камери. */
    ~CameraObj() override = default;

    /** @brief Зберігає нерухоме положення камери. */
    void __update() override;

    /**
     * @brief Не записує даних, оскільки камера не має змінного стану.
     *
     * @param[out] ds Потік для збереження стану.
     */
    void serialize(DataStream& ds) const override;

    /**
     * @brief Не зчитує даних для нерухомої камери.
     *
     * @param[in,out] ds Потік збереженого стану.
     */
    void deserialize(DataStream& ds) override;

    /**
     * @brief Повертає розмір збереженого стану камери.
     *
     * @return Завжди 0 байтів.
     */
    size_t getDataSize() const override;
  };
}  // namespace chess
