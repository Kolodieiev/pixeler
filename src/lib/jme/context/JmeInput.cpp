#include "../config/config.hpp"

#if JME_ENABLED

#include <Arduino.h>

#include "JmeInput.h"

namespace pixeler::jme
{
  static constexpr unsigned long REPEAT_DELAY_MS = 400;
  static constexpr unsigned long REPEAT_INTERVAL_MS = 100;

  struct ButtonBinding
  {
    uint16_t key;
    uint16_t modified_key;
    uint8_t mask;
  };

  struct ChordBinding
  {
    uint16_t result;
    uint8_t mask;
  };

  static constexpr ButtonBinding BUTTON_BINDINGS[] = {
      {JME_KEY_5, JME_KEY_0, JmeInput::KEY_OK},
      {JME_KEY_SOFT_LEFT, JME_KEY_STAR, JmeInput::KEY_R_UP},
      {JME_KEY_SOFT_RIGHT, JME_KEY_HASH, JmeInput::KEY_R_DOWN},
      {JME_KEY_4, JME_KEY_SOFT_LEFT, JmeInput::KEY_LEFT},
      {JME_KEY_6, JME_KEY_SOFT_RIGHT, JmeInput::KEY_RIGHT},
      {JME_KEY_2, JME_KEY_STAR, JmeInput::KEY_UP},
      {JME_KEY_8, JME_KEY_HASH, JmeInput::KEY_DOWN},
  };

  static constexpr ChordBinding CHORD_BINDINGS[] = {
      {JME_KEY_1, JmeInput::KEY_UP | JmeInput::KEY_LEFT},
      {JME_KEY_3, JmeInput::KEY_UP | JmeInput::KEY_RIGHT},
      {JME_KEY_7, JmeInput::KEY_DOWN | JmeInput::KEY_LEFT},
      {JME_KEY_9, JmeInput::KEY_DOWN | JmeInput::KEY_RIGHT},
      {JME_KEY_0, JmeInput::KEY_R_UP | JmeInput::KEY_R_DOWN},
  };

  bool JmeInput::sample(uint8_t held_mask, uint16_t exit_hold_ms, uint16_t& keys, uint16_t& repeat)
  {
    const unsigned long now = millis();
    const bool modifier = (held_mask & KEY_BACK) != 0;
    const uint8_t action_mask = static_cast<uint8_t>(held_mask & ~KEY_BACK);

    uint16_t held_keys = 0;
    uint16_t modified_key = 0;
    if (action_mask)
      for (const ButtonBinding& binding : BUTTON_BINDINGS)
      {
        if ((action_mask & binding.mask) == 0)
          continue;

        held_keys |= binding.key;
        if (!modified_key)
          modified_key = binding.modified_key;
      }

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
      if (action_mask)
        for (const ChordBinding& chord : CHORD_BINDINGS)
          if ((action_mask & chord.mask) == chord.mask)
          {
            _chord = chord.result;
            matched = true;
            break;
          }

      if (!matched && !_chord)
      {
        if (modified_key)
          _chord = modified_key;
        else if (now - _modifier_time >= exit_hold_ms)
          return false;
      }
    }
    else if (_modifier)
    {
      keys = _chord;
    }
    else if (!_chord && action_mask)
    {
      keys = held_keys;
      uint8_t consumed_mask = 0;
      for (const ChordBinding& chord : CHORD_BINDINGS)
        if ((action_mask & chord.mask) == chord.mask)
        {
          keys = chord.result;
          consumed_mask = chord.mask;
          break;
        }

      if (consumed_mask)
      {
        const uint8_t remaining = static_cast<uint8_t>(action_mask & ~consumed_mask);
        for (const ButtonBinding& binding : BUTTON_BINDINGS)
          if (remaining & binding.mask)
            keys |= binding.key;
      }
    }

    if (!modifier && !action_mask)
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
