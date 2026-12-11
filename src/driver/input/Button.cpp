#include "Button.h"

#include <driver/touch_sens.h>

#include "esp32-hal-touch.h"
#include "hal/gpio_hal.h"
#include "input_config.h"

namespace pixeler
{
  Button::Button(uint8_t btn_id, bool is_touch) : _BTN_ID{btn_id},
                                                  _is_touch{is_touch}
  {
    enable();
  }

  uint8_t Button::getID() const
  {
    return _BTN_ID;
  }

  bool Button::isHolded() const
  {
    return _is_holded;
  }

  bool Button::isPressed() const
  {
    return _is_pressed;
  }

  bool Button::isReleased() const
  {
    return _is_released;
  }

  bool Button::isShortReleased() const
  {
    return _is_short_released;
  }

  bool Button::operator<(const Button& other) const
  {
    return _BTN_ID < other.getID();
  }

  void Button::lock(unsigned long lock_duration)
  {
    _is_locked = true;
    _is_holded = false;
    _is_released = false;
    _is_short_released = false;
    _is_pressed = false;
    _is_touched = false;
    _lock_duration = lock_duration;
    _lock_time = millis();
  }

  void Button::__update()
  {
    if (!_is_enabled)
      return;

    if (_is_locked)
    {
      if (millis() - _lock_time < _lock_duration)
        return;
      _is_locked = false;
    }

    if (_is_touch)
    {
#if defined(CONFIG_IDF_TARGET_ESP32)
      _is_holded = touchRead(_BTN_ID) < BTN_TOUCH_TRESHOLD;
#else
      _is_holded = touchRead(_BTN_ID) > BTN_TOUCH_TRESHOLD;
#endif
    }
    else
    {
#if defined(CONFIG_IDF_TARGET_ESP32S3)
      _is_holded = (_BTN_ID < 32) ? !((GPIO.in >> _BTN_ID) & 1) : !((GPIO.in1.val >> (_BTN_ID - 32)) & 1);
#else
      _is_holded = !gpio_get_level((gpio_num_t)_BTN_ID);
#endif
    }

    updateState();
  }

  void Button::__extUpdate(bool is_holded)
  {
    if (!_is_enabled)
      return;

    if (_is_locked)
    {
      if (millis() - _lock_time < _lock_duration)
        return;
      _is_locked = false;
    }

    _is_holded = is_holded;

    updateState();
  }

  void Button::updateState()
  {
    if (!_is_holded)
    {
      if (_is_touched)
      {
        _is_touched = false;
        _is_released = true;
        _is_short_released = !_was_long_pressed;
      }

      _was_long_pressed = false;
      return;
    }

    if (_is_touched)
    {
      if (!_is_pressed)
        if (millis() - _hold_duration > PRESS_DURATION_TIME_MS)
        {
          _is_touched = false;
          _is_pressed = true;
          _was_long_pressed = true;
        }
    }
    else
    {
      _is_touched = true;
      _is_released = false;
      _hold_duration = millis();
    }
  }

  void Button::reset()
  {
    _is_holded = false;
    _is_pressed = false;
    _is_released = false;
    _is_short_released = false;
  }

  void Button::enable()
  {
    _is_enabled = true;

#ifndef EXT_INPUT
    if (!_is_touch)
    {
      pinMode(_BTN_ID, INPUT_PULLUP);
    }
    else if (!touchRead(_BTN_ID))
    {
      log_e("Помилка ініціалізації сенсорної кнопки");
      esp_restart();
    }
#endif
  }

  void Button::disable()
  {
    _is_enabled = false;
    _is_locked = false;
    _is_touched = false;
    _was_long_pressed = false;
    reset();
#ifndef EXT_INPUT
    gpio_reset_pin((gpio_num_t)_BTN_ID);
    pinMode(_BTN_ID, INPUT);
#endif
  }
}  // namespace pixeler
