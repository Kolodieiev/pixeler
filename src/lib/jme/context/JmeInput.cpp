#include "../config/config.hpp"

#if JME_ENABLED

#include "JmeInput.h"

#include <iterator>

#include "../config/jme_input_config.hpp"
#include "driver/input/Input.h"

namespace pixeler::jme
{
  static constexpr unsigned long REPEAT_DELAY_MS = 400;
  static constexpr unsigned long REPEAT_INTERVAL_MS = 100;
  static constexpr uint16_t VALID_KEYS = (1u << 14) - 1;
  static constexpr size_t HELD_BUTTON_WORDS = []
  {
    uint8_t highest = 0;
    for (const auto& binding : JME_BUTTON_BINDINGS)
      if (binding.button > highest)
        highest = binding.button;
    return static_cast<size_t>(highest / 32) + 1;
  }();

  static constexpr bool hasBinding(BtnID button)
  {
    for (const auto& binding : JME_BUTTON_BINDINGS)
      if (binding.button == button)
        return true;

    return false;
  }

  static constexpr bool validBindings()
  {
    for (size_t i = 0; i < std::size(JME_BUTTON_BINDINGS); ++i)
    {
      const auto& binding = JME_BUTTON_BINDINGS[i];
      if (binding.button == JME_MODIFIER_BUTTON || ((binding.key | binding.modified_key) & ~VALID_KEYS))
        return false;

      for (size_t j = 0; j < i; ++j)
        if (binding.button == JME_BUTTON_BINDINGS[j].button)
          return false;
    }
    for (const auto& chord : JME_CHORD_BINDINGS)
      if ((chord.result & ~VALID_KEYS) || (chord.result && (chord.first_button == chord.second_button || !hasBinding(chord.first_button) || !hasBinding(chord.second_button))))
        return false;

    for (const auto& chord : JME_TRIPLE_CHORD_BINDINGS)
      if ((chord.result & ~VALID_KEYS) || (chord.result &&
          (chord.first_button == chord.second_button || chord.first_button == chord.third_button ||
           chord.second_button == chord.third_button || !hasBinding(chord.first_button) ||
           !hasBinding(chord.second_button) || !hasBinding(chord.third_button))))
        return false;

    return true;
  }

  static_assert(validBindings(), "Invalid JME button or chord bindings");

  bool JmeInput::sample(uint16_t& keys, uint16_t& repeat)
  {
    const unsigned long now = millis();
    _input.setHoldLockTime(0);
    const bool modifier = _input.isHolded(JME_MODIFIER_BUTTON);
    uint16_t held_count = 0;
    uint16_t held_keys = 0;
    uint16_t modified_key = 0;
    uint32_t held_buttons[HELD_BUTTON_WORDS]{};
    for (const auto& binding : JME_BUTTON_BINDINGS)
      if (_input.isHolded(binding.button))
      {
        ++held_count;
        const uint8_t id = binding.button;
        held_buttons[id / 32] |= 1u << (id % 32);
        held_keys |= binding.key;
        if (!modified_key)
          modified_key = binding.modified_key;
      }
    _input.setHoldLockTime(HOLD_LOCK_TIME_MS);

    keys = 0;
    repeat = 0;
    if (modifier)
    {
      if (!_modifier)
      {
        _modifier_time = now;
        _chord = 0;
      }

      bool matched = false;
      if (held_count >= 2)
        for (const auto& chord : JME_CHORD_BINDINGS)
          if (chord.result && (held_buttons[chord.first_button / 32] & (1u << (chord.first_button % 32))) &&
              (held_buttons[chord.second_button / 32] & (1u << (chord.second_button % 32))))
          {
            _chord = chord.result;
            matched = true;
            break;
          }
      if (!matched && !_chord)
      {
        if (modified_key)
          _chord = modified_key;
        else if (now - _modifier_time >= PRESS_DURATION_TIME_MS)
          return false;
      }
    }
    else if (_modifier)
    {
      keys = _chord;
    }
    else if (!_chord)
    {
      keys = held_keys;
      BtnID first_button = JME_MODIFIER_BUTTON;
      BtnID second_button = JME_MODIFIER_BUTTON;
      BtnID third_button = JME_MODIFIER_BUTTON;
      bool matched = false;
      if (held_count >= 3)
        for (const auto& chord : JME_TRIPLE_CHORD_BINDINGS)
          if (chord.result && (held_buttons[chord.first_button / 32] & (1u << (chord.first_button % 32))) &&
              (held_buttons[chord.second_button / 32] & (1u << (chord.second_button % 32))) &&
              (held_buttons[chord.third_button / 32] & (1u << (chord.third_button % 32))))
          {
            keys = chord.result;
            first_button = chord.first_button;
            second_button = chord.second_button;
            third_button = chord.third_button;
            matched = true;
            break;
          }
      if (!matched && held_count >= 2)
        for (const auto& chord : JME_CHORD_BINDINGS)
          if (chord.result && (held_buttons[chord.first_button / 32] & (1u << (chord.first_button % 32))) &&
              (held_buttons[chord.second_button / 32] & (1u << (chord.second_button % 32))))
          {
            keys = chord.result;
            first_button = chord.first_button;
            second_button = chord.second_button;
            matched = true;
            break;
          }
      if (matched)
        for (const auto& binding : JME_BUTTON_BINDINGS)
          if (binding.button != first_button && binding.button != second_button && binding.button != third_button &&
              (held_buttons[binding.button / 32] & (1u << (binding.button % 32))))
            keys |= binding.key;
    }

    if (!modifier && !held_count)
      _chord = 0;
    _modifier = modifier;

    if (keys != _previous)
    {
      _previous = keys;
      _repeat_time = now;
      _repeating = false;
    }
    else if (keys && now - _repeat_time >= (_repeating ? REPEAT_INTERVAL_MS : REPEAT_DELAY_MS))
    {
      repeat = keys;
      _repeat_time = now;
      _repeating = true;
    }
    return true;
  }
}  // namespace pixeler::jme

#endif  // JME_ENABLED
