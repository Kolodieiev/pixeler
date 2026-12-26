### Камери (`camera/`)

Бібліотека `src/lib/camera/` надає незалежні від вебсервера C++ обгортки для камер DVP (`DvpCamera` поверх `esp32-camera`) та MIPI CSI (`CsiCamera` поверх `ESP_Video` + ISP):

| Драйвер | Платформа / Інтерфейс | Формати |
| :--- | :--- | :--- |
| **[`OV2640`](camera/ov2640.md)** | ESP32 / S2 / S3 — DVP (`esp32-camera`) | JPEG, RGB565 |
| **[`OV7670`](camera/ov7670.md)** | ESP32 / S2 / S3 — DVP без FIFO (`esp32-camera`) | RGB565 (QQVGA, QVGA, VGA; без JPEG) |
| **[`OV5647`](camera/ov5647.md)** | ESP32-P4 — MIPI CSI + ISP (`ESP_Video`) | RAW8 → ISP RGB565 (SDK 4.0.0: 800×800; без JPEG) |
| **[`SC2336`](camera/sc2336.md)** | ESP32-P4 — MIPI CSI + ISP (`ESP_Video`) | RAW8 → ISP RGB565 (SDK: 1280×720@30; без JPEG) |
| **[Локальний CSI-патч](camera/csi_patch.md)** | ESP32-P4 (ESP-IDF 6.1.1) | Експериментальна підміна CSI-драйвера (internal RAM) |

#### Спільні правила

::: {important}
* `begin()` перевіряє ідентифікатор сенсора — інша модель буде відхилена.
* Одночасно можна утримувати **лише один кадр** (`capture()`). Обов'язково поверніть його через `releaseFrame()` до `stop()` або `setResolution()`. При знищенні об'єкта активний кадр повертається автоматично.
* Усі виклики камери та прямий доступ до `sensor()` / `device()` виконуйте послідовно з одного завдання або синхронізуйте зовнішнім блокуванням. Не змінюйте через `sensor()` / `device()` формат, розмір кадру чи стан потоку в обхід обгортки.
:::

```{toctree}
:maxdepth: 1
:hidden:

camera/ov2640.md
camera/ov7670.md
camera/ov5647.md
camera/sc2336.md
camera/csi_patch.md
```
