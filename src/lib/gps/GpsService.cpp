#include "GpsService.h"

static constexpr uint32_t GPS_TASK_STACK_SIZE = 4096;
static constexpr UBaseType_t GPS_TASK_PRIORITY = 10;
static constexpr BaseType_t GPS_TASK_CORE = 0;
static constexpr unsigned long GPS_TASK_DELAY = 10UL;
static constexpr char GPS_TASK_NAME[] = "gps";
static constexpr char GPS_QUEUE_ERROR[] = "Не вдалося передати стан GPS";
static constexpr char GPS_STOP_ERROR[] = "Не вдалося завершити задачу GPS";

namespace pixeler
{
  GpsService::GpsService(IGps& gps) : _gps(&gps)
  {
  }

  GpsService::~GpsService()
  {
    end();
  }

  void GpsService::releaseSyncObjects()
  {
    vSemaphoreDelete(_stopped);
    _stopped = nullptr;
    vQueueDelete(_queue);
    _queue = nullptr;
  }

  bool GpsService::begin()
  {
    if (_task)
      return true;

    _queue = xQueueCreate(1, sizeof(GpsFix));
    if (!_queue)
      return false;

    _stopped = xSemaphoreCreateBinary();
    if (!_stopped)
    {
      vQueueDelete(_queue);
      _queue = nullptr;
      return false;
    }

    if (!_gps->begin())
    {
      releaseSyncObjects();
      return false;
    }

    if (xTaskCreatePinnedToCore(taskEntry, GPS_TASK_NAME, GPS_TASK_STACK_SIZE, this, GPS_TASK_PRIORITY, &_task, GPS_TASK_CORE) != pdPASS)
    {
      _gps->end();
      releaseSyncObjects();
      _task = nullptr;
      return false;
    }

    return true;
  }

  void GpsService::end()
  {
    if (!_task)
      return;

    xTaskNotifyGive(_task);
    while (xSemaphoreTake(_stopped, portMAX_DELAY) != pdTRUE)
      delay(1);
    _task = nullptr;
    _gps->end();
    releaseSyncObjects();
  }

  bool GpsService::getFix(GpsFix& fix) const
  {
    return _queue && xQueuePeek(_queue, &fix, 0) == pdTRUE;
  }

  void GpsService::taskEntry(void* argument)
  {
    GpsService* self = static_cast<GpsService*>(argument);
    while (ulTaskNotifyTake(pdTRUE, 0) == 0)
    {
      self->_gps->poll();
      const GpsFix fix = self->_gps->getFix();
      if (xQueueOverwrite(self->_queue, &fix) != pdPASS)
        log_e("%s", GPS_QUEUE_ERROR);

      delay(GPS_TASK_DELAY);
    }
    if (xSemaphoreGive(self->_stopped) != pdTRUE)
      log_e("%s", GPS_STOP_ERROR);

    vTaskDelete(nullptr);
  }
}  // namespace pixeler
