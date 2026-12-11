#include "Input.h"

#include <stdexcept>

#include "soc/gpio_periph.h"
#include "soc/gpio_sig_map.h"
#include "soc/gpio_struct.h"
#include "soc/io_mux_reg.h"

#ifdef GT911_DRIVER
#include "./touch_driver/GT911.h"
#elifdef AXS15231B_DRIVER
#include "./touch_driver/AXS15231B.h"
#endif

static const char STR_UNKNOWN_PIN[] = "Незареєстрована віртуальна кнопка";

namespace pixeler
{
  Input::Input() : _hold_lock_time{HOLD_LOCK_TIME_MS},
                   _click_lock_time{CLICK_LOCK_TIME_MS},
                   _press_lock_time{PRESS_LOCK_TIME_MS}
  {
#if defined(KEYBOARD_SUPPORT) && !defined(CONFIG_IDF_TARGET_ESP32)
    _key_handler_mtx = xSemaphoreCreateMutex();
#endif  // #if defined(KEYBOARD_SUPPORT) && !defined(CONFIG_IDF_TARGET_ESP32)
  }

  void Input::__init()
  {
#ifdef EXT_INPUT
    _ext_input.init();
#endif  // EXT_INPUT

#ifdef TOUCHSCREEN_SUPPORT
#ifdef GT911_DRIVER
    _touchscreen = new GT911();
#elifdef AXS15231B_DRIVER
    _touchscreen = new AXS15231B();
#endif  // GT911_DRIVER
    _touchscreen->__begin();
    _touchscreen->setRotation(ITouchscreen::TOUCH_ROTATION);
#endif  // TOUCHSCREEN_SUPPORT
  }

  void Input::__update()
  {
    reset();

#ifdef TOUCHSCREEN_SUPPORT
    _touchscreen->__update();
#endif  // #ifdef TOUCHSCREEN_SUPPORT

#ifdef EXT_INPUT
    _ext_input.update();

    for (auto&& btn : _buttons)
      btn.second.__extUpdate(_ext_input.getBtnState(btn.first));
#else
    for (auto&& btn : _buttons)
      btn.second.__update();
#endif  // EXT_INPUT
  }

  void Input::reset()
  {
#ifdef TOUCHSCREEN_SUPPORT
    _touchscreen->reset();
#endif  // TOUCHSCREEN_SUPPORT

    for (auto&& btn : _buttons)
      btn.second.reset();
  }

  void Input::__printPinMode(uint16_t pin_id)
  {
    if ((gpio_num_t)pin_id >= GPIO_NUM_MAX || GPIO_PIN_MUX_REG[pin_id] == 0)
    {
      log_i("Invalid pin number: %d", pin_id);
      return;
    }

    const uint32_t io_mux_reg = GPIO_PIN_MUX_REG[pin_id];  // Отримати адресу IOMUX регістра

    if (REG_GET_BIT(io_mux_reg, FUN_PU))
      log_i("Pin %d: Pull-up enabled", pin_id);
    else if (REG_GET_BIT(io_mux_reg, FUN_PD))
      log_i("Pin %d: Pull-down enabled", pin_id);
    else
      log_i("Pin %d: is floating", pin_id);
  }

  void Input::enableBtn(BtnID btn_id)
  {
    try
    {
      _buttons.at(btn_id).enable();

#ifdef EXT_INPUT
      _ext_input.enableBtn(btn_id);
#endif  // EXT_INPUT
    }
    catch (const std::out_of_range& ignored)
    {
      log_e("%s : id[%u]", STR_UNKNOWN_PIN, static_cast<unsigned int>(btn_id));
    }
  }

  void Input::disableBtn(BtnID btn_id)
  {
    try
    {
      _buttons.at(btn_id).disable();

#ifdef EXT_INPUT
      _ext_input.disableBtn(btn_id);
#endif  // EXT_INPUT
    }
    catch (const std::out_of_range& ignored)
    {
      log_e("%s : id[%u]", STR_UNKNOWN_PIN, static_cast<unsigned int>(btn_id));
    }
  }

  bool Input::isHolded(BtnID btn_id)
  {
    try
    {
      Button& btn = _buttons.at(btn_id);
      const bool result = btn.isHolded();

      if (result)
        btn.lock(_hold_lock_time);

      return result;
    }
    catch (const std::out_of_range& ignored)
    {
      log_e("%s : id[%u]", STR_UNKNOWN_PIN, static_cast<unsigned int>(btn_id));
      return false;
    }
  }

  bool Input::isPressed(BtnID btn_id)
  {
    try
    {
      Button& btn = _buttons.at(btn_id);
      const bool result = btn.isPressed();

      if (result)
        btn.lock(_press_lock_time);

      return result;
    }
    catch (const std::out_of_range& ignored)
    {
      log_e("%s : id[%u]", STR_UNKNOWN_PIN, static_cast<unsigned int>(btn_id));
      return false;
    }
  }

  bool Input::isReleased(BtnID btn_id)
  {
    try
    {
      Button& btn = _buttons.at(btn_id);
      const bool result = btn.isReleased();

      if (result)
        btn.lock(_click_lock_time);

      return result;
    }
    catch (const std::out_of_range& ignored)
    {
      log_e("%s : id[%u]", STR_UNKNOWN_PIN, static_cast<unsigned int>(btn_id));
      return false;
    }
  }

  bool Input::isShortReleased(BtnID btn_id)
  {
    try
    {
      Button& btn = _buttons.at(btn_id);
      const bool result = btn.isShortReleased();

      if (result)
        btn.lock(_click_lock_time);

      return result;
    }
    catch (const std::out_of_range& ignored)
    {
      log_e("%s : id[%u]", STR_UNKNOWN_PIN, static_cast<unsigned int>(btn_id));
      return false;
    }
  }

  void Input::setHoldLockTime(unsigned long lock_duration_ms)
  {
    _hold_lock_time = lock_duration_ms;
  }

  void Input::setClickLockTime(unsigned long lock_duration_ms)
  {
    _click_lock_time = lock_duration_ms;
  }

  void Input::setPressLockTime(unsigned long lock_duration_ms)
  {
    _press_lock_time = lock_duration_ms;
  }

#ifdef TOUCHSCREEN_SUPPORT
  bool Input::isHolded() const
  {
    const bool result = _touchscreen->isHolded();
    if (result)
      _touchscreen->lock(HOLD_LOCK_TIME_MS);

    return result;
  }

  bool Input::isPressed() const
  {
    const bool result = _touchscreen->isPressed();
    if (result)
      _touchscreen->lock(PRESS_LOCK_TIME_MS);

    return result;
  }

  bool Input::isReleased() const
  {
    const bool result = _touchscreen->isReleased();
    if (result)
      _touchscreen->lock(CLICK_LOCK_TIME_MS);

    return result;
  }

  ITouchscreen::Swipe Input::getSwipe()
  {
    const ITouchscreen::Swipe swipe = _touchscreen->getSwipe();
    if (swipe != ITouchscreen::SWIPE_NONE)
      _touchscreen->lock(CLICK_LOCK_TIME_MS);

    return swipe;
  }

  uint16_t Input::getTouchX() const
  {
    return _touchscreen->getTouchX();
  }

  uint16_t Input::getTouchY() const
  {
    return _touchscreen->getTouchY();
  }

#endif  // TOUCHSCREEN_SUPPORT

#if defined(KEYBOARD_SUPPORT) && !defined(CONFIG_IDF_TARGET_ESP32)

  void Input::onKeyPressed(const KeyPressedHandler handler, void* arg)
  {
    xSemaphoreTake(_key_handler_mtx, portMAX_DELAY);
    _key_pressed_handler = handler;
    _key_pressed_arg = handler ? arg : nullptr;
    xSemaphoreGive(_key_handler_mtx);

    updateUsbHostState();
  }

  void Input::onKeyReleased(const KeyReleasedHandler handler, void* arg)
  {
    xSemaphoreTake(_key_handler_mtx, portMAX_DELAY);
    _key_released_handler = handler;
    _key_released_arg = handler ? arg : nullptr;
    xSemaphoreGive(_key_handler_mtx);

    updateUsbHostState();
  }

  void Input::updateUsbHostState()
  {
    // TODO коли додасиш мишу, не забудь оновити цей метод

    EspUsbHost* usb_to_delete = nullptr;
    bool needCreate = false;

    xSemaphoreTake(_key_handler_mtx, portMAX_DELAY);
    const bool hasAnyHandler = (_key_pressed_handler != nullptr) || (_key_released_handler != nullptr);

    if (!hasAnyHandler)
    {
      _key_pressed_arg = nullptr;
      _key_released_arg = nullptr;
      if (_usb != nullptr)
      {
        usb_to_delete = _usb;
        _usb = nullptr;
      }
    }
    else if (_usb == nullptr)
    {
      needCreate = true;
    }
    xSemaphoreGive(_key_handler_mtx);

    // Видаляємо поза м'ютексом, щоб уникнути deadlock
    if (usb_to_delete != nullptr)
    {
      delete usb_to_delete;
      return;
    }

    // Створюємо і запускаємо поза м'ютексом
    if (needCreate)
    {
      EspUsbHost* usb = new EspUsbHost();
      usb->onKeyboard(keyEventHandler, this);

      usb->onDeviceConnected([](const EspUsbHostDeviceInfo& device)
                             { espUsbHostPrint(device); });

      usb->onDeviceDisconnected([](const EspUsbHostDeviceInfo& device)
                                { espUsbHostPrint(device); });

      const EspUsbHostConfig config{
          .taskStackSize = 8 * 1024,
          .taskPriority = 10,
          .taskCore = 1,
          .port = ESP_USB_HOST_PORT_DEFAULT};

      if (!usb->begin(config))
      {
        log_e("USB-host begin failed: %s", usb->lastErrorName());
      }
      else
      {
        xSemaphoreTake(_key_handler_mtx, portMAX_DELAY);
        if (_key_pressed_handler != nullptr || _key_released_handler != nullptr)
        {
          _usb = usb;
          usb = nullptr;
        }
        xSemaphoreGive(_key_handler_mtx);

        log_i("USB-host begin successfully");
      }

      if (usb != nullptr)
        delete usb;
    }
  }

  void Input::keyEventHandler(const EspUsbHostKeyboardEvent& event, void* arg)
  {
    Input* self = static_cast<Input*>(arg);
    KeyPressedHandler handler{nullptr};
    void* handler_arg{nullptr};

    xSemaphoreTake(self->_key_handler_mtx, portMAX_DELAY);
    if (event.pressed)
    {
      handler = self->_key_pressed_handler;
      handler_arg = self->_key_pressed_arg;
    }
    else if (event.released)
    {
      handler = self->_key_released_handler;
      handler_arg = self->_key_released_arg;
    }
    else
    {
      log_e("Unknown usb-event");
    }
    xSemaphoreGive(self->_key_handler_mtx);

    if (handler)
      handler(event, handler_arg);
  }

  void Input::setKeyboardLayout(EspUsbHostKeyboardLayout layout)
  {
    if (!_usb)
    {
      log_e("USB-host не було ініціалізовано");
      return;
    }

    _usb->setKeyboardLayout(layout);
  }

#endif  // #if defined(KEYBOARD_SUPPORT) && !defined(CONFIG_IDF_TARGET_ESP32)

  Input _input;
}  // namespace pixeler
