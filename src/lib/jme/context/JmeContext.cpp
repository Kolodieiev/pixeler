#include "../config/config.hpp"

#if JME_ENABLED

#include "JmeContext.h"

#include "../Diagnostics.h"
#include "../config/config.hpp"

namespace pixeler
{
  static constexpr unsigned long STOP_TIMEOUT_MS = 1000;

  bool JmeContext::execJar(const char* path, const Config& config)
  {
    setCpuFrequency(FREQ_MAX);
    _msg.clear();
    _keys = {};
    _poll_keys = config.poll_keys;
    _exit_hold_ms = config.exit_hold_ms;
    _stopping = false;
    _frame_pending = false;
    _gui_enabled = false;
    _yield_time = millis();
    _last_present = _yield_time;
#if JME_DIAGNOSTICS_ENABLED
    _diagnostics.start_ms = _yield_time;
    _diagnostics.tick_us = _diagnostics.tick_count = _diagnostics.flush_us = _diagnostics.flush_count = _diagnostics.frame_count = _diagnostics.frame_wait_ms = 0;
#endif
    if (!_vm.init(path))
    {
      _msg = "JME: не вдалося завантажити JAR або стартовий клас";
      return false;
    }

    if (!_vm.start(config.width, config.height, config.heap_bytes, config.volume, config.frame_delay_ms, config.windows_1251))
    {
      _msg = "JME: не вдалося ініціалізувати MIDlet";
      return false;
    }

#if JME_DIAGNOSTICS_ENABLED
    _diagnostics.start_ms = millis();
#endif
    _status = jme::Machine::Status::RUNNING;
    return true;
  }

  const String& JmeContext::getMsg() const
  {
    return _msg;
  }

  bool JmeContext::loop()
  {
    using Status = jme::Machine::Status;
    if (_stopping && millis() - _stop_time >= STOP_TIMEOUT_MS)
    {
      _msg = "JME: перевищено час завершення MIDlet";
      releaseContext();
      return false;
    }

    if (_status == Status::IDLE)
    {
      if (_frame_pending && !_vm.isPainting() && millis() - _last_present > UPDATE_DELAY)
        presentFrame();
      delay(1);
      _yield_time = millis();
      _status = Status::RUNNING;
    }
    else if (_status != Status::RUNNING)
    {
      return true;
    }

#if JME_DIAGNOSTICS_ENABLED
    const uint32_t diag_started = jme::diagnosticMicros();
#endif
    _status = _vm.tick();
#if JME_DIAGNOSTICS_ENABLED
    _diagnostics.tick_us += static_cast<uint32_t>(jme::diagnosticMicros()) - diag_started;
    ++_diagnostics.tick_count;
#endif
    if (_status == Status::FRAME_READY)
    {
#if JME_DIAGNOSTICS_ENABLED
      if (!_frame_pending)
        _diagnostics.frame_ready_ms = millis();
#endif

      _frame_pending = true;
      _status = Status::RUNNING;
    }

#if JME_DIAGNOSTICS_ENABLED
    const uint32_t diag_now = millis();
    if (diag_now - _diagnostics.start_ms >= 5000)
      _diagnostics.report(diag_now);
#endif
    if (_status == Status::ERROR || _status == Status::FINISHED)
    {
      if (_status == Status::ERROR)
        _msg = "JME: помилка виконання або непідтримуваний байткод";

      releaseContext();
      return false;
    }

    if (_status == Status::RUNNING && millis() - _yield_time >= jme::YIELD_INTERVAL_MS)
    {
      delay(1);
      _yield_time = millis();
    }

    return true;
  }

  void JmeContext::presentFrame()
  {
    _frame_pending = false;
    _last_present = millis();
#if JME_DIAGNOSTICS_ENABLED
    ++_diagnostics.frame_count;
    _diagnostics.frame_wait_ms += static_cast<uint32_t>(millis()) - _diagnostics.frame_ready_ms;
#endif
#ifndef DIRECT_DRAWING
#if JME_DIAGNOSTICS_ENABLED
    const uint32_t diag_flush_started = jme::diagnosticMicros();
#endif
    _display.__flush();
#if JME_DIAGNOSTICS_ENABLED
    _diagnostics.flush_us += static_cast<uint32_t>(jme::diagnosticMicros()) - diag_flush_started;
    ++_diagnostics.flush_count;
#endif
#endif
  }

  void JmeContext::update()
  {
    using Status = jme::Machine::Status;
    if (_frame_pending && !_vm.isPainting() && millis() - _last_present > UPDATE_DELAY)
      presentFrame();

    if (_status == Status::IDLE)
      _status = Status::RUNNING;

    if (_stopping)
      return;

    uint16_t keys;
    uint16_t repeat;
    const uint8_t held_mask = _poll_keys ? _poll_keys() : jme::JmeInput::KEY_NONE;
    if (!_keys.sample(held_mask, _exit_hold_ms, keys, repeat))
    {
      _stopping = true;
      _stop_time = millis();
      _vm.requestStop();
      _status = Status::RUNNING;
      return;
    }

    _vm.setKeys(keys, repeat);
#ifdef TOUCHSCREEN_SUPPORT
    _vm.setPointer(_input.isHoldedRaw(), _input.getTouchX(), _input.getTouchY());
#endif
  }
}  // namespace pixeler

#endif  // JME_ENABLED
