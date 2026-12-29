#include "ContextCamera.h"

#include <driver/i2c_master.h>
#include <esp32-hal-psram.h>
#include <stdlib.h>

#include "bus/I2C_Bus.h"
#include "context/WidgetCreator.h"
#include "context/menu/MenuContext.h"
#include "manager/WiFiManager.h"

static constexpr uint16_t DEFAULT_WIDTH{640};
static constexpr uint16_t DEFAULT_HEIGHT{480};
static constexpr uint16_t MAX_WIDTH{1280};
static constexpr uint16_t MAX_HEIGHT{720};
static constexpr uint16_t MCU_SIZE{16};
static constexpr uint32_t JPEG_PADDING{8192};

ContextCamera::ContextCamera() : _server(80, "Камера")
{
  setCpuFrequency(FREQ_MAX);
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  if (!pixeler::_wifi.isConnected() && !pixeler::_wifi.isApEnabled())
  {
    layout->addWidget(WidgetCreator::getStatusMsgLable(1, "Підключіть Wi-Fi та відкрийте камеру знову"));
    return;
  }

  i2c_master_bus_handle_t bus_handle{nullptr};
  pixeler::I2C_Bus* i2c_bus = pixeler::I2C_Bus::getBus(0);
  if (!i2c_bus || !i2c_bus->begin(PIN_I2C_SDA, PIN_I2C_SCL) || i2c_master_get_bus_handle(I2C_NUM_0, &bus_handle) != ESP_OK)
  {
    layout->addWidget(WidgetCreator::getStatusMsgLable(1, "Не вдалося отримати шину I2C"));
    return;
  }

  ESPVideoCamConfigClass bus;
  ESPVideoCSIConfigClass config;
  if (!bus.begin(bus_handle) || !config.begin(bus))
  {
    layout->addWidget(WidgetCreator::getStatusMsgLable(1, "Помилка налаштування камери"));
    return;
  }

  if (_sc2336.begin(config))
    _camera = &_sc2336;
  else if (_sc2336.isSensorMismatch() && _ov5647.begin(config))
    _camera = &_ov5647;
  else
  {
    layout->addWidget(WidgetCreator::getStatusMsgLable(1, "Камеру SC2336 або OV5647 не запущено"));
    return;
  }

  const bool registered =
      _server.onFrame([this](pixeler::CameraFrame& frame)
                      { return captureFrame(frame); },
                      [](const pixeler::CameraFrame&) {}) &&
      _server.onResolution([this](uint16_t width, uint16_t height)
                           { return setResolution(width, height); }, DEFAULT_WIDTH, DEFAULT_HEIGHT) &&
      _server.onControl(pixeler::CameraControl::H_MIRROR, [this](int32_t value)
                        { return (value == 0 || value == 1) && _camera->setMirror(value != 0); }) &&
      _server.onControl(pixeler::CameraControl::V_FLIP, [this](int32_t value)
                        { return (value == 0 || value == 1) && _camera->setFlip(value != 0); }) &&
      _server.onControl(pixeler::CameraControl::COLORBAR, [this](int32_t value)
                        { return (value == 0 || value == 1) && _camera->setColorbar(value != 0); });

  if (!registered || !setResolution(DEFAULT_WIDTH, DEFAULT_HEIGHT))
  {
    layout->addWidget(WidgetCreator::getStatusMsgLable(1, "Не вдалося підготувати сервер камери"));
    return;
  }

  _server.begin();
  _started = true;
  const String address = String("Камера: http://") + pixeler::_wifi.getIP();
  layout->addWidget(WidgetCreator::getStatusMsgLable(1, address.c_str()));
}

ContextCamera::~ContextCamera()
{
  if (_started)
    _server.stop();

  if (_camera && !_camera->stop())
    log_e("Не вдалося зупинити камеру");

  free(_jpeg);
}

bool ContextCamera::loop()
{
  if (_started)
    _server.handleClient();

  return true;
}

void ContextCamera::update()
{
  if (_input.getSwipe() == ITouchscreen::SWIPE_L)
    openContext(new MenuContext());
}

bool ContextCamera::setResolution(uint16_t width, uint16_t height)
{
  if (!width || !height || width > MAX_WIDTH || height > MAX_HEIGHT)
    return false;

  const uint32_t capacity = static_cast<uint32_t>(width) * height * 2u + JPEG_PADDING;
  uint8_t* jpeg = psramInit() ? static_cast<uint8_t*>(ps_malloc(capacity)) : nullptr;
  if (!jpeg)
    jpeg = static_cast<uint8_t*>(malloc(capacity));

  if (!jpeg)
    return false;

  free(_jpeg);
  _jpeg = jpeg;
  _jpeg_capacity = capacity;
  _width = width;
  _height = height;
  return true;
}

bool ContextCamera::captureFrame(pixeler::CameraFrame& frame)
{
  const ESPVideoBufferClass* source = _camera->capture();
  if (!source)
    return false;

  const uint32_t source_width = source->getWidth();
  const uint32_t source_height = source->getHeight();
  if (source->formatType() != ESP_VIDEO_FORMAT_RGB565 || !source->data() || !source_width || !source_height ||
      source_width > UINT32_MAX / source_height / sizeof(uint16_t) ||
      source->size() < source_width * source_height * sizeof(uint16_t))
  {
    if (!_camera->releaseFrame())
      log_e("Не вдалося повернути кадр камери");

    return false;
  }

  JPEGENCODE encode{};
  int result = _encoder.open(_jpeg, static_cast<int>(_jpeg_capacity - JPEG_PADDING / 2u));
  if (result == JPEGE_SUCCESS)
    result = _encoder.encodeBegin(&encode, _width, _height, JPEGE_PIXEL_RGB565, JPEGE_SUBSAMPLE_420, JPEGE_Q_HIGH);

  const uint8_t* pixels = source->data();
  uint16_t block[MCU_SIZE * MCU_SIZE];
  for (uint32_t y = 0; y < _height && result == JPEGE_SUCCESS; y += MCU_SIZE)
  {
    for (uint32_t x = 0; x < _width && result == JPEGE_SUCCESS; x += MCU_SIZE)
    {
      for (uint32_t row = 0; row < MCU_SIZE; ++row)
      {
        const uint32_t target_y = y + row < _height ? y + row : _height - 1u;
        const uint32_t source_y = target_y * source_height / _height;
        for (uint32_t col = 0; col < MCU_SIZE; ++col)
        {
          const uint32_t target_x = x + col < _width ? x + col : _width - 1u;
          const uint32_t source_x = target_x * source_width / _width;
          const uint32_t offset = (source_y * source_width + source_x) * sizeof(uint16_t);
          block[row * MCU_SIZE + col] = static_cast<uint16_t>(pixels[offset]) |
              (static_cast<uint16_t>(pixels[offset + 1u]) << 8);
        }
      }

      result = _encoder.addMCU(&encode, reinterpret_cast<uint8_t*>(block), MCU_SIZE * sizeof(uint16_t));
    }

    delay(1);
  }

  const int length = result == JPEGE_SUCCESS ? _encoder.close() : 0;
  const bool released = _camera->releaseFrame();
  if (!released || length <= 0 || _encoder.getLastError() != JPEGE_SUCCESS)
  {
    log_e("Не вдалося підготувати кадр JPEG: %d", result);
    return false;
  }

  frame.data = _jpeg;
  frame.length = static_cast<size_t>(length);
  frame.token = nullptr;
  return true;
}
