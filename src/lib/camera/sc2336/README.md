# SC2336

`pixeler::Sc2336` працює на ESP32-P4 з MIPI CSI через Arduino `ESP_Video` та ISP, незалежно від вебсервера. Спільний з OV5647 API реалізований у `CsiCamera`. Для роботи в SDK мають бути ввімкнені MIPI CSI, ISP, драйвер SC2336 і потрібний режим сенсора. `begin()` перевіряє ідентифікатор сенсора, тож не запустить іншу модель як SC2336.

У поточному встановленому SDK увімкнено MIPI-режим SC2336 **1280×720 RAW8, 30 кадрів/с**. Це формат сенсора; формат кадрів, що повертаються програмі, задається в `begin()` і залежить від можливостей драйвера та ISP. Наприклад, можна запитати RGB565 для обробки зображення. Клас не виконує JPEG-кодування.

```cpp
#include "lib/camera/sc2336/Sc2336.h"

ESPVideoCamConfigClass bus;
ESPVideoCSIConfigClass csi;
pixeler::Sc2336 camera;

// Для ESP32-P4-Function-EV-Board перевірте підключення й ревізію плати.
if (!bus.begin(I2C_NUM_0, 8, 7) || !csi.begin(bus))
  return;

if (!camera.begin(csi, ESP_VIDEO_FORMAT_RGB565))
  return;

const ESPVideoBufferClass* frame = camera.capture();
if (frame)
{
  const uint8_t* pixels = frame->data();
  const size_t size = frame->size();
  const uint32_t width = frame->getWidth();
  const uint32_t height = frame->getHeight();
  const esp_video_format_t format = frame->formatType();
  // Обробіть кадр до releaseFrame().
  (void)pixels;
  (void)size;
  (void)width;
  (void)height;
  (void)format;
  if (!camera.releaseFrame())
    log_e("Не вдалося повернути кадр");
}

if (!camera.stop())
  log_e("Не вдалося зупинити камеру");
```

Одночасно можна утримувати один кадр. Поверніть його перед `stop()` або `setResolution()`; при знищенні об'єкта активний кадр повертається автоматично. `releaseFrame()` повідомляє лише про запит повернення: `ESP_Video` не надає результату повернення буфера. Викликайте методи камери послідовно з одного завдання або використовуйте зовнішню синхронізацію.

`getResolution(index, width, height, fps)` перелічує доступні драйверу режими; `setResolution(width, height)` вибирає перший режим із заданими розмірами та перезапускає захоплення. Недоступний режим повертає `false` без зупинки потоку. У разі помилки перемикання виконується спроба відновлення попередньої роздільності; якщо вона не вдалася, `isRunning()` повертає `false`. У цій конфігурації SDK доступна лише одна роздільність, а перемикання між різними режимами потребує перевірки на обладнанні з відповідною конфігурацією SDK.

Спільні методи `setGain()`, `setExposure()`, `setExposureTime()`, `setAutoExposureTarget()`, `setMirror()`, `setFlip()` і `setColorbar()` передають команди офіційному драйверу. Їх підтримка, діапазони та одиниці залежать від драйвера й режиму; перевіряйте результат. `device()` надає доступ до `ESPVideoCaptureDevClass`, але не використовуйте його для зміни буферів, формату або стану потоку в обхід обгортки.

`ESP_Video` керує MMAP-буферами; їх розміщення й доступність залежать від SDK та апаратної конфігурації. Перевіряйте результат `begin()`.
