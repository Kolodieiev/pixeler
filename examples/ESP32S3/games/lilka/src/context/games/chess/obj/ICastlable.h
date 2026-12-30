#pragma once

namespace chess
{
  class ICastlable
  {
  public:
    /** @brief Створює стан фігури, яка ще не ходила. */
    ICastlable() = default;

    /** @brief Звільняє стан участі в рокіровці. */
    virtual ~ICastlable() = 0;

    /** @brief Позначає перший хід короля або тури. */
    void markMoved();

    /**
     * @brief Відновлює ознаку ходу після аналізу позиції.
     *
     * @param moved Чи ходила фігура раніше.
     */
    void setMoved(bool moved);

    /**
     * @brief Перевіряє, чи ходила фігура.
     *
     * @return true після першого ходу, false у початковому стані.
     */
    bool isMoved() const;

  private:
    bool _is_moved{false};
  };
}  // namespace chess
