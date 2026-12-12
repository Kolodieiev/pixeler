#pragma once

#include "I2C_Bus.h"
#include "util/RecursiveMutexGuard.h"

namespace pixeler
{
  class I2C_BusGuard
  {
  public:
    /**
     * @brief Блокує шину на час життя об'єкта.
     *
     * @param bus Шина I2C.
     */
    explicit I2C_BusGuard(const I2C_Bus& bus) : _lock{bus._mutex} {}

    /**
     * @brief Повертає результат захоплення шини.
     *
     * @return true Якщо шину заблоковано. false - інакше.
     */
    explicit operator bool() const { return static_cast<bool>(_lock); }

  private:
    RecursiveMutexGuard _lock;
  };
}  // namespace pixeler
