/**
 * @file input_config.h
 * @brief Файл налаштувань користувацького вводу
 * @details
 */

#pragma once
#include <stdint.h>

#define EXT_INPUT  // Якщо стан кнопок зчитується з іншого МК по шині I2C.

// #define TOUCHSCREEN_SUPPORT  // Увімкнути підтримку сенсорного екрану

#ifdef TOUCHSCREEN_SUPPORT
#define TOUCH_ROTATION ROTATION_0  // Може мати значення ROTATION_0/ROTATION_90/ROTATION_180/ROTATION_270
#define TOUCH_WIDTH 320
#define TOUCH_HEIGHT 480

// -------------------------------- Обрати драйвер сенсорного екрану
#define GT911_DRIVER
// #define AXS15231B_DRIVER

// -------------------------------- Налаштуй піни, до яких підключено драйвер тачскріна
#define PIN_TOUCH_INT 21
#define PIN_TOUCH_RST 25

#endif  // TOUCHSCREEN_SUPPORT

// ---------------------------------------------------------------------------------------------------------------------------

#define KEYBOARD_SUPPORT  // Увімкнути підтримку USB-клавіатури

// -------------------------------- Закріплення віртуальних назв кнопок до виводів МК
//
// Якщо стан кнопок зчитується з іншого МК,
// - ідентифікатором віртуальної кнопки має бути позиція біта(зліва направо) в масиві байт.
// Порядок кнопок повинен відповідати визначеному порядку на допоміжному МК.
//
// Якщо стан кнопок зчитується з пінів основного МК,
// - необхідно вказувати номер піна, до якого підключено кнопку або сенсорну панель.
//
// Не можна комбінувати зчитування стану з допоміжного МК та з основного МК одночасно.
namespace pixeler
{
  enum BtnID : uint8_t
  {
    BTN_OK = 0,
    BTN_BACK,
    BTN_LEFT,
    BTN_RIGHT,
    BTN_UP,
    BTN_DOWN,
    BTN_R_UP,
    BTN_R_DOWN
  };
}  // namespace pixeler

// Макрос з ініціалізацією пінів. Між фігурними дужками потрібно додати ініціалізацію пінів, як показано нижче
// Де Button(uint8_t btn_id, bool is_touch)
#define BUTTONS_TMPL                           \
  {                                            \
      {BTN_OK, Button(BTN_OK, false)},         \
      {BTN_BACK, Button(BTN_BACK, false)},     \
      {BTN_LEFT, Button(BTN_LEFT, false)},     \
      {BTN_RIGHT, Button(BTN_RIGHT, false)},   \
      {BTN_UP, Button(BTN_UP, false)},         \
      {BTN_DOWN, Button(BTN_DOWN, false)},     \
      {BTN_R_UP, Button(BTN_R_UP, false)},     \
      {BTN_R_DOWN, Button(BTN_R_DOWN, false)}, \
  }

// -------------------------------- Налаштування чутливості сенсорних кнопок
#if defined(CONFIG_IDF_TARGET_ESP32)
#define BTN_TOUCH_TRESHOLD 65  // На ESP32 значення сенсорного датчика зменшується в момент дотику.
#else
#define BTN_TOUCH_TRESHOLD 50000  // На ESP32S3 значення сенсорного датчика збільшується в момент дотику.
#endif

#define PRESS_DURATION_TIME_MS 1000UL  // Час(мс), після спливання якого кнопка вважається утримуваною.

#define PRESS_LOCK_TIME_MS 500UL  // Час(мс) блокування кнопки після спрацювання тригеру PRESS
#define CLICK_LOCK_TIME_MS 150UL  // Час(мс) блокування кнопки після спрацювання тригеру CLICK
#define HOLD_LOCK_TIME_MS 120UL   // Час(мс) блокування кнопки після спрацювання тригеру HOLD
