#pragma once

#include "game/ui/IGameUI.h"

namespace chess
{
  class SceneUI : public pixeler::IGameUI
  {
  public:
    /** @brief Створює шар інтерфейсу шахової сцени. */
    SceneUI() = default;

    /** @brief Звільняє шар інтерфейсу. */
    ~SceneUI() override = default;

    /** @brief Залишає кадр без змін, оскільки підпис малює сама сцена. */
    void onDraw() override;
  };
}  // namespace chess
