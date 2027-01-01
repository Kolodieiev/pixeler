/**
 * @file GridMenu.h
 * @brief Віджет двовимірного сіткового меню (плитки / іконки).
 * @details Розташовує елементи MenuItem у сітці заданої розмірності (колонки × рядки)
 * з підтримкою навігації в усіх 4 напрямках, посторінкового прокручування,
 * зациклювання та сенсорного вводу.
 *
 * Успадкований від IWidgetContainer.
 */

#pragma once

#include "../IWidgetContainer.h"
#include "item/MenuItem.h"

namespace pixeler
{
  class GridMenu final : public IWidgetContainer
  {
  public:
    explicit GridMenu(uint16_t widget_ID);
    virtual ~GridMenu() override = default;

    /**
     * @brief Викликає процедуру малювання віджета на дисплей.
     * Якщо віджет не було змінено, оновлює лише змінені видимі елементи.
     */
    virtual void onDraw() override;

    /**
     * @brief Повертає вказівник на видимий елемент, що пересікається з вказаною точкою.
     *
     * @param x X-координата точки.
     * @param y Y-координата точки.
     * @return IWidget* Вказівник на знайдений елемент або на сам віджет; nullptr, якщо точка поза межами.
     */
    virtual IWidget* findTouchableAt(uint16_t x, uint16_t y) override;

    /**
     * @brief Повертає вказівник на глибоку копію віджета.
     *
     * @param id Ідентифікатор, який буде присвоєно новому віджету.
     * @return GridMenu*
     */
    virtual GridMenu* clone(uint16_t id) const override;

    /**
     * @brief Повертає ідентифікатор типу.
     * Використовується в системі приведення типу.
     *
     * @return constexpr TypeID
     */
    static constexpr TypeID getTypeID()
    {
      return TypeID::TYPE_GRID_MENU;
    }

    /**
     * @brief Додає елемент MenuItem до сітки.
     *
     * @param item Вказівник на елемент меню.
     */
    void addItem(MenuItem* item);

    /**
     * @brief Видаляє всі елементи із сітки.
     */
    void delWidgets();

    /**
     * @brief Видаляє елемент із сітки за його ідентифікатором.
     *
     * @param widget_ID Ідентифікатор елемента.
     * @return true - якщо елемент видалено, false - якщо не знайдено.
     */
    bool delWidgetByID(uint16_t widget_ID);

    /**
     * @brief Встановлює кількість колонок сітки.
     *
     * @param cols Кількість колонок (>= 1).
     */
    void setColumns(uint16_t cols);

    /**
     * @brief Повертає кількість колонок сітки.
     *
     * @return uint16_t
     */
    uint16_t getColumns() const;

    /**
     * @brief Встановлює кількість видимих рядків сітки на одній сторінці.
     *
     * @param rows Кількість рядків (>= 1).
     */
    void setRows(uint16_t rows);

    /**
     * @brief Повертає кількість видимих рядків сітки.
     *
     * @return uint16_t
     */
    uint16_t getRows() const;

    /**
     * @brief Встановлює однакові горизонтальний і вертикальний проміжки між плитками.
     *
     * @param spacing Проміжок у пікселях.
     */
    void setSpacing(uint16_t spacing);

    /**
     * @brief Встановлює горизонтальний проміжок між колонками.
     *
     * @param spacing Проміжок у пікселях.
     */
    void setHSpacing(uint16_t spacing);

    /**
     * @brief Встановлює вертикальний проміжок між рядками.
     *
     * @param spacing Проміжок у пікселях.
     */
    void setVSpacing(uint16_t spacing);

    /**
     * @brief Встановлює внутрішній відступ сітки від меж віджета.
     *
     * @param padding Відступ у пікселях.
     */
    void setPadding(uint8_t padding);

    /**
     * @brief Переміщує фокус на один рядок угору.
     *
     * @return true - якщо фокус змінено, false - інакше.
     */
    bool focusUp();

    /**
     * @brief Переміщує фокус на один рядок униз.
     *
     * @return true - якщо фокус змінено, false - інакше.
     */
    bool focusDown();

    /**
     * @brief Переміщує фокус на попередній елемент (ліворуч).
     *
     * @return true - якщо фокус змінено, false - інакше.
     */
    bool focusLeft();

    /**
     * @brief Переміщує фокус на наступний елемент (праворуч).
     *
     * @return true - якщо фокус змінено, false - інакше.
     */
    bool focusRight();

    /**
     * @brief Переходить на попередню сторінку сітки.
     *
     * @return true - якщо сторінку змінено, false - інакше.
     */
    bool pageUp();

    /**
     * @brief Переходить на наступну сторінку сітки.
     *
     * @return true - якщо сторінку змінено, false - інакше.
     */
    bool pageDown();

    /**
     * @brief Вмикає або вимикає зациклювання навігації.
     *
     * @param state true - увімкнути зациклювання, false - зупинятися на межах.
     */
    void setLooped(bool state);

    /**
     * @brief Встановлює фокус на елемент за його індексом у контейнері.
     *
     * @param focus_pos Індекс елемента.
     */
    void setCurrFocusPos(uint16_t focus_pos);

    /**
     * @brief Повертає ідентифікатор елемента у фокусі.
     *
     * @return uint16_t Ідентифікатор елемента або 0, якщо сітка порожня чи увімкнено сенсорний режим.
     */
    uint16_t getCurrItemID() const;

    /**
     * @brief Повертає індекс елемента у фокусі.
     *
     * @return uint16_t
     */
    uint16_t getCurrFocusPos() const;

    /**
     * @brief Повертає текст елемента у фокусі.
     *
     * @return String
     */
    String getCurrItemText() const;

    /**
     * @brief Повертає вказівник на елемент у фокусі.
     *
     * @return IWidget* Вказівник на елемент або nullptr.
     */
    IWidget* getCurrItem();

    /**
     * @brief Повертає максимальну кількість елементів на одній сторінці (колонки × рядки).
     *
     * @return uint16_t
     */
    uint16_t getItemsPerPage() const;

    /**
     * @brief Повертає загальну кількість сторінок.
     *
     * @return uint16_t
     */
    uint16_t getPagesCount() const;

    /**
     * @brief Повертає номер поточної сторінки.
     *
     * @return uint16_t
     */
    uint16_t getPageNum() const;

    /**
     * @brief Встановлює номер поточної сторінки.
     *
     * @param page_pos Номер сторінки.
     */
    void setPageNum(uint16_t page_pos);

    /**
     * @brief Вмикає або вимикає режим підтримки сенсорного екрана (без рамки фокусу).
     *
     * @param state true - сенсорний режим, false - кнопковий режим із фокусом.
     */
    void setTouchSupport(bool state);

  protected:
    /**
     * @brief Копіює поля до іншого віджета.
     *
     * @param widget Цільовий віджет.
     */
    virtual void copyTo(IWidget* widget) const override;

  private:
    using IWidgetContainer::addWidget;
    using IWidgetContainer::delWidgetByID;
    using IWidgetContainer::delWidgets;

    void applyFocusChange(uint16_t old_pos);
    void focusFirstVisible();
    uint16_t getTotalRows() const;
    void getVisibleRange(uint16_t& first_idx, uint16_t& end_idx) const;

    uint16_t _cols{3};
    uint16_t _rows{2};
    uint16_t _h_spacing{4};
    uint16_t _v_spacing{4};
    uint16_t _first_row{0};
    uint16_t _cur_focus_pos{0};
    uint8_t _padding{2};
    bool _is_loop_enbl{false};
    bool _has_touch_support{false};
  };
}  // namespace pixeler
