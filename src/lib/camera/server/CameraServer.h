#pragma once

#include <Arduino.h>

#include <functional>

#include "../../server/FServer/FServer.h"

namespace pixeler
{
  enum class CameraControl : uint8_t
  {
    RESOLUTION,      // Роздільна здатність зображення
    QUALITY,         // Якість стиснення JPEG
    ZOOM,            // Кратність збільшення
    BRIGHTNESS,      // Яскравість
    CONTRAST,        // Контрастність
    SATURATION,      // Насиченість кольорів
    SHARPNESS,       // Різкість
    SPECIAL_EFFECT,  // Колірний ефект, наприклад сепія або негатив

    WHITE_BALANCE,  // Автоматичний баланс білого
    AWB_GAIN,       // Корекція підсилення каналів балансу білого
    WB_MODE,        // Режим балансу білого

    EXPOSURE,   // Автоматичне керування експозицією
    AEC2,       // Додаткова корекція автоматичної експозиції засобами DSP
    AE_LEVEL,   // Компенсація автоматичної експозиції
    AEC_VALUE,  // Значення експозиції для ручного керування

    GAIN,          // Автоматичне керування підсиленням
    AGC_GAIN,      // Значення підсилення для ручного керування
    GAIN_CEILING,  // Максимальне значення автоматичного підсилення

    BPC,       // Корекція дефектних чорних пікселів
    WPC,       // Корекція дефектних білих пікселів
    RAW_GMA,   // Гамма-корекція
    LENC,      // Корекція спотворень об'єктива
    H_MIRROR,  // Дзеркальне відображення по горизонталі
    V_FLIP,    // Перевертання по вертикалі
    DCW,       // Масштабування зображення засобами сенсора
    COLORBAR,  // Тестове зображення з кольоровими смугами

    LIGHT,     // Звичайна підсвітка
    IR_LIGHT,  // Інфрачервона підсвітка
    PAN,       // Команда повороту по горизонталі
    TILT,      // Команда повороту по вертикалі

    COUNT  // Кількість операцій; не є командою керування
  };

  struct CameraFrame
  {
    const uint8_t* data;
    size_t length;
    void* token;
  };

  class CameraServer
  {
  public:
    using ControlCallback = std::function<bool(int32_t)>;
    using ResolutionCallback = std::function<bool(uint16_t, uint16_t)>;
    using FrameCallback = std::function<bool(CameraFrame&)>;
    using ReleaseCallback = std::function<void(const CameraFrame&)>;

    /**
     * @brief Створює сервер для роботи на заданому порту із заданою назвою камери.
     *
     * @param port Порт HTTP-сервера.
     * @param name Назва камери; порожній рядок або nullptr означає назву «Камера».
     */
    explicit CameraServer(uint16_t port = 80, const char* name = "Камера");
    CameraServer(const CameraServer&) = delete;
    CameraServer& operator=(const CameraServer&) = delete;

    /**
     * @brief Реєструє або замінює колбек керування.
     *
     * @param control Операція керування, крім RESOLUTION, для якої використовується onResolution().
     * @param callback Колбек, що повертає результат операції; порожній колбек знімає підписку.
     * @param initial_value Поточне значення, яке передається браузеру.
     * @return true, якщо операція керування є допустимою; false, якщо ні.
     */
    bool onControl(CameraControl control, ControlCallback callback, int32_t initial_value = 0);

    /**
     * @brief Реєструє або замінює колбек зміни роздільної здатності.
     *
     * @param callback Колбек, який отримує ширину й висоту та повертає результат операції; порожній колбек знімає підписку.
     * @param width Початкова ширина зображення в пікселях.
     * @param height Початкова висота зображення в пікселях.
     * @return true, якщо роздільна здатність є у списку сервера; false, якщо ні.
     */
    bool onResolution(ResolutionCallback callback, uint16_t width, uint16_t height);

    /**
     * @brief Реєструє колбеки отримання та звільнення закодованого кадру, який підтримується браузером.
     *
     * @param acquire Колбек заповнення кадру; false означає, що зображення недоступне.
     * @param release Колбек звільнення кожного успішно отриманого кадру.
     * @param content_type MIME-тип зі статичним часом життя, наприклад "image/jpeg".
     * @return true, якщо колбеки та MIME-тип є допустимими; false, якщо ні.
     */
    bool onFrame(FrameCallback acquire, ReleaseCallback release, const char* content_type = "image/jpeg");

    /**
     * @brief Запускає сервер після підключення плати до мережі.
     */
    void begin();

    /**
     * @brief Обробляє клієнта; викликається повторно із завдання, якому належить сервер.
     */
    void handleClient();

    /**
     * @brief Зупиняє сервер.
     */
    void stop();

  private:
    /**
     * @brief Надсилає вебінтерфейс.
     */
    void sendPage();

    /**
     * @brief Надсилає поточні значення параметрів і наявність колбеків.
     */
    void sendState();

    /**
     * @brief Передає запит керування відповідному колбеку.
     */
    void sendControl();

    /**
     * @brief Отримує, надсилає та звільняє один закодований кадр.
     */
    void sendFrame();

    FServer _server;
    const String _NAME;
    ControlCallback _controls[static_cast<uint8_t>(CameraControl::COUNT)];
    ResolutionCallback _resolution_callback;
    FrameCallback _acquire;
    ReleaseCallback _release;
    const char* _content_type;
    int32_t _values[static_cast<uint8_t>(CameraControl::COUNT)]{};
  };
}  // namespace pixeler
