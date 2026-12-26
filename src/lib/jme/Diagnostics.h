#pragma once

#include "config/config.hpp"

#if JME_ENABLED

#include "config/config.hpp"

#if JME_DIAGNOSTICS_ENABLED
#include <string_view>
#ifdef ARDUINO
#include <Arduino.h>
#else
#include <chrono>
#endif

namespace pixeler::jme
{
  class ClassFile;

  /**
   * @brief Повертає час для вимірювання коротких інтервалів діагностики.
   *
   * @return Молодші 32 біти монотонного часу в мікросекундах.
   */
  inline uint32_t diagnosticMicros()
  {
#ifdef ARDUINO
    return static_cast<uint32_t>(micros());
#else
    return static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::microseconds>(
                                     std::chrono::steady_clock::now().time_since_epoch())
                                     .count());
#endif
  }

  class Diagnostics
  {
  public:
    enum class AllocationKind : uint8_t
    {
      ARCHIVE,
      RESOURCE,
      DECOMPRESSION,
      CLASS_METADATA,
      CLASS_FIELDS,
      STACK,
      INSTRUCTION_MAP,
      RMS,
      GRAPHICS,
      VM_OBJECT,
      COUNT
    };

    struct Allocations
    {
      struct Counter
      {
        uint32_t calls{0}, failures{0}, bytes{0}, elapsed_us{0}, max_us{0};
      };
      Counter counters[static_cast<uint8_t>(AllocationKind::COUNT)]{};

      /**
       * @brief Фіксує один явний виклик виділення пам'яті JME.
       *
       * @param kind Призначення пам'яті.
       * @param bytes Запитаний розмір у байтах.
       * @param elapsed_us Тривалість виклику в мікросекундах.
       * @param success Чи повернув алокатор пам'ять.
       */
      void record(AllocationKind kind, uint32_t bytes, uint32_t elapsed_us, bool success)
      {
        Counter& counter = counters[static_cast<uint8_t>(kind)];
        ++counter.calls;
        counter.failures += !success;
        counter.bytes += bytes;
        counter.elapsed_us += elapsed_us;
        if (elapsed_us > counter.max_us)
          counter.max_us = elapsed_us;
      }

      /** @brief Виводить і скидає статистику явних виділень за період. */
      void report();
    };

    struct Heap
    {
      uint32_t alloc_count{0}, small_count{0}, alloc_bytes{0}, alloc_us{0}, alloc_max_us{0}, alloc_failed{0};
      uint32_t free_count{0}, free_us{0}, table_us{0};

      /**
       * @brief Виводить і скидає статистику пам'яті за поточний період.
       *
       * @param used Зайняті байти даних Java-купи.
       * @param limit Ліміт даних Java-купи.
       * @param table_bytes Розмір таблиці об'єктів.
       */
      void report(uint32_t used, uint32_t limit, uint32_t table_bytes);
    };

    struct Vm
    {
      struct Sample
      {
        const ClassFile* owner{nullptr};
        const uint8_t* code{nullptr};
        std::string_view name;
        uint32_t size{0}, bucket{0}, count{0};
      };
      struct SlowCall
      {
        std::string_view owner;
        std::string_view name;
        uint32_t calls{0}, us{0};
      };
      Sample samples[16]{};
      Sample period_sample{};
      Sample vm_samples[16]{};
      SlowCall slow_top_calls[8]{};
      uint32_t vm_opcodes[256]{};
      uint32_t slow_opcodes[256]{};
      uint32_t slow_opcode_us[256]{};
      uint32_t vm_sample_count{0}, vm_sample_remaining{1021};
      uint32_t slow_calls{0}, slow_us{0};
      uint32_t key_queued_ms[14]{};
      uint32_t period_ms{0}, loop_us{0}, steps{0}, graphics_us{0}, graphics_calls{0};
      uint32_t copy_us{0}, copy_pixels{0}, copy_calls{0}, gc_us{0}, gc_count{0};
      uint32_t idle_ticks{0}, yielded_ticks{0}, timed_ticks{0};
      uint32_t boundary_allocations{0}, boundary_alloc_bytes{0}, boundary_alloc_us{0}, boundary_alloc_failed{0};
      uint32_t boundary_builds{0}, boundary_build_us{0}, boundary_cache_hits{0};
      uint32_t paint_started_us{0}, paint_us{0}, paint_max_us{0}, paint_count{0};
      uint32_t paint_opcodes{0}, paint_invokes{0}, paint_graphics_calls{0}, next_sample{1021};
      uint32_t period_paint_opcodes{0}, period_paint_invokes{0}, period_paint_graphics_calls{0};

      /** @brief Починає діагностику окремого paint. */
      void startPaint();

      /**
       * @brief Рахує опкод і вибірково запам'ятовує гарячу ділянку.
       *
       * @param owner Клас методу.
       * @param code Байткод методу.
       * @param name Назва методу.
       * @param size Довжина байткоду.
       * @param pc Позиція інструкції.
       * @param op Код інструкції.
       */
      void sampleOpcode(const ClassFile* owner, const uint8_t* code, std::string_view name, uint32_t size, uint32_t pc, uint8_t op)
      {
        ++paint_opcodes;
        if (op >= 0xb6 && op <= 0xb9)
          ++paint_invokes;
        if (paint_opcodes == next_sample) [[unlikely]]
        {
          next_sample += 1021;
          sample(owner, code, name, size, pc);
        }
      }

      /**
       * @brief Зберігає вибірку гарячої ділянки байткоду.
       *
       * @param owner Клас методу.
       * @param code Байткод методу.
       * @param name Назва методу.
       * @param size Довжина байткоду.
       * @param pc Позиція інструкції.
       */
      void sample(const ClassFile* owner, const uint8_t* code, std::string_view name, uint32_t size, uint32_t pc);

      /**
       * @brief Вибірково рахує інструкції та методи всіх Java-потоків.
       *
       * @param owner Клас методу.
       * @param code Байткод методу.
       * @param name Назва методу.
       * @param size Довжина байткоду.
       * @param pc Позиція інструкції.
       * @param op Код інструкції.
       */
      void sampleVmOpcode(const ClassFile* owner, const uint8_t* code, std::string_view name, uint32_t size, uint32_t pc, uint8_t op)
      {
        if (--vm_sample_remaining == 0) [[unlikely]]
        {
          vm_sample_remaining = 1021;
          sampleVm(owner, code, name, size, pc, op);
        }
      }

      /**
       * @brief Зберігає вибірку інструкції VM.
       *
       * @param owner Клас методу.
       * @param code Байткод методу.
       * @param name Назва методу.
       * @param size Довжина байткоду.
       * @param pc Позиція інструкції.
       * @param op Код інструкції.
       */
      void sampleVm(const ClassFile* owner, const uint8_t* code, std::string_view name, uint32_t size, uint32_t pc, uint8_t op);

      /** @brief Завершує вимірювання paint і зберігає дані найдовшого кадру. */
      void finishPaint();
      /**
       * @brief Запам'ятовує час поставлення натискань у чергу.
       *
       * @param queued Маска нових натискань.
       * @param now Поточний час у мілісекундах.
       */
      void queueKeys(uint16_t queued, uint32_t now);

      /**
       * @brief Виводить довгу затримку доставки натискання.
       *
       * @param index Індекс клавіші.
       * @param key Код Java-клавіші.
       * @param now Поточний час у мілісекундах.
       * @param painting Чи виконується paint.
       * @param workers Кількість додаткових потоків VM.
       */
      void deliverKey(uint32_t index, int32_t key, uint32_t now, bool painting, uint32_t workers) const;

      /**
       * @brief Фіксує виклик повільного шляху step() та його тривалість.
       *
       * @param op Декодований код інструкції.
       * @param elapsed_us Тривалість виконання в мікросекундах.
       * @param call_owner Клас викликаного методу або порожнє подання.
       * @param call_name Назва викликаного методу або порожнє подання.
       */
      void recordSlowPath(uint8_t op, uint32_t elapsed_us, std::string_view call_owner, std::string_view call_name);

      /**
       * @brief Виводить і скидає вимірювання VM за період.
       *
       * @param now Поточний час у мілісекундах.
       */
      void report(uint32_t now);
    };

    struct Presentation
    {
      uint32_t start_ms{0}, tick_us{0}, tick_count{0}, flush_us{0}, flush_count{0};
      uint32_t frame_count{0}, frame_wait_ms{0}, frame_ready_ms{0};
      /**
       * @brief Виводить і скидає статистику виведення кадрів.
       *
       * @param now Поточний час у мілісекундах.
       */
      void report(uint32_t now);
    };
  };

  /**
   * @brief Вимірює один явний виклик алокатора без додаткового виділення пам'яті.
   *
   * @tparam F Тип операції виділення.
   * @param statistics Лічильники поточного сеансу.
   * @param kind Призначення пам'яті.
   * @param bytes Запитаний розмір у байтах.
   * @param operation Операція, що повертає виділену пам'ять.
   * @return Результат операції виділення.
   */
  template <typename F>
  auto trackAllocation(Diagnostics::Allocations& statistics, Diagnostics::AllocationKind kind, uint32_t bytes, F operation)
  {
    const uint32_t started = diagnosticMicros();
    auto result = operation();
    statistics.record(kind, bytes, diagnosticMicros() - started, static_cast<bool>(result));
    return result;
  }
}  // namespace pixeler::jme
#endif

#endif  // JME_ENABLED
