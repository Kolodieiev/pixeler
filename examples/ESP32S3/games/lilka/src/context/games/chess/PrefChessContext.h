#pragma once

#include "../../KeyboardAdapter.h"
#include "context/IContext.h"
#include "widget/menu/FixedMenu.h"

namespace chess
{
  class PrefChessContext : public pixeler::IContext
  {
  public:
    /** @brief Відкриває налаштування шахової гри. */
    PrefChessContext();

    /** @brief Звільняє віджети разом із контейнером контексту. */
    ~PrefChessContext() override = default;

  protected:
    /**
     * @brief Дозволяє оновлення налаштувань.
     *
     * @return Завжди true, оскільки меню і діалог постійно приймають ввід.
     */
    bool loop() override;

    /** @brief Викликає обробник поточного екрана. */
    void update() override;

  private:
    using StateHandler = void (PrefChessContext::*)();

    /** @brief Показує доступні налаштування гравця та сервера. */
    void showMainMenu();

    /** @brief Обробляє вибір налаштування й повернення до меню шахів. */
    void handleMenuInput();

    /** @brief Завантажує вибране налаштування в діалог редагування. */
    void showSettingDialog();

    /** @brief Обробляє введення, збереження та скасування змін. */
    void handleDialogInput();

    StateHandler _state_handler{&PrefChessContext::handleMenuInput};
    pixeler::FixedMenu* _menu{nullptr};
    pixeler::Keyboard* _keyboard{nullptr};
    pixeler::TextBox* _field{nullptr};
    const char* _setting_key{nullptr};
    KeyboardAdapter _input_keyboard;
  };
}  // namespace chess
