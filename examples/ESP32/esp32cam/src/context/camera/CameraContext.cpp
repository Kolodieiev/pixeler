#include "CameraContext.h"

#include "manager/WiFiManager.h"

static constexpr char WIFI_SSID[] = "xxxxxxxxx";
static constexpr char WIFI_PASSWORD[] = "xxxxxxxx";
static constexpr char AP_SSID[] = "PixelerEspCam";
static constexpr char AP_PASSWORD[] = "password";
static constexpr uint8_t PIN_FLASH_LED = 4;
static constexpr uint16_t FRAME_WIDTH = 320;
static constexpr uint16_t FRAME_HEIGHT = 240;
static constexpr uint8_t JPEG_QUALITY = 12;

CameraContext::CameraContext() : _server(80, "ESP32-CAM")
{
  setCpuFrequency(FREQ_MAX);

  pinMode(PIN_FLASH_LED, OUTPUT);
  digitalWrite(PIN_FLASH_LED, LOW);

  if (!initCamera())
  {
    log_e("Не вдалося запустити камеру");
    return;
  }

  if (!initWiFi())
  {
    log_e("Не вдалося запустити Wi-Fi");
    if (!_camera.stop())
      log_e("Не вдалося зупинити камеру");

    pixeler::_wifi.disable();
    return;
  }

  if (!initServer())
  {
    log_e("Не вдалося налаштувати сервер камери");
    if (!_camera.stop())
      log_e("Не вдалося зупинити камеру");

    pixeler::_wifi.disable();
    return;
  }

  _server.begin();
  _started = true;
  log_i("Камера: http://%s", pixeler::_wifi.getIP().c_str());
}

CameraContext::~CameraContext()
{
  if (_started)
    _server.stop();

  if (!_camera.stop())
    log_e("Не вдалося зупинити камеру");

  digitalWrite(PIN_FLASH_LED, LOW);
  pixeler::_wifi.disable();
}

bool CameraContext::loop()
{
  if (_started)
    _server.handleClient();

  return true;
}

void CameraContext::update()
{
}

bool CameraContext::initWiFi()
{
  bool found = false;
  pixeler::_wifi.onScanComplete([](void*) {}, nullptr);
  if (pixeler::_wifi.startScan())
  {
    while (pixeler::_wifi.isBusy())
      delay(50);

    for (const String& ssid : pixeler::_wifi.getScanResult())
    {
      if (ssid == WIFI_SSID)
      {
        found = true;
        break;
      }
    }
  }
  pixeler::_wifi.onScanComplete(nullptr, nullptr);

  if (found && pixeler::_wifi.tryConnectTo(WIFI_SSID, WIFI_PASSWORD))
  {
    while (pixeler::_wifi.isBusy())
      delay(50);

    if (pixeler::_wifi.isConnected())
      return true;
  }

  pixeler::_wifi.disconnect();
  log_i("Мережа недоступна, створення точки доступу");
  return pixeler::_wifi.createAP(AP_SSID, AP_PASSWORD);
}

bool CameraContext::initCamera()
{
  camera_config_t config{};
  config.pin_pwdn = 32;
  config.pin_reset = -1;
  config.pin_xclk = 0;
  config.pin_sccb_sda = 26;
  config.pin_sccb_scl = 27;
  config.pin_d7 = 35;
  config.pin_d6 = 34;
  config.pin_d5 = 39;
  config.pin_d4 = 36;
  config.pin_d3 = 21;
  config.pin_d2 = 19;
  config.pin_d1 = 18;
  config.pin_d0 = 5;
  config.pin_vsync = 25;
  config.pin_href = 23;
  config.pin_pclk = 22;
  config.xclk_freq_hz = 20000000;
  config.ledc_timer = LEDC_TIMER_0;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.pixel_format = PIXFORMAT_JPEG;
  config.frame_size = FRAMESIZE_QVGA;
  config.jpeg_quality = JPEG_QUALITY;
  config.fb_count = 1;
  config.fb_location = psramInit() ? CAMERA_FB_IN_PSRAM : CAMERA_FB_IN_DRAM;
  config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
  return _camera.begin(config);
}

bool CameraContext::initServer()
{
  using pixeler::CameraControl;
  sensor_t* sensor = _camera.sensor();
  if (!sensor)
    return false;

  const auto& status = sensor->status;
  _values[static_cast<uint8_t>(CameraControl::QUALITY)] = status.quality;
  _values[static_cast<uint8_t>(CameraControl::BRIGHTNESS)] = status.brightness;
  _values[static_cast<uint8_t>(CameraControl::CONTRAST)] = status.contrast;
  _values[static_cast<uint8_t>(CameraControl::SATURATION)] = status.saturation;
  _values[static_cast<uint8_t>(CameraControl::SPECIAL_EFFECT)] = status.special_effect;
  _values[static_cast<uint8_t>(CameraControl::WHITE_BALANCE)] = status.awb;
  _values[static_cast<uint8_t>(CameraControl::AWB_GAIN)] = status.awb_gain;
  _values[static_cast<uint8_t>(CameraControl::WB_MODE)] = status.wb_mode;
  _values[static_cast<uint8_t>(CameraControl::EXPOSURE)] = status.aec;
  _values[static_cast<uint8_t>(CameraControl::AEC2)] = status.aec2;
  _values[static_cast<uint8_t>(CameraControl::AE_LEVEL)] = status.ae_level;
  _values[static_cast<uint8_t>(CameraControl::AEC_VALUE)] = status.aec_value;
  _values[static_cast<uint8_t>(CameraControl::GAIN)] = status.agc;
  _values[static_cast<uint8_t>(CameraControl::AGC_GAIN)] = status.agc_gain;
  _values[static_cast<uint8_t>(CameraControl::GAIN_CEILING)] = status.gainceiling;
  _values[static_cast<uint8_t>(CameraControl::BPC)] = status.bpc;
  _values[static_cast<uint8_t>(CameraControl::WPC)] = status.wpc;
  _values[static_cast<uint8_t>(CameraControl::RAW_GMA)] = status.raw_gma;
  _values[static_cast<uint8_t>(CameraControl::LENC)] = status.lenc;
  _values[static_cast<uint8_t>(CameraControl::H_MIRROR)] = status.hmirror;
  _values[static_cast<uint8_t>(CameraControl::V_FLIP)] = status.vflip;
  _values[static_cast<uint8_t>(CameraControl::DCW)] = status.dcw;
  _values[static_cast<uint8_t>(CameraControl::COLORBAR)] = status.colorbar;

  if (!_server.onFrame(
          [this](pixeler::CameraFrame& frame)
          {
            const camera_fb_t* captured = _camera.capture();
            if (!captured)
              return false;

            frame.data = captured->buf;
            frame.length = captured->len;
            frame.token = nullptr;
            return true;
          },
          [this](const pixeler::CameraFrame&)
          {
            if (!_camera.releaseFrame())
              log_e("Не вдалося повернути кадр камери");
          }) ||
      !_server.onResolution([this](uint16_t width, uint16_t height)
                            { return setResolution(width, height); }, FRAME_WIDTH, FRAME_HEIGHT))
    return false;

  for (uint8_t i = static_cast<uint8_t>(CameraControl::QUALITY);
       i <= static_cast<uint8_t>(CameraControl::LIGHT); ++i)
  {
    const CameraControl control = static_cast<CameraControl>(i);
    if (control == CameraControl::ZOOM || control == CameraControl::SHARPNESS)
      continue;

    if (!_server.onControl(control, [this, control](int32_t value)
                           { return setControl(control, value); }, _values[i]))
      return false;
  }

  return true;
}

bool CameraContext::setControl(pixeler::CameraControl control, int32_t value)
{
  using pixeler::CameraControl;
  bool result = false;
  switch (control)
  {
    case CameraControl::QUALITY:
      result = value >= 4 && _camera.setQuality(value);
      break;
    case CameraControl::BRIGHTNESS:
      result = _camera.setBrightness(value);
      break;
    case CameraControl::CONTRAST:
      result = _camera.setContrast(value);
      break;
    case CameraControl::SATURATION:
      result = _camera.setSaturation(value);
      break;
    case CameraControl::SPECIAL_EFFECT:
      result = _camera.setSpecialEffect(value);
      break;
    case CameraControl::WHITE_BALANCE:
      result = (value == 0 || value == 1) && _camera.setWhiteBalance(value);
      break;
    case CameraControl::AWB_GAIN:
      result = (value == 0 || value == 1) && _camera.setWhiteBalanceGain(value);
      break;
    case CameraControl::WB_MODE:
      result = _camera.setWhiteBalanceMode(value);
      break;
    case CameraControl::EXPOSURE:
      result = (value == 0 || value == 1) && _camera.setAutoExposure(value);
      break;
    case CameraControl::AEC2:
      result = (value == 0 || value == 1) && _camera.setAutoExposure2(value);
      break;
    case CameraControl::AE_LEVEL:
      result = _camera.setExposureLevel(value);
      break;
    case CameraControl::AEC_VALUE:
      result = _camera.setExposure(value);
      break;
    case CameraControl::GAIN:
      result = (value == 0 || value == 1) && _camera.setAutoGain(value);
      break;
    case CameraControl::AGC_GAIN:
      result = _camera.setGain(value);
      break;
    case CameraControl::GAIN_CEILING:
      result = value >= 0 && value <= 6 && _camera.setGainCeiling(static_cast<gainceiling_t>(value));
      break;
    case CameraControl::BPC:
      result = (value == 0 || value == 1) && _camera.setBlackPixelCorrection(value);
      break;
    case CameraControl::WPC:
      result = (value == 0 || value == 1) && _camera.setWhitePixelCorrection(value);
      break;
    case CameraControl::RAW_GMA:
      result = (value == 0 || value == 1) && _camera.setGamma(value);
      break;
    case CameraControl::LENC:
      result = (value == 0 || value == 1) && _camera.setLensCorrection(value);
      break;
    case CameraControl::H_MIRROR:
      result = (value == 0 || value == 1) && _camera.setMirror(value);
      break;
    case CameraControl::V_FLIP:
      result = (value == 0 || value == 1) && _camera.setFlip(value);
      break;
    case CameraControl::DCW:
      result = (value == 0 || value == 1) && _camera.setDownsize(value);
      break;
    case CameraControl::COLORBAR:
      result = (value == 0 || value == 1) && _camera.setColorbar(value);
      break;
    case CameraControl::LIGHT:
      if (value == 0 || value == 1)
      {
        digitalWrite(PIN_FLASH_LED, value ? HIGH : LOW);
        result = true;
      }
      break;
    default:
      break;
  }

  if (result)
    _values[static_cast<uint8_t>(control)] = value;

  return result;
}

bool CameraContext::setResolution(uint16_t width, uint16_t height)
{
  using pixeler::CameraControl;
  const bool changed = _camera.setResolution(width, height);
  if (!_camera.isRunning())
    return false;

  bool restored = true;
  for (uint8_t i = static_cast<uint8_t>(CameraControl::QUALITY);
       i < static_cast<uint8_t>(CameraControl::LIGHT); ++i)
  {
    const CameraControl control = static_cast<CameraControl>(i);
    if (control == CameraControl::ZOOM || control == CameraControl::SHARPNESS)
      continue;

    if (!setControl(control, _values[i]))
    {
      log_e("Не вдалося відновити параметр камери %u", static_cast<unsigned>(i));
      restored = false;
    }
  }

  if (!restored)
    log_e("Не всі параметри камери вдалося відновити");

  return changed;
}
