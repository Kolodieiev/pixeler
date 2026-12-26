#pragma once

#include <cstddef>
#include <cstdint>

#ifndef JME_ENABLED
#define JME_ENABLED 0              // 1 — включати емулятор Java ME у збірку; 0 — повністю виключити з компіляції та Flash.
#endif
#define JME_DIAGNOSTICS_ENABLED 1  // 1 — вимірювати виконання, графіку та виділення пам'яті, 0 — виключити діагностику.
#define JME_MIDI_LOG_ENABLED 0     // 1 — інформаційний журнал MIDI та AMR-NB, 0 — вимкнути.
#define JME_IRAM_ENABLED 0         // 1 — розміщувати гарячий цикл інтерпретатора в IRAM (ESP32), 0 — звичайна компіляція у Flash.

#if JME_IRAM_ENABLED && defined(ESP_PLATFORM)
#include <esp_attr.h>
#define JME_IRAM_ATTR IRAM_ATTR
#else
#define JME_IRAM_ATTR
#endif

namespace pixeler::jme
{
  static constexpr uint32_t DEFAULT_HEAP_BYTES = 4u * 1024 * 1024;  // Стандартний ліміт даних Java-купи, байти; може задаватися під час запуску.
  static constexpr uint32_t MAX_HEAP_ENTRIES = 24576u;              // Кількість записів для об'єктів, масивів та інших значень у купі.
  static constexpr uint16_t MAX_FRAMES = 48u;                       // Максимальна глибина викликів окремого Java-потоку.
  static constexpr uint16_t MAX_SLOTS = 2048u;                      // Кількість слотів локальних змінних і операндів на Java-потік.
  static constexpr uint16_t MAX_CLASSES = 128;                      // Максимальна кількість завантажених класів.
  static constexpr uint8_t MAX_WORKERS = 4u;                        // Кількість додаткових Java-потоків, без головного.
  static constexpr size_t INTERNAL_RAM_RESERVE = 30u * 1024;        // Мінімальний запас внутрішньої RAM після виділення головного стека, байти.

  static constexpr uint32_t MAX_JAR_SIZE = 8u * 1024 * 1024;        // Максимальний розмір JAR-файла, байти.
  static constexpr uint32_t MAX_MANIFEST_SIZE = 64u * 1024;         // Максимальний розмір розпакованого маніфесту, байти.
  static constexpr uint32_t MAX_CLASS_SIZE = 1024u * 1024;          // Максимальний розмір розпакованого файла класу, байти.
  static constexpr uint32_t MAX_RESOURCE_BYTES = 4u * 1024 * 1024;  // Ліміт ресурсу JAR або даних потоку, що читаються VM, байти.
  static constexpr uint32_t MAX_MIDI_BYTES = 64u * 1024;            // Максимальний розмір MIDI та AMR під час створення програвача, байти.
  static constexpr uint32_t MAX_WAV_BYTES = 4u * 1024 * 1024;       // Максимальний розмір WAV під час створення програвача, байти.
  static constexpr uint32_t MAX_RMS_BYTES = 1024u * 1024;           // Максимальний розмір сховища записів гри, байти.

  static constexpr uint32_t TICK_BUDGET = 512000u;          // Максимальна кількість інструкцій за одну порцію роботи VM.
  static constexpr unsigned long TICK_MS = 10ul;            // Орієнтовний ліміт тривалості порції VM, мс; перевіряється періодично.
  static constexpr unsigned long YIELD_INTERVAL_MS = 50ul;  // Інтервал поступання процесором для інших задач і WDT, мс.

  static_assert(MAX_HEAP_ENTRIES > 0 && MAX_HEAP_ENTRIES <= UINT16_MAX, "Invalid JME heap entry count");
  static_assert(MAX_FRAMES > 0 && MAX_SLOTS >= 4 && MAX_CLASSES > 0 && MAX_WORKERS > 0, "Invalid JME VM limits");
  static_assert(DEFAULT_HEAP_BYTES > 0 && MAX_RESOURCE_BYTES >= 256, "Invalid JME memory or resource limits");
  static_assert(MAX_RMS_BYTES >= 80 && TICK_BUDGET > 0 && TICK_MS > 0, "Invalid JME execution or RMS limits");
}  // namespace pixeler::jme
