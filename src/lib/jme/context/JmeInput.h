#pragma once

#include "../config/config.hpp"

#if JME_ENABLED

#include <cstdint>

namespace pixeler::jme
{
  enum JmeKey : uint16_t
  {
    JME_KEY_NONE = 0,
    JME_KEY_0 = 1u << 0,
    JME_KEY_1 = 1u << 1,
    JME_KEY_2 = 1u << 2,
    JME_KEY_3 = 1u << 3,
    JME_KEY_4 = 1u << 4,
    JME_KEY_5 = 1u << 5,
    JME_KEY_6 = 1u << 6,
    JME_KEY_7 = 1u << 7,
    JME_KEY_8 = 1u << 8,
    JME_KEY_9 = 1u << 9,
    JME_KEY_STAR = 1u << 10,
    JME_KEY_HASH = 1u << 11,
    JME_KEY_SOFT_LEFT = 1u << 12,
    JME_KEY_SOFT_RIGHT = 1u << 13
  };

  class JmeInput
  {
  public:
    enum KeyMask : uint8_t
    {
      KEY_NONE = 0,
      KEY_UP = 1u << 0,
      KEY_DOWN = 1u << 1,
      KEY_LEFT = 1u << 2,
      KEY_RIGHT = 1u << 3,
      KEY_OK = 1u << 4,
      KEY_BACK = 1u << 5,
      KEY_R_UP = 1u << 6,
      KEY_R_DOWN = 1u << 7
    };

    using PollKeysFn = uint8_t (*)();

    /**
     * @brief Обробляє бітову маску кнопок один раз за оновлення GUI.
     *
     * @param held_mask Бітова маска KeyMask поточно утримуваних кнопок.
     * @param exit_hold_ms Час утримання модифікатора KEY_BACK (мс) для виходу з гри.
     * @param[out] keys Маска клавіш 0–9, *, #, лівої та правої програмних клавіш.
     * @param[out] repeat Маска утримуваних клавіш для автоповтору.
     * @return true для продовження гри, false після довгого утримання модифікатора без комбінації.
     */
    bool sample(uint8_t held_mask, uint16_t exit_hold_ms, uint16_t& keys, uint16_t& repeat);

  private:
    unsigned long _modifier_time{0};
    unsigned long _repeat_time{0};
    uint16_t _previous{0};
    uint16_t _chord{0};
    bool _modifier{false};
    bool _repeating{false};
  };
}  // namespace pixeler::jme

#endif  // JME_ENABLED
