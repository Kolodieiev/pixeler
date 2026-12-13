#pragma once

#include "IChessScene.h"

namespace chess
{
  class AIChessScene : public IChessScene
  {
  public:
    enum Difficulty : uint8_t
    {
      EASY,
      NORMAL,
    };

    /**
     * @brief Створює партію, у якій комп'ютер грає чорними.
     *
     * @param[in,out] stored_objs Буфер обміну даними між сценами.
     * @param difficulty Рівень складності комп'ютерного суперника.
     */
    explicit AIChessScene(DataStream& stored_objs, Difficulty difficulty);

    /** @brief Звільняє ресурси партії разом із базовою сценою. */
    ~AIChessScene() override = default;

    /** @brief Обробляє ввід гравця або хід комп'ютера та оновлює сцену. */
    void update() override;

  protected:
    /**
     * @brief Ігнорує тригери, яких немає в партії проти комп'ютера.
     *
     * @param id Ідентифікатор тригера.
     */
    void onTriggered(uint16_t id) override;

  private:
    /**
     * @brief Виконує один із найкращих ходів чорних, вибраний рівноймовірно.
     */
    void moveComputer();

    const uint8_t _SEARCH_DEPTH;
  };
}  // namespace chess
