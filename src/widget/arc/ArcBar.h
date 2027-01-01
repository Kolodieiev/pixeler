/**
 * @file ArcBar.h
 * @brief Віджет кругової шкали / індикатора прогресу (дуги).
 * @details Підтримує налаштування діапазону значень (включно з від'ємними),
 * кутів початку та розгортки, товщини дуги, кольорів треку й заповнення,
 * заокруглених кінців дуги та відображення значення або підпису в центрі.
 */

#pragma once

#include "../IWidget.h"

namespace pixeler
{
  class ArcBar final : public IWidget
  {
  public:
    explicit ArcBar(uint16_t widget_ID);
    virtual ~ArcBar() override = default;

    /**
     * @brief Викликає процедуру малювання віджета на дисплей.
     * Якщо віджет не було змінено, автоматично пропускає перемальовування.
     */
    virtual void onDraw() override;

    /**
     * @brief Викликає примусове повне перемальовування віджета.
     */
    virtual void drawForced() override;

    /**
     * @brief Повертає вказівник на глибоку копію віджета.
     *
     * @param id Ідентифікатор, який буде присвоєно новому віджету.
     * @return ArcBar*
     */
    virtual ArcBar* clone(uint16_t id) const override;

    /**
     * @brief Повертає ідентифікатор типу.
     * Використовується в системі приведення типу.
     *
     * @return constexpr TypeID
     */
    static constexpr TypeID getTypeID()
    {
      return TypeID::TYPE_ARC_BAR;
    }

    /**
     * @brief Встановлює діапазон значень шкали.
     * Якщо max <= min, встановлюється max = min + 1.
     *
     * @param min Мінімальне значення.
     * @param max Максимальне значення.
     */
    void setRange(int32_t min, int32_t max);

    /**
     * @brief Повертає мінімальне значення шкали.
     *
     * @return int32_t
     */
    int32_t getMin() const;

    /**
     * @brief Повертає максимальне значення шкали.
     *
     * @return int32_t
     */
    int32_t getMax() const;

    /**
     * @brief Встановлює поточне значення шкали (автоматично обмежується діапазоном [min, max]).
     *
     * @param value Нове значення.
     */
    void setValue(int32_t value);

    /**
     * @brief Повертає поточне значення шкали.
     *
     * @return int32_t
     */
    int32_t getValue() const;

    /**
     * @brief Встановлює кут початку та кут розгортки дуги за годинниковою стрілкою (0° — праворуч, 270° — зверху).
     *
     * @param start_deg Початковий кут у градусах.
     * @param sweep_deg Кут розгортки у градусах (від 1 до 360).
     */
    void setAngles(float start_deg, float sweep_deg);

    /**
     * @brief Встановлює товщину дуги у пікселях.
     *
     * @param thickness Товщина дуги (>= 1).
     */
    void setThickness(uint16_t thickness);

    /**
     * @brief Повертає товщину дуги у пікселях.
     *
     * @return uint16_t
     */
    uint16_t getThickness() const;

    /**
     * @brief Встановлює колір фонової дуги (треку).
     *
     * @param color Колір у форматі RGB565.
     */
    void setTrackColor(uint16_t color);

    /**
     * @brief Встановлює колір активної заповненої частини дуги.
     *
     * @param color Колір у форматі RGB565.
     */
    void setFillColor(uint16_t color);

    /**
     * @brief Встановлює колір тексту в центрі шкали.
     *
     * @param color Колір у форматі RGB565.
     */
    void setTextColor(uint16_t color);

    /**
     * @brief Встановлює шрифт тексту в центрі шкали.
     *
     * @param font Вказівник на шрифт.
     */
    void setFont(const uint8_t* font);

    /**
     * @brief Встановлює масштаб тексту в центрі шкали.
     *
     * @param size Масштаб тексту (від 1 до 7).
     */
    void setTextSize(uint8_t size);

    /**
     * @brief Встановлює одиниці виміру, які дописуються після числового значення (наприклад, "%", "C").
     *
     * @param unit Рядок одиниць виміру.
     */
    void setUnit(const String& unit);

    /**
     * @brief Встановлює довільний текст у центрі шкали (перекриває автоматичний вивід значення).
     * Передайте порожній рядок, щоб повернутися до автоматичного виводу значення.
     *
     * @param label Текст підпису.
     */
    void setLabel(const String& label);

    /**
     * @brief Вмикає або вимикає відображення числового значення в центрі шкали.
     *
     * @param state true - показувати значення, false - приховати.
     */
    void setShowValue(bool state);

    /**
     * @brief Вмикає або вимикає заокруглені кінці дуги.
     *
     * @param state true - малювати заокруглені кінці, false - плоскі кінці.
     */
    void setRoundCaps(bool state);

    /**
     * @brief Встановлює внутрішній відступ дуги від меж віджета.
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
    void drawCap(int16_t cx, int16_t cy, float mid_r, float angle_deg, int16_t cap_r, uint16_t color) const;
    void drawCenterText(int16_t cx, int16_t cy, int16_t inner_r) const;

    String _unit;
    String _label;
    const uint8_t* _font{font_unifont};

    int32_t _min_val{0};
    int32_t _max_val{100};
    int32_t _value{0};

    float _start_angle{135.0f};
    float _sweep_angle{270.0f};
    float _prev_sweep{0.0f};

    uint16_t _thickness{10};
    uint16_t _track_color{COLOR_GREY};
    uint16_t _fill_color{COLOR_GREEN};
    uint16_t _text_color{COLOR_WHITE};
    uint16_t _last_x{0};
    uint16_t _last_y{0};
    uint16_t _last_w{0};
    uint16_t _last_h{0};
    uint16_t _last_back_color{COLOR_BLACK};
    uint16_t _last_border_color{COLOR_WHITE};

    uint8_t _text_size{1};
    uint8_t _padding{2};
    uint8_t _last_corner_radius{0};
    bool _show_value{true};
    bool _round_caps{false};
    bool _last_has_border{false};
    bool _is_first_draw{true};
  };
}  // namespace pixeler
