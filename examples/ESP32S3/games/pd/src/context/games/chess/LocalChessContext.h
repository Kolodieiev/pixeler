#pragma once

#include "IChessGameContext.h"
#include "scene/AIChessScene.h"

namespace chess
{
  class LocalChessContext : public IChessGameContext
  {
  public:
    /**
     * @brief Створює локальну партію проти комп'ютера або іншого гравця.
     *
     * @param player_count Кількість гравців: один проти комп'ютера або двоє на одному пристрої.
     * @param difficulty Рівень складності комп'ютерного суперника.
     */
    explicit LocalChessContext(uint8_t player_count, AIChessScene::Difficulty difficulty = AIChessScene::NORMAL);

    /** @brief Звільняє сцену, якщо партія ще активна. */
    ~LocalChessContext() override;

  protected:
    /**
     * @brief Дозволяє оновлення локальної партії.
     *
     * @return Завжди true, оскільки кожен такт передається сцені.
     */
    bool loop() override;

    /** @brief Оновлює сцену або повертає до меню шахів після завершення партії. */
    void update() override;
  };
}  // namespace chess
