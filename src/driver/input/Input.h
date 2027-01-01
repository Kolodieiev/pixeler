/**
 * @file Input.h
 * @brief Реалізація системи обробки користувацького вводу
 * @details Об'єднує та уніфікує обробку вводу з сенсорних датчиків
 * і фізичних пінів ESP або взаємодіє з іншим МК для розширення GPIO.
 *
 * Налаштовується в config/input_config.h
 */

#pragma once

#include <freertos/FreeRTOS.h>

#include <unordered_map>

#include "Button.h"
#include "defines.h"
#include "external_input/ExtInput.h"
#include "input_config.h"
#ifdef TOUCHSCREEN_SUPPORT
#include "ITouchscreen.h"
#endif  // #ifdef TOUCHSCREEN_SUPPORT
#if defined(KEYBOARD_SUPPORT)
#if defined(CONFIG_IDF_TARGET_ESP32)
#error "Клавіатура не може бути підключена до звичайної ESP32"
#endif  // defined(CONFIG_IDF_TARGET_ESP32)

#include "driver/usb/UsbTypes.h"
#endif  // #if defined(KEYBOARD_SUPPORT)

namespace pixeler
{
  class Input
  {
  public:
#if defined(KEYBOARD_SUPPORT) && !defined(CONFIG_IDF_TARGET_ESP32)
    using KeyPressedHandler = std::function<void(const EspUsbHostKeyboardEvent& event, void* arg)>;
    using KeyReleasedHandler = std::function<void(const EspUsbHostKeyboardEvent& event, void* arg)>;

    enum KeyCode : uint8_t
    {
      KEY_UP_ARROW = 0x52,
      KEY_DOWN_ARROW = 0x51,
      KEY_LEFT_ARROW = 0x50,
      KEY_RIGHT_ARROW = 0x4F,
      KEY_PRINT_SCREEN = 0x46,
      KEY_ENTER = 0x28,
      KEY_ENTER_KP = 0x58,
      KEY_ESCAPE = 0x29,
      KEY_BACKSPACE = 0x2A,
      KEY_TAB = 0x2B,
    };

#endif  // #if defined(KEYBOARD_SUPPORT)

    Input();

    /**
     * @brief Ініціалізує драйвер вводу відповідно до налаштувань. Не потрібно викликати метод самостійно.
     *
     */
    void __init();

    /**
     * @brief Оновлює стан вводу. Не потрібно викликати метод самостійно.
     *
     */
    void __update();

    /**
     * @brief Вмикає фізичний пін та ініціалізує його в тому режимі, який було передано в конструктор під час створення об'єкта віртуального піна з цим номером.
     *
     * @param btn_id Номер віртуального піна
     */
    void enableBtn(BtnID btn_id);

    /**
     * @brief Вимикає пін, переводить його в режим високоімпедансного входу, та скидає стани віртуального піна з цим номером.
     * Це може бути корисним, якщо пін не використовується взагалі в поточному контексті або не використовуєтсья тривалий час.
     * Вимкнення піна на тривалий період, може трохи скоротити споживання струму мікроконтролером.
     *
     * @param btn_id Номер віртуального піна
     */
    void disableBtn(BtnID btn_id);

    /**
     * @brief Перевіряє чи фіксується в даний момент утримання кнопки на віртуальному піні з таким номером.
     *
     * @param btn_id Номер віртуального піна
     * @return true - Якщо пін утримується. false - Інакше
     */
    bool isHolded(BtnID btn_id);

    /**
     * @brief Перевіряє чи утримується кнопка на віртуальному піні без її блокування та скидання стану.
     *
     * @param btn_id Номер віртуального піна
     * @return true - Якщо пін утримується. false - Інакше
     */
    bool isHoldedRaw(BtnID btn_id) const;

    /**
     * @brief Перевіряє чи утримується пін більше n мілісекунд, що задано в налаштуваннях вводу.
     *
     * @param btn_id Номер віртуального піна
     * @return true - Якщо пін утримується більше n мілісекунд. false - Інакше
     */
    bool isPressed(BtnID btn_id);

    /**
     * @brief Перевіряє чи було пін раніше активовано натисканням та відпущено.
     *
     * @param btn_id Номер віртуального піна
     * @return true - Якщо пін раніше було активовано та відпущено. false - Інакше
     */
    bool isReleased(BtnID btn_id);

    /**
     * @brief Встановлює час автоматичного блокування кнопки,
     * яке буде застосовано до неї після позитивного зчитування стану "is_holded".
     *
     * @param lock_duration_ms Час блокування в мілісекнудах
     */
    void setHoldLockTime(unsigned long lock_duration_ms);

    /**
     * @brief Встановлює час автоматичного блокування кнопки,
     * яке буде застосовано до неї після позитивного зчитування стану "is_released".
     *
     * @param lock_duration_ms Час блокування в мілісекнудах
     */
    void setClickLockTime(unsigned long lock_duration_ms);

    /**
     * @brief Встановлює час автоматичного блокування кнопки,
     * яке буде застосовано до неї після позитивного зчитування стану "is_pressed".
     *
     * @param lock_duration_ms Час блокування в мілісекнудах
     */
    void setPressLockTime(unsigned long lock_duration_ms);

    /**
     * @brief Службовий метод. Може бути використаний виключно для відлагодження. Виводить в консоль режим, в якому знаходиться фізичний пін мікроконтролера.
     *
     * @param pin_id Номер фізичного піна мікроконтролера
     */
    void __printPinMode(uint16_t pin_id);

#ifdef TOUCHSCREEN_SUPPORT
    /**
     * @brief Повертає значення, яке вказує, чи фіксується в даний момент дотик до сенсорного екрану.
     *
     * @return true - Якщо на сенсорному екрані зафіксовано дотик.
     * @return false - Інакше.
     */
    bool isHolded() const;

    /**
     * @brief Повертає поточний стан дотику до сенсорного екрану без блокування.
     *
     * @return true - Якщо на сенсорному екрані зафіксовано дотик.
     * @return false - Інакше.
     */
    bool isHoldedRaw() const;

    /**
     * @brief Повертає значення, яке вказує, чи утримується сенсорний екран тривалий час.
     *
     * @return true - Якщо на сенсорному екрані зафіксовано тривалий дотик.
     * @return false - Інакше
     */
    bool isPressed() const;

    /**
     * @brief Повертає значення, яке вказує, чи було зафіксовано дотик на сенсорному екрані раніше.
     *
     * @return true - Якщо на сенсорному екрані було раніше зафіксовано дотик, але тепер дотик не фіксується.
     * @return false - Інакше
     */
    bool isReleased() const;

    /**
     * @brief Повертає останній розпізнаний на сенсорному екрані жест.
     *
     * @return ITouchscreen::Swipe
     */
    ITouchscreen::Swipe getSwipe();

    /**
     * @brief Повертає X-координату останнього дотика, зафіксованого на сенсорному екрані.
     *
     * @return uint16_t
     */
    uint16_t getTouchX() const;

    /**
     * @brief Повертає Y-координату останнього дотика, зафіксованого на сенсорному екрані.
     *
     * @return uint16_t
     */
    uint16_t getTouchY() const;

#endif  // TOUCHSCREEN_SUPPORT

#if defined(KEYBOARD_SUPPORT) && !defined(CONFIG_IDF_TARGET_ESP32)
    /**
     * @brief Встановлює обробник для події натискання клавіші на фізичній клавіатурі.
     * Заміна або відписка чекає завершення обробника. Не змінюйте підписки
     * з обробників клавіатури й не очікуйте в них задачу, що відписується.
     * Якщо в USB-host для клавіатури не матиме жодного підписника,
     * відбудеться автоматичне звільнення ресурсів, та деініціалізація USB-Host.
     *
     * @param handler Обробник події
     * @param arg Аргумент, який буде передано обробнику
     */
    void onKeyPressed(KeyPressedHandler handler, void* arg = nullptr);

    /**
     * @brief Встановлює обробник для події відтискання клавіші на фізичній клавіатурі.
     * Заміна або відписка чекає завершення обробника. Діють правила onKeyPressed().
     * Якщо в USB-host для клавіатури не матиме жодного підписника,
     * відбудеться автоматичне звільнення ресурсів, та деініціалізація USB-Host.
     *
     * @param handler Обробник події
     * @param arg Аргумент, який буде передано обробнику
     */
    void onKeyReleased(KeyReleasedHandler handler, void* arg = nullptr);

    /**
     * @brief Встановлює розкладку клавіатури.
     *
     * @param layout Доступні тільки ESP_USB_HOST_KEYBOARD_LAYOUT_EN_US та ESP_USB_HOST_KEYBOARD_LAYOUT_UK_UA
     */
    void setKeyboardLayout(EspUsbHostKeyboardLayout layout);
#endif  // #if defined(KEYBOARD_SUPPORT)

  private:
    void reset();

#if defined(KEYBOARD_SUPPORT) && !defined(CONFIG_IDF_TARGET_ESP32)
    /**
     * @brief Змінює підписку після завершення поточного виклику обробника.
     *
     * @param[in,out] slot Поточний обробник.
     * @param[out] slot_arg Аргумент поточної підписки.
     * @param[in,out] handler Новий обробник, який обмінюється місцями з поточним.
     * @param arg Аргумент нового обробника.
     */
    void replaceKeyHandler(KeyPressedHandler& slot, void*& slot_arg, KeyPressedHandler& handler, void* arg);

    static void keyEventHandler(const EspUsbHostKeyboardEvent& event, void* arg);
#endif  // #if defined(KEYBOARD_SUPPORT)

    std::unordered_map<BtnID, Button> _buttons BUTTONS_TMPL;

#if defined(KEYBOARD_SUPPORT) && !defined(CONFIG_IDF_TARGET_ESP32)
    SemaphoreHandle_t _key_handler_mtx{nullptr};
    KeyPressedHandler _key_pressed_handler{nullptr};
    void* _key_pressed_arg{nullptr};
    KeyReleasedHandler _key_released_handler{nullptr};
    void* _key_released_arg{nullptr};
    bool _usb_keyboard_attached{false};

    void updateUsbHostState();
#endif

    unsigned long _hold_lock_time;
    unsigned long _click_lock_time;
    unsigned long _press_lock_time;

#ifdef EXT_INPUT
    ExtInput _ext_input;
#endif

#ifdef TOUCHSCREEN_SUPPORT
    ITouchscreen* _touchscreen{nullptr};
#endif
  };

  /**
   * @brief Глобальний об'єкт для зчитування стану вводу.
   *
   */
  extern Input _input;
}  // namespace pixeler
