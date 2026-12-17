#pragma once

#include "context/IContext.h"
#include "lib/camera/ov5647/Ov5647.h"
#include "lib/camera/sc2336/Sc2336.h"
#include "lib/server/CameraServer/CameraServer.h"
#include "manager/res/jpeg/JPEGENC/JPEGENC.h"

class ContextCamera : public pixeler::IContext
{
public:
  /**
   * @brief Запускає камеру та сервер для перегляду кадрів.
   */
  ContextCamera();

  /**
   * @brief Зупиняє сервер і камеру та звільняє буфер JPEG.
   */
  ~ContextCamera() override;

protected:
  /**
   * @brief Обробляє запити клієнта.
   *
   * @return true, щоб продовжити обробку інтерфейсу; false, щоб її пропустити.
   */
  bool loop() override;

  /**
   * @brief Повертає до меню за жестом.
   */
  void update() override;

private:
  /**
   * @brief Встановлює розмір зображення, що надсилається браузеру.
   *
   * @param width Ширина в пікселях.
   * @param height Висота в пікселях.
   * @return true, якщо буфер підготовлено; false, якщо розмір недоступний або пам'яті недостатньо.
   */
  bool setResolution(uint16_t width, uint16_t height);

  /**
   * @brief Отримує кадр камери, масштабує та кодує його в JPEG.
   *
   * @param[out] frame Закодований кадр для сервера.
   * @return true, якщо кадр підготовлено; false у разі помилки захоплення або кодування.
   */
  bool captureFrame(pixeler::CameraFrame& frame);

  pixeler::CameraServer _server;
  pixeler::Sc2336 _sc2336;
  pixeler::Ov5647 _ov5647;
  pixeler::CsiCamera* _camera{nullptr};
  JPEGENC _encoder;
  uint8_t* _jpeg{nullptr};
  uint32_t _jpeg_capacity{0};
  uint16_t _width{0};
  uint16_t _height{0};
  bool _started{false};
};
