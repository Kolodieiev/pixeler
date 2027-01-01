#pragma once

#include <cstdint>

class JmeInputAdapter
{
public:
  /**
   * @brief Зчитує поточний стан фізичних кнопок плати у бітову маску JmeInput::KeyMask.
   *
   * @return Бітова маска утримуваних кнопок.
   */
  static uint8_t pollKeys();
};
