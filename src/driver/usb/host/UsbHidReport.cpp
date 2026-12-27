#include "UsbHidReport.h"

#ifndef CONFIG_IDF_TARGET_ESP32

#include "keymap/keymap_en_us.h"
#include "keymap/keymap_uk_ua.h"

static constexpr size_t BOOT_KEYBOARD_REPORT_SIZE = 8;
static constexpr uint8_t MOD_LEFT_SHIFT = 0x02;
static constexpr uint8_t MOD_RIGHT_SHIFT = 0x20;
static constexpr uint8_t MOD_RIGHT_ALT = 0x40;
static constexpr uint8_t LED_NUM_LOCK = 0x01;
static constexpr uint8_t LED_CAPS_LOCK = 0x02;
static constexpr uint8_t LED_SCROLL_LOCK = 0x04;

namespace pixeler
{
  static bool isCapsLockAffected(uint8_t keycode, UsbKeyboardLayout layout)
  {
    if (keycode >= 0x04 && keycode <= 0x1D)
      return true;

    if (layout == USB_KEYBOARD_LAYOUT_UK_UA)
    {
      return keycode == 0x2F || keycode == 0x30 || keycode == 0x33 ||
          keycode == 0x34 || keycode == 0x36 || keycode == 0x37 ||
          keycode == 0x64;
    }

    return false;
  }

  static uint8_t keypadKeycodeToAscii(uint8_t keycode, bool num_lock)
  {
    switch (keycode)
    {
      case 0x54:
        return '/';
      case 0x55:
        return '*';
      case 0x56:
        return '-';
      case 0x57:
        return '+';
      case 0x58:
        return '\r';
      case 0x67:
        return '=';
      default:
        break;
    }

    if (!num_lock)
      return 0;

    switch (keycode)
    {
      case 0x59:
        return '1';
      case 0x5A:
        return '2';
      case 0x5B:
        return '3';
      case 0x5C:
        return '4';
      case 0x5D:
        return '5';
      case 0x5E:
        return '6';
      case 0x5F:
        return '7';
      case 0x60:
        return '8';
      case 0x61:
        return '9';
      case 0x62:
        return '0';
      case 0x63:
        return '.';
      default:
        return 0;
    }
  }

  bool isBootKeyboardReportValid(const uint8_t* data, size_t length)
  {
    if (!data || length < BOOT_KEYBOARD_REPORT_SIZE || data[1] != 0)
      return false;

    for (size_t i = 2; i < BOOT_KEYBOARD_REPORT_SIZE; ++i)
      if (data[i] >= 0xE0)
        return false;

    return true;
  }

  size_t unicodeToUtf8(uint16_t codepoint, char out[4])
  {
    out[0] = '\0';
    out[1] = '\0';
    out[2] = '\0';
    out[3] = '\0';

    if (codepoint == 0)
      return 0;

    if (codepoint < 0x80)
    {
      out[0] = static_cast<char>(codepoint);
      return 1;
    }

    if (codepoint < 0x800)
    {
      out[0] = static_cast<char>(0xC0 | (codepoint >> 6));
      out[1] = static_cast<char>(0x80 | (codepoint & 0x3F));
      return 2;
    }

    out[0] = static_cast<char>(0xE0 | (codepoint >> 12));
    out[1] = static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F));
    out[2] = static_cast<char>(0x80 | (codepoint & 0x3F));
    return 3;
  }

  uint16_t keycodeToUnicode(uint8_t keycode,
                            uint8_t modifiers,
                            UsbKeyboardLayout layout,
                            bool caps_lock,
                            bool num_lock)
  {
    if (keycode >= 128)
      return 0;

    if ((keycode >= 0x54 && keycode <= 0x63) || keycode == 0x67)
      return keypadKeycodeToAscii(keycode, num_lock);

    const uint8_t shift = (modifiers & (MOD_LEFT_SHIFT | MOD_RIGHT_SHIFT)) ? 1 : 0;
    const uint8_t effective_shift = isCapsLockAffected(keycode, layout) ? (shift ^ (caps_lock ? 1 : 0)) : shift;

    if (layout == USB_KEYBOARD_LAYOUT_UK_UA)
    {
      // AltGr + Г (U, 0x18) -> ґ / Ґ (стандартна комбінація для ANSI-клавіатур)
      if (keycode == 0x18 && (modifiers & MOD_RIGHT_ALT))
        return effective_shift ? 0x0490 : 0x0491;

      return KEYCODE_TO_UNICODE_UK_UA[keycode][effective_shift];
    }

    return KEYCODE_TO_ASCII_EN_US[keycode][effective_shift];
  }

  bool parseBootMouseReport(uint8_t interface_number,
                            const uint8_t* data,
                            size_t length,
                            uint8_t previous_buttons,
                            UsbMouseEvent& event)
  {
    if (!data || length < 3)
      return false;

    event = UsbMouseEvent();
    event.interface_number = interface_number;
    event.previous_buttons = previous_buttons;
    event.buttons = data[0];
    event.x = static_cast<int8_t>(data[1]);
    event.y = static_cast<int8_t>(data[2]);
    event.wheel = length > 3 ? static_cast<int8_t>(data[3]) : 0;
    event.moved = event.x != 0 || event.y != 0 || event.wheel != 0;
    event.buttons_changed = event.buttons != event.previous_buttons;
    return event.moved || event.buttons_changed;
  }

  uint8_t buildKeyboardLedReport(bool num_lock, bool caps_lock, bool scroll_lock)
  {
    uint8_t leds = 0;
    if (num_lock)
      leds |= LED_NUM_LOCK;
    if (caps_lock)
      leds |= LED_CAPS_LOCK;
    if (scroll_lock)
      leds |= LED_SCROLL_LOCK;

    return leds;
  }

  size_t buildKeyboardEvents(uint8_t interface_number,
                             const UsbKeyboardReport& previous_report,
                             const UsbKeyboardReport& current_report,
                             UsbKeyboardLayout layout,
                             bool caps_lock,
                             bool num_lock,
                             UsbKeyboardEvent* events,
                             size_t max_events)
  {
    if (!events || max_events == 0)
      return 0;

    const uint8_t modifiers = current_report.data[0];
    const uint8_t* keys = current_report.data + 2;
    const uint8_t* last_keys = previous_report.data + 2;
    size_t event_count = 0;

    for (int i = 0; i < 6 && event_count < max_events; ++i)
    {
      const uint8_t key = keys[i];
      if (key == 0)
        continue;

      bool existed = false;
      for (int j = 0; j < 6; ++j)
      {
        if (last_keys[j] == key)
        {
          existed = true;
          break;
        }
      }

      if (!existed)
      {
        UsbKeyboardEvent& event = events[event_count++];
        event.interface_number = interface_number;
        event.pressed = true;
        event.released = false;
        event.keycode = key;
        event.modifiers = modifiers;
        event.unicode = keycodeToUnicode(key, modifiers, layout, caps_lock, num_lock);
        event.ascii = event.unicode < 0x80 ? static_cast<uint8_t>(event.unicode) : 0;
        unicodeToUtf8(event.unicode, event.utf8);
      }
    }

    for (int i = 0; i < 6 && event_count < max_events; ++i)
    {
      const uint8_t key = last_keys[i];
      if (key == 0)
        continue;

      bool still_pressed = false;
      for (int j = 0; j < 6; ++j)
      {
        if (keys[j] == key)
        {
          still_pressed = true;
          break;
        }
      }

      if (!still_pressed)
      {
        UsbKeyboardEvent& event = events[event_count++];
        event.interface_number = interface_number;
        event.pressed = false;
        event.released = true;
        event.keycode = key;
        event.modifiers = modifiers;
        event.unicode = keycodeToUnicode(key, previous_report.data[0], layout, caps_lock, num_lock);
        event.ascii = event.unicode < 0x80 ? static_cast<uint8_t>(event.unicode) : 0;
        unicodeToUtf8(event.unicode, event.utf8);
      }
    }

    return event_count;
  }
}  // namespace pixeler

#endif  // #ifndef CONFIG_IDF_TARGET_ESP32
