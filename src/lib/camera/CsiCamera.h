#pragma once

#include <sdkconfig.h>

#if CONFIG_IDF_TARGET_ESP32P4 && CONFIG_ESP_VIDEO_ENABLE_MIPI_CSI_VIDEO_DEVICE

#include <ESP_Video.h>
#include <esp_cam_sensor_types.h>

namespace pixeler
{
  class CsiCamera
  {
  public:
    CsiCamera(const CsiCamera&) = delete;
    CsiCamera& operator=(const CsiCamera&) = delete;

    /**
     * @brief Зупиняє захоплення та звільняє ресурси камери.
     */
    virtual ~CsiCamera();

    /**
     * @brief Запускає MIPI CSI, ISP та захоплення кадрів.
     *
     * @param config Налаштування SCCB, контактів і живлення CSI.
     * @param format Формат кадрів, який підтримується поточною конфігурацією ISP.
     * @param buffer_count Кількість буферів захоплення.
     * @return true, якщо захоплення запущено; false у разі помилки.
     */
    bool begin(const ESPVideoCSIConfigClass& config, esp_video_format_t format = ESP_VIDEO_FORMAT_RGB565, uint32_t buffer_count = 2);

    /**
     * @brief Зупиняє камеру після повернення отриманого кадру.
     *
     * @return true, якщо камеру зупинено або вона не працювала; false, якщо кадр не повернуто або потік не зупинився.
     */
    bool stop();

    /**
     * @brief Отримує один кадр.
     *
     * @return Вказівник на кадр до releaseFrame() або nullptr, якщо кадр недоступний.
     */
    const ESPVideoBufferClass* capture();

    /**
     * @brief Повертає отриманий кадр драйверу.
     *
     * @return true, якщо повернення кадру запитано; false, якщо активного кадру немає.
     */
    bool releaseFrame();

    /**
     * @brief Перевіряє, чи працює захоплення.
     *
     * @return true, якщо захоплення працює; false, якщо ні.
     */
    bool isRunning() const;

    /**
     * @brief Перевіряє, чи остання спроба запуску виявила іншу модель сенсора.
     *
     * @return true, якщо ідентифікатор прочитано й він не збігається; false, якщо модель збігається або її не вдалося визначити.
     */
    bool isSensorMismatch() const;

    /**
     * @brief Перемикає роздільну здатність на режим, доступний у SDK.
     *
     * @param width Ширина кадру в пікселях.
     * @param height Висота кадру в пікселях.
     * @return true, якщо потрібний режим активний; false, якщо він недоступний або перемикання не вдалося.
     */
    bool setResolution(uint16_t width, uint16_t height);

    /**
     * @brief Повертає параметри одного режиму сенсора, доступного в SDK.
     *
     * @param index Індекс режиму, починаючи з нуля.
     * @param[out] width Ширина кадру в пікселях.
     * @param[out] height Висота кадру в пікселях.
     * @param[out] fps Максимальна частота кадрів режиму.
     * @return true, якщо режим отримано; false, якщо камера не працює, індекс недоступний або сталася помилка.
     */
    bool getResolution(uint32_t index, uint16_t& width, uint16_t& height, uint8_t& fps) const;

    /**
     * @brief Встановлює підсилення сенсора.
     *
     * @param value Значення, яке підтримує драйвер.
     * @return true, якщо значення встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setGain(int32_t value);

    /**
     * @brief Встановлює значення експозиції сенсора.
     *
     * @param value Значення, яке підтримує драйвер.
     * @return true, якщо значення встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setExposure(int32_t value);

    /**
     * @brief Встановлює час експозиції через драйвер.
     *
     * @param value Значення у одиницях V4L2 для драйвера.
     * @return true, якщо значення встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setExposureTime(int32_t value);

    /**
     * @brief Встановлює цільовий рівень автоматичної експозиції.
     *
     * @param value Значення, яке підтримує драйвер.
     * @return true, якщо значення встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setAutoExposureTarget(int32_t value);

    /**
     * @brief Вмикає або вимикає горизонтальне дзеркалювання.
     *
     * @param enabled Бажаний стан.
     * @return true, якщо стан встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setMirror(bool enabled);

    /**
     * @brief Вмикає або вимикає вертикальне перевертання.
     *
     * @param enabled Бажаний стан.
     * @return true, якщо стан встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setFlip(bool enabled);

    /**
     * @brief Вмикає або вимикає тестовий шаблон сенсора.
     *
     * @param enabled Бажаний стан.
     * @return true, якщо стан встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setColorbar(bool enabled);

    /**
     * @brief Повертає інтерфейс керування сенсором офіційного драйвера.
     *
     * @return Вказівник на пристрій або nullptr, якщо камеру не ініціалізовано.
     */
    ESPVideoCaptureDevClass* device();

  protected:
    /**
     * @brief Створює обгортку для заданого сенсора.
     *
     * @param sensor_id Ідентифікатор сенсора.
     */
    explicit CsiCamera(uint16_t sensor_id);

  private:
    /**
     * @brief Знаходить режим сенсора з указаними розмірами.
     *
     * @param fd Дескриптор відкритого пристрою захоплення.
     * @param width Ширина кадру в пікселях.
     * @param height Висота кадру в пікселях.
     * @param[out] out_format Знайдений режим сенсора.
     * @return true, якщо режим знайдено; false, якщо він недоступний або сталася помилка.
     */
    bool findResolution(int fd, uint16_t width, uint16_t height, esp_cam_sensor_format_t& out_format) const;

    /**
     * @brief Запускає збережену конфігурацію з вибраним або типовим режимом.
     *
     * @param width Ширина кадру; нуль разом із нульовою висотою вибирає типовий режим.
     * @param height Висота кадру; нуль разом із нульовою шириною вибирає типовий режим.
     * @return true, якщо захоплення запущено; false у разі помилки.
     */
    bool startConfigured(uint16_t width, uint16_t height);

    ESPVideoClass _video;
    ESPVideoCaptureDevClass _device;
    ESPVideoBufferClass _frame;
    ESPVideoCSIConfigClass _config;
    esp_cam_sensor_format_t _sensor_format{};
    esp_video_format_t _format{ESP_VIDEO_FORMAT_UNKNOWN};
    uint32_t _buffer_count{0};
    const uint16_t _SENSOR_ID;
    bool _sensor_mismatch{false};
  };
}  // namespace pixeler

#endif
