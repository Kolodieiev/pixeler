#include "JmeContext.h"

#include "../config/config.hpp"

namespace pixeler
{
  static constexpr unsigned long STOP_TIMEOUT_MS = 1000;

  bool JmeContext::execJar(const char* path, const Config& config)
  {
    setCpuFrequency(FREQ_MAX);
    _msg.clear();
    _keys = {};
    _stopping = false;
    _frame_pending = false;
    _gui_enabled = false;
    _yield_time = millis();
    _last_present = _yield_time;
#if JME_PERF_LOG_ENABLED
    _profile_start = _yield_time;
    _profile_ticks = _profile_vm_ms = _profile_vm_max_ms = _profile_frames = _profile_frame_wait_ms = _profile_flush_ms = 0;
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

#if JME_PERF_LOG_ENABLED
    _profile_start = millis();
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

    if (_status != Status::RUNNING)
      return true;

#if JME_PERF_LOG_ENABLED
    const unsigned long started = millis();
#endif
    _status = _vm.tick();
#if JME_PERF_LOG_ENABLED
    const unsigned long finished = millis();
    const uint32_t elapsed = finished - started;
    ++_profile_ticks;
    _profile_vm_ms += elapsed;
    if (elapsed > _profile_vm_max_ms)
      _profile_vm_max_ms = elapsed;
#endif
    if (_status == Status::FRAME_READY)
    {
#if JME_PERF_LOG_ENABLED
      if (!_frame_pending)
        _frame_ready_time = finished;
#endif

      _frame_pending = true;
      _status = Status::RUNNING;
      if (!_vm.isPainting() && millis() - _last_present > UI_UPDATE_DELAY)
        presentFrame();
    }

#if JME_PERF_LOG_ENABLED
    if (finished - _profile_start >= 5000)
    {
      log_i("JME perf: period=%lu ms ticks=%u vm=%u ms max=%u ms frames=%u frame_wait=%u ms flush=%u ms",
            finished - _profile_start, _profile_ticks, _profile_vm_ms, _profile_vm_max_ms,
            _profile_frames, _profile_frame_wait_ms, _profile_flush_ms);
      _profile_start = finished;
      _profile_ticks = _profile_vm_ms = _profile_vm_max_ms = _profile_frames = _profile_frame_wait_ms = _profile_flush_ms = 0;
    }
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
#if JME_PERF_LOG_ENABLED
    ++_profile_frames;
    _profile_frame_wait_ms += millis() - _frame_ready_time;
#endif
#ifndef DIRECT_DRAWING
#if JME_PERF_LOG_ENABLED
    const unsigned long flush_started = millis();
#endif
    _display.__flush();
#if JME_PERF_LOG_ENABLED
    _profile_flush_ms += millis() - flush_started;
#endif
#endif
  }

  void JmeContext::update()
  {
    using Status = jme::Machine::Status;
    if (_frame_pending && !_vm.isPainting() && millis() - _last_present > UI_UPDATE_DELAY)
      presentFrame();

    if (_status == Status::IDLE)
      _status = Status::RUNNING;

    if (_stopping)
      return;

    uint16_t keys;
    uint16_t repeat;
    if (!_keys.sample(keys, repeat))
    {
      _stopping = true;
      _stop_time = millis();
      _vm.requestStop();
      _status = Status::RUNNING;
      return;
    }

    _vm.setKeys(keys, repeat);
#ifdef TOUCHSCREEN_SUPPORT
    _input.setHoldLockTime(0);
    const bool down = _input.isHolded();
    _input.setHoldLockTime(HOLD_LOCK_TIME_MS);
    _vm.setPointer(down, _input.getTouchX(), _input.getTouchY());
#endif
  }
}  // namespace pixeler
