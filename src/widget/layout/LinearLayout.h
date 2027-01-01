/**
 * @file LinearLayout.h
 * @brief Віджет-контейнер для послідовного розташування віджетів по вертикалі або горизонталі.
 * @details Автоматично обчислює позиції дочірніх віджетів з урахуванням орієнтації,
 * внутрішніх відступів, проміжків між елементами та вирівнювання по поперечній осі.
 */

#pragma once

#include "../IWidgetContainer.h"

namespace pixeler
{
  class LinearLayout : public IWidgetContainer
  {
  public:
    explicit LinearLayout(uint16_t widget_ID, TypeID type_ID = TYPE_LINEAR_LAYOUT);
    virtual ~LinearLayout() override = default;

    /**
     * @brief Викликає процедуру малювання віджета на дисплей.
     * Якщо віджет не було змінено, оновлює лише змінені дочірні віджети.
     */
    virtual void onDraw() override;

    /**
     * @brief Повертає вказівник на глибоку копію віджета.
     *
     * @param id Ідентифікатор, який буде присвоєно новому віджету.
     * @return LinearLayout*
     */
    virtual LinearLayout* clone(uint16_t id) const override;

    /**
     * @brief Повертає ідентифікатор типу.
     * Використовується в системі приведення типу.
     *
     * @return constexpr TypeID
     */
    static constexpr TypeID getTypeID()
    {
      return TypeID::TYPE_LINEAR_LAYOUT;
    }

    /**
     * @brief Встановлює напрямок розташування дочірніх віджетів.
     *
     * @param orientation VERTICAL - зверху вниз, HORIZONTAL - зліва направо.
     */
    void setOrientation(Orientation orientation);

    /**
     * @brief Повертає поточну орієнтацію контейнера.
     *
     * @return Orientation
     */
    Orientation getOrientation() const;

    /**
     * @brief Встановлює проміжок між сусідніми дочірніми віджетами.
     *
     * @param spacing Проміжок у пікселях.
     */
    void setSpacing(uint16_t spacing);

    /**
     * @brief Повертає поточний проміжок між дочірніми віджетами.
     *
     * @return uint16_t
     */
    uint16_t getSpacing() const;

    /**
     * @brief Встановлює однакові горизонтальний і вертикальний внутрішні відступи.
     *
     * @param padding Відступ у пікселях.
     */
    void setPadding(uint8_t padding);

    /**
     * @brief Встановлює горизонтальний внутрішній відступ контейнера.
     *
     * @param h_padding Відступ у пікселях.
     */
    void setHPadding(uint8_t h_padding);

    /**
     * @brief Встановлює вертикальний внутрішній відступ контейнера.
     *
     * @param v_padding Відступ у пікселях.
     */
    void setVPadding(uint8_t v_padding);

    /**
     * @brief Встановлює вирівнювання дочірніх віджетів уздовж головної осі.
     *
     * @param align ALIGN_START, ALIGN_CENTER або ALIGN_END.
     */
    void setMainAlign(Alignment align);

    /**
     * @brief Повертає вирівнювання дочірніх віджетів уздовж головної осі.
     *
     * @return Alignment
     */
    Alignment getMainAlign() const;

    /**
     * @brief Встановлює вирівнювання дочірніх віджетів уздовж поперечної осі.
     *
     * @param align ALIGN_START, ALIGN_CENTER або ALIGN_END.
     */
    void setCrossAlign(Alignment align);

    /**
     * @brief Повертає вирівнювання дочірніх віджетів уздовж поперечної осі.
     *
     * @return Alignment
     */
    Alignment getCrossAlign() const;

    /**
     * @brief Вмикає або вимикає рівномірне розтягування дочірніх віджетів на всю довжину головної осі.
     *
     * @param state true - рівномірно розподіляти весь простір між видимими віджетами, false - зберігати їхні власні розміри.
     */
    void setStretchMain(bool state);

    /**
     * @brief Повертає стан режиму рівномірного розтягування по головній осі.
     *
     * @return true - розтягування увімкнено, false - вимкнено.
     */
    bool isStretchMain() const;

    /**
     * @brief Вмикає або вимикає розтягування дочірніх віджетів на всю доступну ширину/висоту поперечної осі.
     *
     * @param state true - розтягувати дочірні віджети, false - зберігати їхні власні розміри.
     */
    void setStretchCross(bool state);

    /**
     * @brief Повертає стан режиму розтягування по поперечній осі.
     *
     * @return true - розтягування увімкнено, false - вимкнено.
     */
    bool isStretchCross() const;

    /**
     * @brief Вмикає або вимикає рівномірний розподіл однакових проміжків від країв і між віджетами вздовж головної осі.
     * Діє, коли вимкнено setStretchMain().
     *
     * @param state true - однакові проміжки між краями та віджетами, false - використовувати setSpacing() і setMainAlign().
     */
    void setSpaceEvenly(bool state);

    /**
     * @brief Повертає стан режиму рівномірних проміжків.
     *
     * @return true - режим увімкнено, false - вимкнено.
     */
    bool isSpaceEvenly() const;

    /**
     * @brief Перераховує позиції всіх видимих дочірніх віджетів.
     */
    void updateLayout();

  protected:
    /**
     * @brief Копіює поля до іншого віджета.
     *
     * @param widget Цільовий віджет.
     */
    virtual void copyTo(IWidget* widget) const override;

  private:
    void layoutChildren();

  protected:
    uint16_t _spacing{0};
    uint8_t _h_padding{0};
    uint8_t _v_padding{0};
    Orientation _orientation{VERTICAL};
    Alignment _main_align{ALIGN_START};
    Alignment _cross_align{ALIGN_START};
    bool _stretch_main{false};
    bool _stretch_cross{false};
    bool _space_evenly{false};
  };
}  // namespace pixeler
