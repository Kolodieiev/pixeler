#pragma once

#include "context/IContext.h"
#include "widget/menu/FixedMenu.h"

namespace chess
{
  class ChessContext : public pixeler::IContext
  {
  public:
    /** @brief Відкриває меню режимів шахової гри. */
    ChessContext();

    /** @brief Звільняє меню разом із контейнером контексту. */
    ~ChessContext() override = default;

  protected:
    /**
     * @brief Дозволяє оновлення активного меню.
     *
     * @return Завжди true, оскільки обидва меню приймають ввід.
     */
    bool loop() override;

    /** @brief Викликає обробник активного меню. */
    void update() override;

  private:
    using StateHandler = void (ChessContext::*)();

    enum class MenuAction : uint8_t
    {
      NONE,
      SELECT,
      BACK
    };

    /** @brief Показує режими гри й налаштування. */
    void showMainMenu();

    /** @brief Показує рівні складності гри проти комп'ютера. */
    void showDifficultyMenu();

    /**
     * @brief Додає текстовий пункт до поточного меню.
     *
     * @param id Ідентифікатор пункту.
     * @param text Назва пункту.
     */
    void addMenuItem(uint16_t id, const char* text);

    /**
     * @brief Переміщує фокус або повертає команду активного меню.
     *
     * @return SELECT чи BACK для переходу, NONE за відсутності команди.
     */
    MenuAction readMenuAction();

    /** @brief Обробляє вибір режиму та повернення до списку ігор. */
    void handleMainInput();

    /** @brief Обробляє вибір складності та повернення до режимів гри. */
    void handleDifficultyInput();

    StateHandler _state_handler{&ChessContext::handleMainInput};
    pixeler::FixedMenu* _menu;
  };
}  // namespace chess
