#pragma once

#include "../obj/Board.h"
#include "lib/game/ui/IGameUI.h"
#include "widget/text/Label.h"

namespace chess
{
  class SceneUI : public pixeler::IGameUI
  {
  public:
    /**
     * @brief Створює підпис стану партії.
     *
     * @param board Дошка, стан якої відображається.
     */
    explicit SceneUI(const Board& board);

    /**
     * @brief Перемикає підпис між очікуванням суперника та станом партії.
     *
     * @param waiting true під час очікування готовності клієнта, false після його відповіді.
     */
    void setWaitingForOpponent(bool waiting);

    /** @brief Малює підпис після повороту дошки. */
    void onDraw() override;

  private:
    const Board& _BOARD;
    pixeler::Label _message_label;
    const char* _last_message{nullptr};
    bool _waiting{false};
  };
}  // namespace chess
