#pragma once

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

namespace pixeler
{
  class RecursiveMutexGuard
  {
  public:
    /**
     * @brief Захоплює рекурсивний м'ютекс на час життя об'єкта.
     *
     * @param mutex Рекурсивний м'ютекс FreeRTOS.
     */
    explicit RecursiveMutexGuard(SemaphoreHandle_t mutex)
        : _mutex{mutex}, _locked{mutex && xSemaphoreTakeRecursive(mutex, portMAX_DELAY) == pdTRUE}
    {
    }

    ~RecursiveMutexGuard()
    {
      if (_locked)
        xSemaphoreGiveRecursive(_mutex);
    }

    /**
     * @brief Повертає результат захоплення м'ютекса.
     *
     * @return true Якщо м'ютекс захоплено. false - інакше.
     */
    explicit operator bool() const
    {
      return _locked;
    }

    RecursiveMutexGuard(const RecursiveMutexGuard&) = delete;
    RecursiveMutexGuard& operator=(const RecursiveMutexGuard&) = delete;
    RecursiveMutexGuard(RecursiveMutexGuard&&) = delete;
    RecursiveMutexGuard& operator=(RecursiveMutexGuard&&) = delete;

  private:
    SemaphoreHandle_t _mutex;
    bool _locked;
  };
}  // namespace pixeler
