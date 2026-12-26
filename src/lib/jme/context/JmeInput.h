#pragma once

#include "../config/config.hpp"

#if JME_ENABLED

#include <cstdint>

namespace pixeler::jme
{
  class JmeInput
  {
  public:
    /**
     * @brief Зчитує кнопки один раз за оновлення GUI.
     *
     * @param[out] keys Маска клавіш 0–9, *, #, лівої та правої програмних клавіш.
     * @param[out] repeat Маска утримуваних клавіш для автоповтору.
     * @return true для продовження гри, false після довгого утримання модифікатора без комбінації.
     */
    bool sample(uint16_t& keys, uint16_t& repeat);

  private:
    unsigned long _modifier_time{0};
    unsigned long _repeat_time{0};
    uint16_t _previous{0};
    uint16_t _chord{0};
    bool _modifier{false};
    bool _repeating{false};
  };
}

#endif  // JME_ENABLED
