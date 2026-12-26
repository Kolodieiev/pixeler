#include "config/config.hpp"

#if JME_ENABLED

#include "Diagnostics.h"

#if JME_DIAGNOSTICS_ENABLED
#include <algorithm>
#include <iterator>

#include "ClassFile.h"
#include "defines.h"

namespace pixeler::jme
{
  void Diagnostics::Allocations::report()
  {
    static constexpr const char* names[] = {"JAR archive", "JAR resources", "decompression", "class metadata",
                                           "class fields", "Java stacks", "instruction maps", "RMS",
                                           "graphics", "VM objects"};
    uint32_t calls = 0, failures = 0, bytes = 0, elapsed_us = 0;
    log_i("JME diagnostics — explicit allocations outside Java heap:");
    for (uint8_t i = 0; i < static_cast<uint8_t>(AllocationKind::COUNT); ++i)
    {
      const Counter& counter = counters[i];
      calls += counter.calls;
      failures += counter.failures;
      bytes += counter.bytes;
      elapsed_us += counter.elapsed_us;
      if (!counter.calls)
        continue;
      log_i("  %s:", names[i]);
      log_i("    calls: %u", counter.calls);
      log_i("    requested bytes: %u", counter.bytes);
      log_i("    time: %u us", counter.elapsed_us);
      log_i("    longest: %u us", counter.max_us);
      log_i("    failures: %u", counter.failures);
    }
    log_i("  total calls: %u", calls);
    log_i("  total requested bytes: %u", bytes);
    log_i("  total time: %u us", elapsed_us);
    log_i("  total failures: %u", failures);
    log_i("  excludes Java heap, implicit container and library allocations");
    log_i("JME diagnostics — end explicit allocations\n");
    *this = {};
  }

  void Diagnostics::Heap::report(uint32_t used, uint32_t limit, uint32_t table_bytes)
  {
    log_i("JME diagnostics — Java heap:");
    log_i("  allocation calls: %u", alloc_count);
    log_i("  allocations up to 64 bytes: %u", small_count);
    log_i("  requested bytes: %u", alloc_bytes);
    log_i("  allocation time: %u us", alloc_us);
    log_i("  longest allocation: %u us", alloc_max_us);
    log_i("  failed attempts: %u", alloc_failed);
    log_i("  object table allocation: %u us", table_us);
    log_i("  blocks freed by GC: %u", free_count);
    log_i("  free time: %u us", free_us);
    log_i("  live payload: %u / %u bytes", used, limit);
    log_i("  object table: %u bytes", table_bytes);
    log_i("JME diagnostics — end heap\n");
    *this = {};
  }

  void Diagnostics::Vm::startPaint()
  {
    paint_started_us = diagnosticMicros();
    paint_opcodes = paint_invokes = paint_graphics_calls = 0;
    next_sample = 1021;
    std::fill(std::begin(samples), std::end(samples), Sample{});
  }

  void Diagnostics::Vm::sample(const ClassFile* owner, const uint8_t* code, std::string_view name, uint32_t size, uint32_t pc)
  {
    const uint32_t bucket = pc / 64;
    Sample* selected = &samples[0];
    for (Sample& sample : samples)
    {
      if (sample.code == code && sample.owner == owner && sample.bucket == bucket)
      {
        selected = &sample;
        break;
      }
      if (sample.count < selected->count)
        selected = &sample;
    }
    if (selected->code != code || selected->owner != owner || selected->bucket != bucket)
      *selected = {owner, code, name, size, bucket, 0};
    ++selected->count;
  }

  void Diagnostics::Vm::sampleVm(const ClassFile* owner, const uint8_t* code, std::string_view name,
                                  uint32_t size, uint32_t pc, uint8_t op)
  {
    ++vm_sample_count;
    ++vm_opcodes[op];
    const uint32_t bucket = pc / 64;
    Sample* empty = nullptr;
    for (Sample& sample : vm_samples)
    {
      if (sample.count && sample.code == code && sample.owner == owner && sample.bucket == bucket)
      {
        ++sample.count;
        return;
      }
      if (!sample.count)
        empty = &sample;
    }
    if (empty)
    {
      *empty = {owner, code, name, size, bucket, 1};
      return;
    }
    for (Sample& sample : vm_samples)
      --sample.count;
  }

  void Diagnostics::Vm::finishPaint()
  {
    const uint32_t elapsed = diagnosticMicros() - paint_started_us;
    paint_us += elapsed;
    ++paint_count;
    const Sample* hottest = &samples[0];
    for (const Sample& sample : samples)
      if (sample.count > hottest->count)
        hottest = &sample;
    if (elapsed > paint_max_us)
    {
      paint_max_us = elapsed;
      period_sample = *hottest;
      period_paint_opcodes = paint_opcodes;
      period_paint_invokes = paint_invokes;
      period_paint_graphics_calls = paint_graphics_calls;
    }
  }

  void Diagnostics::Vm::queueKeys(uint16_t queued, uint32_t now)
  {
    while (queued)
    {
      const uint32_t index = __builtin_ctz(queued);
      key_queued_ms[index] = now;
      queued &= queued - 1;
    }
  }

  void Diagnostics::Vm::deliverKey(uint32_t index, int32_t key, uint32_t now, bool painting, uint32_t workers) const
  {
    const uint32_t elapsed = now - key_queued_ms[index];
    if (elapsed < 100)
      return;

    log_i("JME diagnostics — delayed key:");
    log_i("  key: %d", static_cast<int>(key));
    log_i("  queue: %u ms", elapsed);
    log_i("  painting: %u", static_cast<unsigned>(painting));
    log_i("  workers: %u", workers);
    log_i("JME diagnostics — end delayed key\n");
  }

  void Diagnostics::Vm::recordSlowPath(uint8_t op, uint32_t elapsed_us, std::string_view call_owner, std::string_view call_name)
  {
    ++slow_calls;
    slow_us += elapsed_us;
    ++slow_opcodes[op];
    slow_opcode_us[op] += elapsed_us;
    if (call_owner.empty())
      return;

    SlowCall* worst = &slow_top_calls[0];
    for (SlowCall& entry : slow_top_calls)
    {
      if (entry.calls && entry.owner == call_owner && entry.name == call_name)
      {
        ++entry.calls;
        entry.us += elapsed_us;
        return;
      }
      if (!entry.calls)
      {
        entry = {call_owner, call_name, 1, elapsed_us};
        return;
      }
      if (entry.us < worst->us)
        worst = &entry;
    }
    if (elapsed_us > worst->us)
      *worst = {call_owner, call_name, 1, elapsed_us};
  }

  void Diagnostics::Vm::report(uint32_t now)
  {
    log_i("JME diagnostics — VM (period %u ms):", now - period_ms);
    log_i("  interpreter loop: %u us", loop_us);
    log_i("  interpreter step calls: %u", steps);
    log_i("  sampled VM opcodes: %u (1 per 1021 instructions)", vm_sample_count);
    for (uint8_t rank = 0; rank < 3; ++rank)
    {
      uint32_t best = 0;
      for (uint32_t op = 1; op < 256; ++op)
        if (vm_opcodes[op] > vm_opcodes[best])
          best = op;
      if (!vm_opcodes[best])
        break;
      log_i("  sampled opcode 0x%02x: %u", static_cast<unsigned>(best), vm_opcodes[best]);
      vm_opcodes[best] = 0;
    }
    const Sample* vm_hottest = &vm_samples[0];
    for (const Sample& sample : vm_samples)
      if (sample.count > vm_hottest->count)
        vm_hottest = &sample;
    if (vm_hottest->count)
    {
      const auto owner = vm_hottest->owner->getName();
      log_i("  VM hot method candidate: %.*s.%.*s", static_cast<int>(owner.size()), owner.data(),
            static_cast<int>(vm_hottest->name.size()), vm_hottest->name.data());
      log_i("  VM hot method bytecode length: %u", vm_hottest->size);
      log_i("  VM hot pc range: %u..%u", vm_hottest->bucket * 64, vm_hottest->bucket * 64 + 63);
      log_i("  VM hot candidate residual samples: %u", vm_hottest->count);
    }
    log_i("  ticks without runnable thread: %u", idle_ticks);
    log_i("  ticks yielded: %u", yielded_ticks);
    log_i("  ticks reaching time limit: %u", timed_ticks);
    log_i("  graphics calls: %u", graphics_calls);
    log_i("  graphics inclusive time: %u us", graphics_us);
    log_i("  completed paint calls: %u", paint_count);
    log_i("  paint elapsed time: %u us", paint_us);
    log_i("  longest paint: %u us", paint_max_us);
    log_i("  longest paint opcodes: %u", period_paint_opcodes);
    log_i("  longest paint method calls: %u", period_paint_invokes);
    log_i("  longest paint graphics calls: %u", period_paint_graphics_calls);
    if (period_sample.count)
    {
      const auto owner = period_sample.owner->getName();
      log_i("  longest paint hot method: %.*s.%.*s", static_cast<int>(owner.size()), owner.data(),
            static_cast<int>(period_sample.name.size()), period_sample.name.data());
      log_i("  hot method bytecode length: %u", period_sample.size);
      log_i("  hot pc range: %u..%u", period_sample.bucket * 64, period_sample.bucket * 64 + 63);
      log_i("  hot samples: %u (1 per 1021 opcodes)", period_sample.count);
    }
    log_i("  GameCanvas copies: %u", copy_calls);
    log_i("  GameCanvas copied pixels: %u", copy_pixels);
    log_i("  GameCanvas copy time: %u us", copy_us);
    log_i("  GC collections: %u", gc_count);
    log_i("  GC inclusive time: %u us", gc_us);
    log_i("  instruction maps allocated: %u", boundary_allocations);
    log_i("  instruction map requested bytes: %u", boundary_alloc_bytes);
    log_i("  instruction map allocation time: %u us", boundary_alloc_us);
    log_i("  instruction map allocation failures: %u", boundary_alloc_failed);
    log_i("  instruction maps built: %u", boundary_builds);
    log_i("  instruction map build time: %u us", boundary_build_us);
    log_i("  instruction map cache hits: %u", boundary_cache_hits);
    log_i("  slow path calls: %u (%u us)", slow_calls, slow_us);
    for (uint8_t rank = 0; rank < 3; ++rank)
    {
      uint32_t best = 0;
      for (uint32_t op = 1; op < 256; ++op)
        if (slow_opcode_us[op] > slow_opcode_us[best])
          best = op;
      if (!slow_opcode_us[best])
        break;
      log_i("  slow opcode 0x%02x: %u calls, %u us", static_cast<unsigned>(best), slow_opcodes[best], slow_opcode_us[best]);
      slow_opcode_us[best] = 0;
    }
    for (uint8_t rank = 0; rank < 3; ++rank)
    {
      SlowCall* best = &slow_top_calls[0];
      for (SlowCall& entry : slow_top_calls)
        if (entry.us > best->us)
          best = &entry;
      if (!best->calls)
        break;
      log_i("  slow call %.*s.%.*s: %u calls, %u us",
            static_cast<int>(best->owner.size()), best->owner.data(),
            static_cast<int>(best->name.size()), best->name.data(),
            best->calls, best->us);
      *best = {};
    }
    log_i("JME diagnostics — end VM\n");
    period_ms = now;
    loop_us = steps = graphics_us = graphics_calls = 0;
    copy_us = copy_pixels = copy_calls = gc_us = gc_count = 0;
    idle_ticks = yielded_ticks = timed_ticks = 0;
    boundary_allocations = boundary_alloc_bytes = boundary_alloc_us = boundary_alloc_failed = 0;
    boundary_builds = boundary_build_us = boundary_cache_hits = 0;
    paint_us = paint_max_us = paint_count = 0;
    period_paint_opcodes = period_paint_invokes = period_paint_graphics_calls = 0;
    period_sample = {};
    std::fill(std::begin(vm_samples), std::end(vm_samples), Sample{});
    std::fill(std::begin(vm_opcodes), std::end(vm_opcodes), 0);
    std::fill(std::begin(slow_opcodes), std::end(slow_opcodes), 0);
    std::fill(std::begin(slow_opcode_us), std::end(slow_opcode_us), 0);
    std::fill(std::begin(slow_top_calls), std::end(slow_top_calls), SlowCall{});
    vm_sample_count = 0;
    slow_calls = slow_us = 0;
  }

  void Diagnostics::Presentation::report(uint32_t now)
  {
    log_i("JME diagnostics — presentation (period %u ms):", now - start_ms);
    log_i("  VM tick total: %u us", tick_us);
    log_i("  VM ticks: %u", tick_count);
    log_i("  frames presented: %u", frame_count);
    log_i("  display flush time: %u us", flush_us);
    log_i("  display flush calls: %u", flush_count);
    log_i("  completed frame wait: %u ms", frame_wait_ms);
    log_i("JME diagnostics — end presentation\n");
    start_ms = now;
    tick_us = tick_count = flush_us = flush_count = frame_count = frame_wait_ms = 0;
  }
}  // namespace pixeler::jme
#endif

#endif  // JME_ENABLED
