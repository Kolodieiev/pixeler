#pragma once

#include "context/IContext.h"
#include "lib/camera/ov2640/Ov2640.h"
#include "lib/server/CameraServer/CameraServer.h"

class CameraContext : public pixeler::IContext
{
public:
  /**
   * @brief Запускає камеру та вебсервер.
   */
  CameraContext();

  /**
   * @brief Зупиняє сервер, камеру та мережу.
   */
  ~CameraContext() override;

protected:
  /**
   * @brief Обробляє запити вебсервера.
   *
   * @return true, щоб продовжити обробку контексту; false, щоб її пропустити.
   */
  bool loop() override;

  /**
   * @brief Оновлює стан контексту.
   */
  void update() override;

private:
  /**
   * @brief Підключається до мережі або створює точку доступу.
   *
   * @return true, якщо мережа готова; false у разі помилки.
   */
  bool initWiFi();

  /**
   * @brief Ініціалізує камеру AI Thinker ESP32-CAM.
   *
   * @return true, якщо камера готова; false у разі помилки.
   */
  bool initCamera();

  /**
   * @brief Реєструє обробники кадрів і налаштувань камери.
   *
   * @return true, якщо обробники зареєстровано; false у разі помилки.
   */
  bool initServer();

  /**
   * @brief Застосовує параметр сенсора та перевіряє його значення.
   *
   * @param control Параметр камери.
   * @param value Нове значення.
   * @return true, якщо параметр застосовано; false у разі помилки.
   */
  bool setControl(pixeler::CameraControl control, int32_t value);

  /**
   * @brief Змінює роздільність і відновлює параметри сенсора.
   *
   * @param width Ширина кадру.
   * @param height Висота кадру.
   * @return true, якщо роздільність встановлено; false у разі помилки.
   */
  bool setResolution(uint16_t width, uint16_t height);

  pixeler::Ov2640 _camera;
  pixeler::CameraServer _server;
  int32_t _values[static_cast<uint8_t>(pixeler::CameraControl::COUNT)]{};
  bool _started{false};
};
