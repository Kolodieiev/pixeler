#pragma once

#include <sdkconfig.h>

#ifndef CONFIG_IDF_TARGET_ESP32

#include "driver/usb/UsbTypes.h"

namespace pixeler
{
  struct UsbKeyboardReport
  {
    uint8_t data[8]{};
  };

  /**
   * @brief Розбирає стандартний boot-репорт USB-миші.
   *
   * @param interface_number Номер інтерфейсу HID.
   * @param data Сирі байти репорту.
   * @param length Довжина репорту в байтах.
   * @param previous_buttons Попередня маска кнопок миші.
   * @param[out] event Заповнена подія миші.
   * @return true, якщо зафіксовано рух або зміну кнопок; false інакше.
   */
  bool parseBootMouseReport(uint8_t interface_number,
                            const uint8_t* data,
                            size_t length,
                            uint8_t previous_buttons,
                            UsbMouseEvent& event);

  /**
   * @brief Формує байт стану індикаторів (LED) клавіатури.
   *
   * @param num_lock Стан Num Lock.
   * @param caps_lock Стан Caps Lock.
   * @param scroll_lock Стан Scroll Lock.
   * @return Маска LED-бітів для HID SetReport.
   */
  uint8_t buildKeyboardLedReport(bool num_lock, bool caps_lock, bool scroll_lock);

  /**
   * @brief Порівнює попередній і поточний boot-репорти клавіатури та формує масив подій натискання/відпускання.
   *
   * @param interface_number Номер інтерфейсу HID.
   * @param previous_report Попередній 8-байтний репорт.
   * @param current_report Поточний 8-байтний репорт.
   * @param layout Активна розкладка клавіатури.
   * @param caps_lock Стан Caps Lock.
   * @param num_lock Стан Num Lock.
   * @param[out] events Буфер вихідних подій.
   * @param max_events Місткість буфера подій.
   * @return Кількість сформованих подій.
   */
  size_t buildKeyboardEvents(uint8_t interface_number,
                             const UsbKeyboardReport& previous_report,
                             const UsbKeyboardReport& current_report,
                             UsbKeyboardLayout layout,
                             bool caps_lock,
                             bool num_lock,
                             UsbKeyboardEvent* events,
                             size_t max_events);

  /**
   * @brief Перевіряє валідність 8-байтного boot-репорту клавіатури.
   *
   * @param data Сирі байти репорту.
   * @param length Довжина репорту.
   * @return true, якщо репорт валідний; false інакше.
   */
  bool isBootKeyboardReportValid(const uint8_t* data, size_t length);

  /**
   * @brief Перетворює HID keycode у Unicode-кодпоінт з урахуванням розкладки та модифікаторів.
   *
   * @param keycode Код клавіші HID.
   * @param modifiers Байт модифікаторів HID.
   * @param layout Активна розкладка.
   * @param caps_lock Стан Caps Lock.
   * @param num_lock Стан Num Lock.
   * @return Кодпоінт UTF-16/UCS-2 або 0, якщо символ не друкований.
   */
  uint16_t keycodeToUnicode(uint8_t keycode,
                            uint8_t modifiers,
                            UsbKeyboardLayout layout,
                            bool caps_lock,
                            bool num_lock);

  /**
   * @brief Кодує Unicode-кодпоінт у нуль-термінований UTF-8 рядок (до 3 байт + '\0').
   *
   * @param codepoint Кодпоінт Unicode.
   * @param[out] out Буфер на 4 байти.
   * @return Кількість записаних байт UTF-8 (0..3).
   */
  size_t unicodeToUtf8(uint16_t codepoint, char out[4]);
}  // namespace pixeler

#endif  // #ifndef CONFIG_IDF_TARGET_ESP32
