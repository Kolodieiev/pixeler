/**
 * @file GridItem.h
 * @brief Віджет плитки для двовимірного сіткового меню GridMenu.
 * @details Розташовує іконку по центру плитки, а підпис — під нею з відступами.
 * Підтримує режими: іконка + підпис, лише іконка (по центру) або лише підпис.
 *
 * Успадкований від MenuItem.
 */

#pragma once

#include "MenuItem.h"

namespace pixeler
{
  // cppcheck-suppress duplInheritedMember
  class GridItem final : public MenuItem
  {
  public:
    explicit GridItem(uint16_t widget_ID);
    virtual ~GridItem() override = default;

    /**
     * @brief Викликає процедуру малювання віджета на дисплей.
     * Якщо віджет не було змінено, оновлює лише змінені внутрішні елементи.
     */
    virtual void onDraw() override;

    /**
     * @brief Повертає вказівник на глибоку копію віджета.
     *
     * @param id Ідентифікатор, який буде присвоєно новому віджету.
     * @return GridItem*
     */
    virtual GridItem* clone(uint16_t id) const override;

    /**
     * @brief Повертає ідентифікатор типу.
     * Використовується в системі приведення типу.
     *
     * @return constexpr TypeID
     */
    static constexpr TypeID getTypeID()
    {
      return TypeID::TYPE_GRID_ITEM;
    }

    /**
     * @brief Встановлює вертикальний проміжок між іконкою та підписом.
     *
     * @param spacing Проміжок у пікселях.
     */
    void setSpacing(uint8_t spacing);

    /**
     * @brief Встановлює внутрішній відступ вмісту від меж плитки.
     *
     * @param padding Відступ у пікселях.
     */
    void setPadding(uint8_t padding);

  protected:
    /**
     * @brief Копіює поля до іншого віджета.
     *
     * @param widget Цільовий віджет.
     */
    virtual void copyTo(IWidget* widget) const override;

  private:
    uint8_t _spacing{4};
    uint8_t _padding{4};
  };
}  // namespace pixeler
