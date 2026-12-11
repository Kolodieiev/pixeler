/**
 * @file Button.h
 * @brief Абстракція над віртуальною кнопкою
 * @details Керує поточним та попереднім станами віртуальної кнопки.
 * Використовується в Input.h. Зазвичай, не потрібна для використання в загальному коді.
 */

#pragma once
#include "defines.h"

namespace pixeler
{
  class Button
  {
  public:
    /**
     * @brief Створює новий об'єкт віртуального піна.
     *
     * @param btn_id Номер фізичного піна, до якого цей об'єкт буде прив'язано
     * @param is_touch Вказує спосіб ініціалізації піна.
     * Якщо true - пін буде ініціалізовано як сенсорний датчик.
     * Якщо false - пін буде ініціалізовано як тактову кнопку.
     */
    Button(uint8_t btn_id, bool is_touch);

    void lock(unsigned long lock_duration);
    void __update();
    void __extUpdate(bool is_holded);
    void reset();

    uint8_t getID() const;
    bool isHolded() const;
    bool isPressed() const;
    bool isReleased() const;

    /**
     * @brief Перевіряє відпускання після короткого натискання.
     *
     * @return true Якщо натискання було коротким; false інакше.
     */
    bool isShortReleased() const;
    bool operator<(const Button& other) const;

    void enable();
    void disable();

  private:
    unsigned long _lock_time{0};
    unsigned long _lock_duration{0};
    unsigned long _hold_duration{0};
    //
    const uint8_t _BTN_ID;
    //
    const bool _is_touch;
    bool _is_locked{false};
    bool _is_touched{false};
    bool _is_holded{false};
    bool _is_pressed{false};
    bool _is_released{false};
    bool _is_short_released{false};
    bool _was_long_pressed{false};
    bool _is_enabled;

    void updateState();
  };
}  // namespace pixeler
