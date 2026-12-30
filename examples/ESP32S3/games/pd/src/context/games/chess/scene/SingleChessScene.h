#pragma once

#include "IChessScene.h"

namespace chess
{
  class SingleChessScene : public IChessScene
  {
  public:
    /**
     * @brief Створює партію для двох гравців на одному пристрої.
     *
     * @param[in,out] stored_objs Буфер обміну даними між сценами.
     */
    explicit SingleChessScene(DataStream& stored_objs);

    /** @brief Звільняє ресурси партії разом із базовою сценою. */
    ~SingleChessScene() override = default;

    /** @brief Обробляє ввід з урахуванням повороту дошки та оновлює сцену. */
    void update() override;

  protected:
    /**
     * @brief Ігнорує тригери, яких немає в локальній партії.
     *
     * @param id Ідентифікатор тригера.
     */
    void onTriggered(uint16_t id) override;
  };
}  // namespace chess
