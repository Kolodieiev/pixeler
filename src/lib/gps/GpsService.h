/**
 * @file GpsService.h
 * @brief Асинхронне отримання координат від джерела IGps.
 */
#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include "IGps.h"

namespace pixeler
{
  class GpsService final
  {
  public:
    explicit GpsService(IGps& gps);
    ~GpsService();
    GpsService(const GpsService&) = delete;
    GpsService& operator=(const GpsService&) = delete;

    /**
     * @brief Запускає приймач та окрему задачу читання.
     * @return true Якщо приймач і задача запущені.
     */
    bool begin();

    /**
     * @brief Зупиняє задачу читання та приймач.
     */
    void end();

    /**
     * @brief Копіює останній стан позиції із черги.
     * @param[out] fix Знімок позиції.
     * @return true Якщо стан доступний.
     */
    bool getFix(GpsFix& fix) const;

  private:
    static void taskEntry(void* argument);

  private:
    IGps* _gps;
    QueueHandle_t _queue{nullptr};
    SemaphoreHandle_t _stopped{nullptr};
    TaskHandle_t _task{nullptr};
  };
}  // namespace pixeler
