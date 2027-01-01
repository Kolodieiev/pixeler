/**
 * @file Notification.h
 * @brief Віджет для відображення модального багаторядкового повідомлення поверх макета.
 * @details Має готові розміри та центрування за замовчуванням, прозорий фон внутрішніх
 * підписів, адаптивну верстку для 0, 1 або 2 кнопок, підтримку скруглення кутів,
 * рамки, розділювачів та налаштування кольорів і шрифту.
 */

#pragma once

#include "../IWidget.h"
#include "../text/Label.h"

namespace pixeler
{
  class Notification final : public IWidget
  {
  public:
    explicit Notification(uint16_t widget_ID);
    virtual ~Notification();
    Notification(const Notification& other) = delete;
    Notification& operator=(const Notification& other) = delete;
    Notification(Notification&& other) = delete;
    Notification& operator=(Notification&& other) = delete;

    /**
     * @brief Викликає процедуру малювання віджета на дисплей.
     * Перемальовується на кожному кадрі, щоб завжди залишатися поверх макета й інших віджетів.
     */
    virtual void onDraw() override;

    /**
     * @brief STUB! Не викликай!
     */
    Notification* clone(uint16_t id) const override;

    /**
     * @brief Повертає ідентифікатор типу.
     * Використовується в системі приведення типу.
     *
     * @return constexpr TypeID
     */
    static constexpr TypeID getTypeID()
    {
      return TypeID::TYPE_NOTIFICATION;
    }

    /**
     * @brief Встановлює текст заголовка повідомлення.
     *
     * @param str
     */
    void setTitleText(const String& str);

    /**
     * @brief Встановлює основний текст повідомлення.
     *
     * @param str
     */
    void setMsgText(const String& str);

    /**
     * @brief Встановлює текст лівої кнопки повідомлення.
     *
     * @param str
     */
    void setLeftText(const String& str);

    /**
     * @brief Встановлює текст правої кнопки повідомлення.
     *
     * @param str Текст правої кнопки.
     */
    void setRightText(const String& str);

    /**
     * @brief Встановлює колір тексту для всіх внутрішніх підписів повідомлення.
     *
     * @param color Колір тексту у форматі RGB565.
     */
    void setTextColor(uint16_t color);

    /**
     * @brief Встановлює шрифт для всіх внутрішніх підписів повідомлення.
     *
     * @param font Вказівник на шрифт.
     */
    void setFont(const uint8_t* font);

    /**
     * @brief Встановлює горизонтальний внутрішній відступ основного тексту повідомлення.
     *
     * @param padding Відступ у пікселях.
     */
    void setPadding(uint8_t padding);

    /**
     * @brief Встановлює колір горизонтальних розділювачів під заголовком і над кнопками.
     *
     * @param color Колір лінії у форматі RGB565.
     */
    void setDividerColor(uint16_t color);

    /**
     * @brief Вмикає або вимикає відображення горизонтальних розділювачів.
     *
     * @param state true - малювати розділювачі, false - приховати.
     */
    void setShowDividers(bool state);

    /**
     * @brief Центрує віджет на дисплеї відповідно до його поточних ширини та висоти.
     */
    void center();

    /**
     * @brief Повертає вказівник на віджет заголовка повідомлення.
     *
     * @return Label*
     */
    Label* getTitleLbl();

    /**
     * @brief Повертає вказівник на віджет основного тексту повідомлення.
     *
     * @return Label*
     */
    Label* getMsgLbl();

    /**
     * @brief Повертає вказівник на віджет лівої кнопки повідомлення.
     *
     * @return Label*
     */
    Label* getLeftLbl();

    /**
     * @brief Повертає вказівник на віджет правої кнопки повідомлення.
     *
     * @return Label*
     */
    Label* getRightLbl();

  private:
    using IWidget::getFocusBackColor;
    using IWidget::removeFocus;
    using IWidget::setFocus;
    using IWidget::setFocusBackColor;
    using IWidget::setVisibility;

    Label* _title_lbl{nullptr};
    Label* _msg_lbl{nullptr};
    Label* _left_lbl{nullptr};
    Label* _right_lbl{nullptr};
    uint16_t _divider_color{COLOR_ORANGE};
    uint8_t _padding{0};
    bool _show_dividers{false};
  };
}  // namespace pixeler
