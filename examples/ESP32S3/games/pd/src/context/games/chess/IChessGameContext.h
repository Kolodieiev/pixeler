#pragma once

#include "context/IContext.h"
#include "lib/game/2D/IGameScene2D.h"
#include "lib/game/DataStream.h"

namespace chess
{
  class IChessGameContext : public pixeler::IContext
  {
  public:
    /** @brief Готує буфер обміну між сценами й встановлює частоту процесора для гри. */
    IChessGameContext();

    /** @brief Звільняє буфер обміну після знищення сцени похідним контекстом. */
    ~IChessGameContext() override = default;

  protected:
    /**
     * @brief Визначає, чи потрібно оновлювати шаховий контекст.
     *
     * @return true для обробки поточного такту, false для його пропуску.
     */
    bool loop() override = 0;

    /** @brief Обробляє ввід та оновлює поточний стан гри. */
    void update() override = 0;

    pixeler::DataStream _stored_objs;
    pixeler::IGameScene2D* _scene{nullptr};
  };
}  // namespace chess
