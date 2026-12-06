#include "CsiCamera.h"

#if CONFIG_IDF_TARGET_ESP32P4 && CONFIG_ESP_VIDEO_ENABLE_MIPI_CSI_VIDEO_DEVICE

#include <esp_cam_sensor_types.h>
#include <esp_video_ioctl.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <unistd.h>

extern "C" void pixeler_csi_patch_link();

namespace pixeler
{
  CsiCamera::CsiCamera(uint16_t sensor_id) : _SENSOR_ID(sensor_id)
  {
  }

  CsiCamera::~CsiCamera()
  {
    if (_frame.index() >= 0)
      releaseFrame();

    if (!stop())
      log_e("Не вдалося зупинити камеру CSI");
  }

  bool CsiCamera::begin(const ESPVideoCSIConfigClass& config, esp_video_format_t format, uint32_t buffer_count)
  {
    if (_video.isActive() || _device.isOpened() || !buffer_count)
      return false;

    pixeler_csi_patch_link();
    _sensor_mismatch = false;
    _config = config;
    _format = format;
    _buffer_count = buffer_count;
    return startConfigured(0, 0);
  }

  bool CsiCamera::findResolution(int fd, uint16_t width, uint16_t height, esp_cam_sensor_format_t& out_format) const
  {
    v4l2_sensor_format_enum entry{};
    while (ioctl(fd, VIDIOC_ENUM_SENSOR_FMT, &entry) == 0)
    {
      if (entry.format.port == ESP_CAM_SENSOR_MIPI_CSI && entry.format.width == width && entry.format.height == height)
      {
        out_format = entry.format;
        return true;
      }

      ++entry.index;
    }

    return false;
  }

  bool CsiCamera::startConfigured(uint16_t width, uint16_t height)
  {
    _sensor_mismatch = false;
    if (!_video.begin(_config))
      return false;

    const int fd = open(ESP_VIDEO_MIPI_CSI_DEVICE_NAME, O_RDWR);
    if (fd < 0)
    {
      log_e("Не вдалося відкрити пристрій камери");
      _video.end();
      return false;
    }

    esp_cam_sensor_id_t sensor_id{};
    v4l2_ext_control control{};
    control.id = ESP_CAM_SENSOR_IOC_G_CHIP_ID;
    control.p_u8 = reinterpret_cast<uint8_t*>(&sensor_id);
    control.size = sizeof(sensor_id);
    v4l2_ext_controls controls{};
    controls.ctrl_class = V4L2_CTRL_CLASS_ESP_CAM_IOCTL;
    controls.count = 1;
    controls.controls = &control;
    const bool identified = ioctl(fd, VIDIOC_G_EXT_CTRLS, &controls) == 0;
    if (!identified || sensor_id.pid != _SENSOR_ID)
    {
      _sensor_mismatch = identified;
      if (identified)
        log_e("Ідентифікатор камери CSI 0x%04x не відповідає очікуваному 0x%04x", static_cast<unsigned>(sensor_id.pid), static_cast<unsigned>(_SENSOR_ID));
      else
        log_e("Не вдалося прочитати ідентифікатор камери CSI");

      if (close(fd) != 0)
        log_e("Не вдалося закрити пристрій камери");

      _video.end();
      return false;
    }

    if (width || height)
    {
      if (!findResolution(fd, width, height, _sensor_format) || ioctl(fd, VIDIOC_S_SENSOR_FMT, &_sensor_format) != 0)
      {
        log_e("Не вдалося встановити режим CSI %ux%u", static_cast<unsigned>(width), static_cast<unsigned>(height));
        if (close(fd) != 0)
          log_e("Не вдалося закрити пристрій камери");

        _video.end();
        return false;
      }
    }

    const bool opened = _device.begin(ESP_VIDEO_MIPI_CSI_DEVICE_NAME, _buffer_count);
    const bool closed = close(fd) == 0;
    if (!opened || !closed || (width && (_device.getWidth() != width || _device.getHeight() != height)) ||
        !_device.setFormat(_format) || !_device.startCapture())
    {
      log_e("Не вдалося запустити захоплення CSI із заданим режимом");
      if (_device.isOpened())
        _device.end();

      _video.end();
      return false;
    }

    return true;
  }

  bool CsiCamera::stop()
  {
    if (_frame.index() >= 0)
    {
      log_e("Спочатку поверніть кадр камери");
      return false;
    }

    if (_device.isCaptureStarted() && !_device.stopCapture())
      return false;

    if (_device.isOpened())
      _device.end();

    if (_video.isActive())
      _video.end();

    return true;
  }

  const ESPVideoBufferClass* CsiCamera::capture()
  {
    if (!_device.isCaptureStarted() || _frame.index() >= 0)
      return nullptr;

    _frame = _device.captureBuffer();
    if (!_frame.valid())
    {
      if (_frame.index() >= 0)
        _frame.end();

      return nullptr;
    }

    return &_frame;
  }

  bool CsiCamera::releaseFrame()
  {
    if (_frame.index() < 0)
      return false;

    _frame.end();
    return true;
  }

  bool CsiCamera::isRunning() const
  {
    return _device.isCaptureStarted();
  }

  bool CsiCamera::isSensorMismatch() const
  {
    return _sensor_mismatch;
  }

  bool CsiCamera::setResolution(uint16_t width, uint16_t height)
  {
    if (!_device.isCaptureStarted() || _frame.index() >= 0 || !width || !height)
      return false;

    const uint32_t previous_width = _device.getWidth();
    const uint32_t previous_height = _device.getHeight();
    if (previous_width == width && previous_height == height)
      return true;

    const int fd = open(ESP_VIDEO_MIPI_CSI_DEVICE_NAME, O_RDWR);
    if (fd < 0)
    {
      log_e("Не вдалося відкрити пристрій для перевірки режиму");
      return false;
    }

    esp_cam_sensor_format_t sensor_format{};
    const bool supported = findResolution(fd, width, height, sensor_format);
    const bool closed = close(fd) == 0;
    if (!supported || !closed)
    {
      log_e("Режим CSI %ux%u недоступний або пристрій не закрито", static_cast<unsigned>(width), static_cast<unsigned>(height));
      return false;
    }

    if (!stop())
      return false;

    if (startConfigured(width, height))
      return true;

    if (previous_width > UINT16_MAX || previous_height > UINT16_MAX ||
        !startConfigured(static_cast<uint16_t>(previous_width), static_cast<uint16_t>(previous_height)))
      log_e("Не вдалося відновити попередній режим CSI");

    return false;
  }

  bool CsiCamera::getResolution(uint32_t index, uint16_t& width, uint16_t& height, uint8_t& fps) const
  {
    if (!_device.isCaptureStarted())
      return false;

    const int fd = open(ESP_VIDEO_MIPI_CSI_DEVICE_NAME, O_RDWR);
    if (fd < 0)
      return false;

    v4l2_sensor_format_enum entry{};
    entry.index = index;
    const bool found = ioctl(fd, VIDIOC_ENUM_SENSOR_FMT, &entry) == 0 &&
        entry.format.port == ESP_CAM_SENSOR_MIPI_CSI;
    const bool closed = close(fd) == 0;
    if (!found || !closed)
      return false;

    width = entry.format.width;
    height = entry.format.height;
    fps = entry.format.fps;
    return true;
  }

  bool CsiCamera::setGain(int32_t value)
  {
    return _device.isCaptureStarted() && _device.setSensorGain(value);
  }

  bool CsiCamera::setExposure(int32_t value)
  {
    return _device.isCaptureStarted() && _device.setSensorExposure(value);
  }

  bool CsiCamera::setExposureTime(int32_t value)
  {
    return _device.isCaptureStarted() && _device.setSensorExposureTime(value);
  }

  bool CsiCamera::setAutoExposureTarget(int32_t value)
  {
    return _device.isCaptureStarted() && _device.setSensorAETargetLevel(value);
  }

  bool CsiCamera::setMirror(bool enabled)
  {
    return _device.isCaptureStarted() && _device.setSensorHFlip(enabled);
  }

  bool CsiCamera::setFlip(bool enabled)
  {
    return _device.isCaptureStarted() && _device.setSensorVFlip(enabled);
  }

  bool CsiCamera::setColorbar(bool enabled)
  {
    return _device.isCaptureStarted() && _device.setSensorTestPattern(enabled);
  }

  ESPVideoCaptureDevClass* CsiCamera::device()
  {
    return _device.isOpened() ? &_device : nullptr;
  }
}  // namespace pixeler

#endif
