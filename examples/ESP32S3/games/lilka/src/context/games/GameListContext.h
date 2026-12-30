#pragma once

#include <stdint.h>

#include "context/IContext.h"
#include "widget/menu/FixedMenu.h"
#include "widget/scrollbar/ScrollBar.h"

using namespace pixeler;

class GameListContext : public IContext
{
public:
  /** @brief Створює список доступних ігор. */
  GameListContext();

  /** @brief Звільняє віджети разом із контейнером контексту. */
  ~GameListContext() override = default;

protected:
  /**
   * @brief Дозволяє оновлення списку ігор.
   *
   * @return Завжди true, оскільки список постійно приймає ввід.
   */
  bool loop() override;

  /** @brief Обробляє навігацію, запуск гри та повернення до головного меню. */
  void update() override;

private:
  /**
   * @brief Додає гру до меню з її назвою та піктограмою.
   *
   * @param id Ідентифікатор пункту меню.
   * @param name Назва гри.
   * @param icon Зображення піктограми RGB565.
   */
  void addGame(uint16_t id, const char* name, const uint16_t* icon);

  FixedMenu* _menu;
  ScrollBar* _scrollbar;
};
