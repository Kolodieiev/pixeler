#pragma once

#include <sdkconfig.h>

#if CONFIG_IDF_TARGET_ESP32 || CONFIG_IDF_TARGET_ESP32S2 || CONFIG_IDF_TARGET_ESP32S3

#include <esp_camera.h>

namespace pixeler
{
  class DvpCamera
  {
  public:
    DvpCamera(const DvpCamera&) = delete;
    DvpCamera& operator=(const DvpCamera&) = delete;

    /**
     * @brief Зупиняє драйвер і повертає отриманий кадр.
     */
    virtual ~DvpCamera();

    /**
     * @brief Ініціалізує камеру з параметрами офіційного драйвера.
     *
     * @param config Піни, формат, розмір та параметри буферів камери.
     * @return true, якщо камеру потрібної моделі ініціалізовано; false у разі помилки.
     */
    bool begin(const camera_config_t& config);

    /**
     * @brief Зупиняє камеру після повернення отриманого кадру.
     *
     * @return true, якщо камеру зупинено або вона не працювала; false, якщо кадр не повернуто або драйвер не зупинився.
     */
    bool stop();

    /**
     * @brief Отримує один кадр з драйвера.
     *
     * @return Вказівник на кадр до releaseFrame() або nullptr, якщо кадр недоступний.
     */
    const camera_fb_t* capture();

    /**
     * @brief Повертає отриманий кадр драйверу.
     *
     * @return true, якщо кадр повернуто; false, якщо активного кадру немає.
     */
    bool releaseFrame();

    /**
     * @brief Повертає інтерфейс керування сенсором офіційного драйвера.
     *
     * @return Вказівник на сенсор або nullptr, якщо камеру не ініціалізовано.
     */
    sensor_t* sensor() const;

    /**
     * @brief Змінює роздільну здатність шляхом повторної ініціалізації драйвера.
     *
     * @param width Ширина кадру в пікселях.
     * @param height Висота кадру в пікселях.
     * @return true, якщо камеру переналаштовано; false, якщо розмір не підтримується або сталася помилка.
     */
    bool setResolution(uint16_t width, uint16_t height);

    /**
     * @brief Встановлює яскравість сенсора.
     *
     * @param value Значення від -2 до 2.
     * @return true, якщо значення встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setBrightness(int32_t value);

    /**
     * @brief Встановлює контрастність сенсора.
     *
     * @param value Значення від -2 до 2.
     * @return true, якщо значення встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setContrast(int32_t value);

    /**
     * @brief Встановлює насиченість кольорів.
     *
     * @param value Значення від -2 до 2.
     * @return true, якщо значення встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setSaturation(int32_t value);

    /**
     * @brief Встановлює якість JPEG.
     *
     * @param value Значення від 0 до 63; менше означає вищу якість.
     * @return true, якщо значення встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setQuality(int32_t value);

    /**
     * @brief Вмикає або вимикає автоматичний баланс білого.
     *
     * @param enabled Бажаний стан.
     * @return true, якщо стан встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setWhiteBalance(bool enabled);

    /**
     * @brief Вмикає або вимикає автоматичну експозицію.
     *
     * @param enabled Бажаний стан.
     * @return true, якщо стан встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setAutoExposure(bool enabled);

    /**
     * @brief Вмикає або вимикає автоматичне підсилення.
     *
     * @param enabled Бажаний стан.
     * @return true, якщо стан встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setAutoGain(bool enabled);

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
     * @brief Вмикає або вимикає тестові кольорові смуги.
     *
     * @param enabled Бажаний стан.
     * @return true, якщо стан встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setColorbar(bool enabled);

    /**
     * @brief Встановлює ручне підсилення сенсора.
     *
     * @param value Значення від 0 до 30.
     * @return true, якщо значення встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setGain(int32_t value);

    /**
     * @brief Встановлює ручну експозицію сенсора.
     *
     * @param value Значення від 0 до 1200.
     * @return true, якщо значення встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setExposure(int32_t value);

    /**
     * @brief Встановлює максимальне автоматичне підсилення.
     *
     * @param value Межа підсилення драйвера.
     * @return true, якщо значення встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setGainCeiling(gainceiling_t value);

    /**
     * @brief Встановлює рівень автоматичної експозиції.
     *
     * @param value Значення від -2 до 2.
     * @return true, якщо значення встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setExposureLevel(int32_t value);

    /**
     * @brief Встановлює режим балансу білого.
     *
     * @param value Режим від 0 до 4.
     * @return true, якщо режим встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setWhiteBalanceMode(int32_t value);

    /**
     * @brief Встановлює кольоровий ефект.
     *
     * @param value Ефект від 0 до 6.
     * @return true, якщо ефект встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setSpecialEffect(int32_t value);

    /**
     * @brief Керує корекцією підсилення балансу білого.
     *
     * @param enabled Бажаний стан.
     * @return true, якщо стан встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setWhiteBalanceGain(bool enabled);

    /**
     * @brief Керує додатковим алгоритмом експозиції.
     *
     * @param enabled Бажаний стан.
     * @return true, якщо стан встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setAutoExposure2(bool enabled);

    /**
     * @brief Керує масштабуванням сенсора.
     *
     * @param enabled Бажаний стан.
     * @return true, якщо стан встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setDownsize(bool enabled);

    /**
     * @brief Керує корекцією чорних дефектних пікселів.
     *
     * @param enabled Бажаний стан.
     * @return true, якщо стан встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setBlackPixelCorrection(bool enabled);

    /**
     * @brief Керує корекцією білих дефектних пікселів.
     *
     * @param enabled Бажаний стан.
     * @return true, якщо стан встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setWhitePixelCorrection(bool enabled);

    /**
     * @brief Керує гамма-корекцією.
     *
     * @param enabled Бажаний стан.
     * @return true, якщо стан встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setGamma(bool enabled);

    /**
     * @brief Керує корекцією об'єктива.
     *
     * @param enabled Бажаний стан.
     * @return true, якщо стан встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setLensCorrection(bool enabled);

    /**
     * @brief Встановлює різкість зображення.
     *
     * @param value Значення, підтримуване сенсором.
     * @return true, якщо значення встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setSharpness(int32_t value);

    /**
     * @brief Встановлює рівень шумозаглушення.
     *
     * @param value Значення, підтримуване сенсором.
     * @return true, якщо значення встановлено; false у разі помилки або відсутності підтримки.
     */
    bool setDenoise(int32_t value);

    /**
     * @brief Повертає стан ініціалізації камери.
     *
     * @return true, якщо камера ініціалізована; false, якщо ні.
     */
    bool isRunning() const;

  protected:
    /**
     * @brief Створює обгортку для заданої моделі сенсора.
     *
     * @param sensor_id Ідентифікатор сенсора в офіційному драйвері.
     */
    explicit DvpCamera(camera_pid_t sensor_id);

  private:
    camera_config_t _config{};
    camera_fb_t* _frame{nullptr};
    const camera_pid_t _SENSOR_ID;
    bool _running{false};
  };
}  // namespace pixeler

#endif
