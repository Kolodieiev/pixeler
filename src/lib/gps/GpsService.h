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
    /**
     * @brief Створює сервіс для зовнішнього приймача.
     *
     * @param gps Приймач, який має існувати довше за сервіс.
     */
    explicit GpsService(IGps& gps);
    ~GpsService();
    GpsService(const GpsService&) = delete;
    GpsService& operator=(const GpsService&) = delete;

    /**
     * @brief Запускає приймач та окрему задачу читання.
     *
     * @return true Якщо приймач і задача запущені; false інакше.
     */
    bool begin();

    /**
     * @brief Зупиняє задачу читання та приймач.
     */
    void end();

    /**
     * @brief Копіює останній стан позиції із черги.
     *
     * @param[out] fix Знімок позиції.
     * @return true Якщо стан доступний; false інакше.
     */
    bool getFix(GpsFix& fix) const;

  private:
    /**
     * @brief Звільняє створені чергу та семафор завершення.
     */
    void releaseSyncObjects();
    /**
     * @brief Опитує приймач і передає його стан через чергу.
     *
     * @param argument Вказівник на сервіс GPS.
     */
    static void taskEntry(void* argument);

  private:
    IGps* _gps;
    QueueHandle_t _queue{nullptr};
    SemaphoreHandle_t _stopped{nullptr};
    TaskHandle_t _task{nullptr};
  };
}  // namespace pixeler
