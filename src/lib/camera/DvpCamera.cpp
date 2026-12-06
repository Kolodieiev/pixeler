#include "DvpCamera.h"

#if CONFIG_IDF_TARGET_ESP32 || CONFIG_IDF_TARGET_ESP32S2 || CONFIG_IDF_TARGET_ESP32S3

#include <Arduino.h>
#include <esp32-hal-psram.h>

namespace pixeler
{
  DvpCamera::DvpCamera(camera_pid_t sensor_id) : _SENSOR_ID(sensor_id)
  {
  }

  DvpCamera::~DvpCamera()
  {
    if (_frame)
      releaseFrame();

    if (!stop())
      log_e("Не вдалося зупинити камеру");
  }

  bool DvpCamera::begin(const camera_config_t& config)
  {
    if (_running || esp_camera_sensor_get())
    {
      log_e("Драйвер камери вже використовується");
      return false;
    }

    if (config.fb_location == CAMERA_FB_IN_PSRAM && !psramInit())
    {
      log_e("PSRAM для буферів камери недоступна");
      return false;
    }

    if (!config.fb_count || static_cast<int32_t>(config.frame_size) < 0 || config.frame_size >= FRAMESIZE_INVALID)
    {
      log_e("Недопустима конфігурація камери");
      return false;
    }

    if (config.pixel_format != PIXFORMAT_RGB565 && config.pixel_format != PIXFORMAT_YUV422 &&
        config.pixel_format != PIXFORMAT_GRAYSCALE &&
        !(config.pixel_format == PIXFORMAT_JPEG && _SENSOR_ID == OV2640_PID))
    {
      log_e("Формат кадру не підтримується камерою");
      return false;
    }

    const esp_err_t result = esp_camera_init(&config);
    if (result != ESP_OK)
    {
      log_e("Не вдалося ініціалізувати камеру: %s", esp_err_to_name(result));
      return false;
    }

    sensor_t* current = esp_camera_sensor_get();
    if (!current || current->id.PID != _SENSOR_ID || current->status.framesize != config.frame_size)
    {
      log_e("Виявлено іншу модель камери або недоступний розмір кадру");
      const esp_err_t cleanup = esp_camera_deinit();
      if (cleanup != ESP_OK)
        log_e("Не вдалося звільнити драйвер камери: %s", esp_err_to_name(cleanup));

      return false;
    }

    _config = config;
    _running = true;
    return true;
  }

  bool DvpCamera::stop()
  {
    if (!_running)
      return true;

    if (_frame)
    {
      log_e("Спочатку поверніть кадр камери");
      return false;
    }

    const esp_err_t result = esp_camera_deinit();
    _running = false;
    if (result != ESP_OK)
    {
      log_e("Не вдалося зупинити камеру: %s", esp_err_to_name(result));
      return false;
    }

    return true;
  }

  const camera_fb_t* DvpCamera::capture()
  {
    if (!_running || _frame)
      return nullptr;

    _frame = esp_camera_fb_get();
    return _frame;
  }

  bool DvpCamera::releaseFrame()
  {
    if (!_frame)
      return false;

    esp_camera_fb_return(_frame);
    _frame = nullptr;
    return true;
  }

  sensor_t* DvpCamera::sensor() const
  {
    return _running ? esp_camera_sensor_get() : nullptr;
  }

  bool DvpCamera::setResolution(uint16_t width, uint16_t height)
  {
    if (!_running || _frame)
      return false;

    framesize_t frame_size = FRAMESIZE_INVALID;
    for (int32_t i = 0; i < FRAMESIZE_INVALID; ++i)
    {
      if (resolution[i].width == width && resolution[i].height == height)
      {
        frame_size = static_cast<framesize_t>(i);
        break;
      }
    }

    camera_sensor_info_t* info = esp_camera_sensor_get_info(&sensor()->id);
    if (frame_size == FRAMESIZE_INVALID || !info || frame_size > info->max_size)
      return false;

    if (_SENSOR_ID == OV7670_PID && frame_size != FRAMESIZE_QQVGA && frame_size != FRAMESIZE_QVGA && frame_size != FRAMESIZE_VGA)
      return false;

    if (frame_size == _config.frame_size)
      return true;

    camera_config_t config = _config;
    config.frame_size = frame_size;
    if (!stop())
      return false;

    if (begin(config))
      return true;

    if (!begin(_config))
      log_e("Не вдалося відновити попередню конфігурацію камери");

    return false;
  }

  bool DvpCamera::setBrightness(int32_t value)
  {
    if (value < -2 || value > 2)
      return false;

    sensor_t* current = sensor();
    return current && current->set_brightness && current->set_brightness(current, value) == 0;
  }

  bool DvpCamera::setContrast(int32_t value)
  {
    if (value < -2 || value > 2)
      return false;

    sensor_t* current = sensor();
    return current && current->set_contrast && current->set_contrast(current, value) == 0;
  }

  bool DvpCamera::setSaturation(int32_t value)
  {
    if (value < -2 || value > 2)
      return false;

    sensor_t* current = sensor();
    return current && current->set_saturation && current->set_saturation(current, value) == 0;
  }

  bool DvpCamera::setQuality(int32_t value)
  {
    if (value < 0 || value > 63)
      return false;

    sensor_t* current = sensor();
    return current && current->set_quality && current->set_quality(current, value) == 0;
  }

  bool DvpCamera::setWhiteBalance(bool enabled)
  {
    sensor_t* current = sensor();
    return current && current->set_whitebal && current->set_whitebal(current, enabled) == 0;
  }

  bool DvpCamera::setAutoExposure(bool enabled)
  {
    sensor_t* current = sensor();
    return current && current->set_exposure_ctrl && current->set_exposure_ctrl(current, enabled) == 0;
  }

  bool DvpCamera::setAutoGain(bool enabled)
  {
    sensor_t* current = sensor();
    return current && current->set_gain_ctrl && current->set_gain_ctrl(current, enabled) == 0;
  }

  bool DvpCamera::setMirror(bool enabled)
  {
    sensor_t* current = sensor();
    return current && current->set_hmirror && current->set_hmirror(current, enabled) == 0;
  }

  bool DvpCamera::setFlip(bool enabled)
  {
    sensor_t* current = sensor();
    return current && current->set_vflip && current->set_vflip(current, enabled) == 0;
  }

  bool DvpCamera::setColorbar(bool enabled)
  {
    sensor_t* current = sensor();
    return current && current->set_colorbar && current->set_colorbar(current, enabled) == 0;
  }

  bool DvpCamera::setGain(int32_t value)
  {
    if (value < 0 || value > 30)
      return false;

    sensor_t* current = sensor();
    return current && current->set_agc_gain && current->set_agc_gain(current, value) == 0;
  }

  bool DvpCamera::setExposure(int32_t value)
  {
    if (value < 0 || value > 1200)
      return false;

    sensor_t* current = sensor();
    return current && current->set_aec_value && current->set_aec_value(current, value) == 0;
  }

  bool DvpCamera::setGainCeiling(gainceiling_t value)
  {
    sensor_t* current = sensor();
    return current && current->set_gainceiling && current->set_gainceiling(current, value) == 0;
  }

  bool DvpCamera::setExposureLevel(int32_t value)
  {
    if (value < -2 || value > 2)
      return false;

    sensor_t* current = sensor();
    return current && current->set_ae_level && current->set_ae_level(current, value) == 0;
  }

  bool DvpCamera::setWhiteBalanceMode(int32_t value)
  {
    if (value < 0 || value > 4)
      return false;

    sensor_t* current = sensor();
    return current && current->set_wb_mode && current->set_wb_mode(current, value) == 0;
  }

  bool DvpCamera::setSpecialEffect(int32_t value)
  {
    if (value < 0 || value > 6)
      return false;

    sensor_t* current = sensor();
    return current && current->set_special_effect && current->set_special_effect(current, value) == 0;
  }

  bool DvpCamera::setWhiteBalanceGain(bool enabled)
  {
    sensor_t* current = sensor();
    return current && current->set_awb_gain && current->set_awb_gain(current, enabled) == 0;
  }

  bool DvpCamera::setAutoExposure2(bool enabled)
  {
    sensor_t* current = sensor();
    return current && current->set_aec2 && current->set_aec2(current, enabled) == 0;
  }

  bool DvpCamera::setDownsize(bool enabled)
  {
    sensor_t* current = sensor();
    return current && current->set_dcw && current->set_dcw(current, enabled) == 0;
  }

  bool DvpCamera::setBlackPixelCorrection(bool enabled)
  {
    sensor_t* current = sensor();
    return current && current->set_bpc && current->set_bpc(current, enabled) == 0;
  }

  bool DvpCamera::setWhitePixelCorrection(bool enabled)
  {
    sensor_t* current = sensor();
    return current && current->set_wpc && current->set_wpc(current, enabled) == 0;
  }

  bool DvpCamera::setGamma(bool enabled)
  {
    sensor_t* current = sensor();
    return current && current->set_raw_gma && current->set_raw_gma(current, enabled) == 0;
  }

  bool DvpCamera::setLensCorrection(bool enabled)
  {
    sensor_t* current = sensor();
    return current && current->set_lenc && current->set_lenc(current, enabled) == 0;
  }

  bool DvpCamera::setSharpness(int32_t value)
  {
    sensor_t* current = sensor();
    return current && current->set_sharpness && current->set_sharpness(current, value) == 0;
  }

  bool DvpCamera::setDenoise(int32_t value)
  {
    sensor_t* current = sensor();
    return current && current->set_denoise && current->set_denoise(current, value) == 0;
  }

  bool DvpCamera::isRunning() const
  {
    return _running;
  }
}  // namespace pixeler

#endif
