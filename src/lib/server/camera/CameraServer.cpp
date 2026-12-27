#include "CameraServer.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include <utility>

#include "CameraServerPage.h"

struct CameraResolution
{
  uint16_t width;
  uint16_t height;
};

static constexpr CameraResolution RESOLUTIONS[] = {
    {96, 96},
    {160, 120},
    {176, 144},
    {240, 176},
    {240, 240},
    {320, 240},
    {400, 296},
    {480, 320},
    {640, 480},
    {800, 600},
    {1024, 768},
    {1280, 720},
    {1280, 1024},
    {1600, 1200},
    {1920, 1080},
    {720, 1280},
    {864, 1536},
    {2048, 1536},
    {2560, 1440},
    {2560, 1600},
    {1080, 1920},
    {2560, 1920}};

static constexpr const char* CONTROL_NAMES[] = {
    "resolution", "quality", "zoom", "brightness", "contrast", "saturation", "sharpness",
    "special_effect", "white_balance", "awb_gain", "wb_mode", "exposure", "aec2", "ae_level",
    "aec_value", "gain", "agc_gain", "gain_ceiling", "bpc", "wpc", "raw_gma", "lenc",
    "h_mirror", "v_flip", "dcw", "colorbar", "light", "ir_light", "pan", "tilt"};

namespace pixeler
{
  CameraServer::CameraServer(uint16_t port, const char* name)
      : _server(port), _NAME(name && *name ? name : "Камера"), _content_type("image/jpeg")
  {
    _server.on("/", HTTP_GET, [this]()
               { sendPage(); });
    _server.on("/api/name", HTTP_GET, [this]()
               {
                 _server.sendHeader("Cache-Control", "no-store");
                 _server.send(200, "text/plain; charset=utf-8", _NAME);
               });
    _server.on("/api/state", HTTP_GET, [this]()
               { sendState(); });
    _server.on("/api/control", HTTP_POST, [this]()
               { sendControl(); });
    _server.on("/api/frame", HTTP_GET, [this]()
               { sendFrame(); });
  }

  bool CameraServer::onControl(CameraControl control, ControlCallback callback, int32_t initial_value)
  {
    const uint8_t index = static_cast<uint8_t>(control);
    if (index >= static_cast<uint8_t>(CameraControl::COUNT) || control == CameraControl::RESOLUTION)
      return false;

    _controls[index] = std::move(callback);
    _values[index] = initial_value;
    return true;
  }

  bool CameraServer::onResolution(ResolutionCallback callback, uint16_t width, uint16_t height)
  {
    for (uint32_t i = 0; i < sizeof(RESOLUTIONS) / sizeof(RESOLUTIONS[0]); ++i)
    {
      if (RESOLUTIONS[i].width != width || RESOLUTIONS[i].height != height)
        continue;

      _resolution_callback = std::move(callback);
      _values[static_cast<uint8_t>(CameraControl::RESOLUTION)] = static_cast<int32_t>(i);
      return true;
    }

    return false;
  }

  bool CameraServer::onFrame(FrameCallback acquire, ReleaseCallback release, const char* content_type)
  {
    if (!acquire || !release || !content_type || !*content_type || strchr(content_type, '\r') || strchr(content_type, '\n'))
      return false;

    _acquire = std::move(acquire);
    _release = std::move(release);
    _content_type = content_type;
    return true;
  }

  void CameraServer::begin()
  {
    _server.begin();
  }

  void CameraServer::handleClient()
  {
    _server.handleClient();
  }

  void CameraServer::stop()
  {
    _server.stop();
  }

  void CameraServer::sendPage()
  {
    _server.sendHeader("Cache-Control", "no-store");
    _server.setContentLength(sizeof(CAMERA_SERVER_PAGE) - 1u);
    _server.send(200, "text/html; charset=utf-8", "");
    const size_t length = sizeof(CAMERA_SERVER_PAGE) - 1u;
    const size_t written = _server.client().write(reinterpret_cast<const uint8_t*>(CAMERA_SERVER_PAGE), length);
    if (written != length)
      log_e("Не вдалося надіслати сторінку камери: %u із %u байтів", static_cast<unsigned>(written), static_cast<unsigned>(length));
  }

  void CameraServer::sendState()
  {
    String json = "{";
    for (uint8_t i = 0; i < static_cast<uint8_t>(CameraControl::COUNT); ++i)
    {
      if (i)
        json += ',';

      json += '"';
      json += CONTROL_NAMES[i];
      json += "\":{\"available\":";
      const bool available = i == static_cast<uint8_t>(CameraControl::RESOLUTION) ? static_cast<bool>(_resolution_callback) : static_cast<bool>(_controls[i]);
      json += available ? "true" : "false";
      json += ",\"value\":";
      json += String(_values[i]);
      json += '}';
    }
    json += ",\"resolutions\":[";
    for (uint32_t i = 0; i < sizeof(RESOLUTIONS) / sizeof(RESOLUTIONS[0]); ++i)
    {
      if (i)
        json += ',';

      json += '[';
      json += String(RESOLUTIONS[i].width);
      json += ',';
      json += String(RESOLUTIONS[i].height);
      json += ']';
    }
    json += "]}";
    _server.sendHeader("Cache-Control", "no-store");
    _server.send(200, "application/json", json);
  }

  void CameraServer::sendControl()
  {
    if (!_server.hasArg("name") || !_server.hasArg("value"))
    {
      _server.send(400, "text/plain", "Invalid request");
      return;
    }

    const String name = _server.arg("name");
    const String value_text = _server.arg("value");
    char* end = nullptr;
    errno = 0;
    const long value = strtol(value_text.c_str(), &end, 10);
    if (value_text.isEmpty() || end == value_text.c_str() || *end != '\0' || errno == ERANGE || value < INT32_MIN || value > INT32_MAX)
    {
      _server.send(400, "text/plain", "Invalid value");
      return;
    }

    for (uint8_t i = 0; i < static_cast<uint8_t>(CameraControl::COUNT); ++i)
    {
      if (name != CONTROL_NAMES[i])
        continue;

      const bool is_resolution = i == static_cast<uint8_t>(CameraControl::RESOLUTION);
      if (is_resolution && (value < 0 || static_cast<uint32_t>(value) >= sizeof(RESOLUTIONS) / sizeof(RESOLUTIONS[0])))
      {
        _server.send(400, "text/plain", "Invalid resolution");
        return;
      }

      const bool available = is_resolution ? static_cast<bool>(_resolution_callback) : static_cast<bool>(_controls[i]);
      if (!available)
      {
        log_e("Camera control '%s': no subscriber", CONTROL_NAMES[i]);
        _server.send(501, "text/plain", "Operation unavailable");
        return;
      }

      const bool success = is_resolution ? _resolution_callback(RESOLUTIONS[value].width, RESOLUTIONS[value].height) : _controls[i](static_cast<int32_t>(value));
      if (!success)
      {
        log_e("Camera control '%s': callback returned false", CONTROL_NAMES[i]);
        _server.send(500, "text/plain", "Operation failed");
        return;
      }

      _values[i] = static_cast<int32_t>(value);
      _server.send(200, "text/plain", "OK");
      return;
    }

    _server.send(404, "text/plain", "Unknown control");
  }

  void CameraServer::sendFrame()
  {
    CameraFrame frame{};
    if (!_acquire || !_acquire(frame))
    {
      _server.sendHeader("Cache-Control", "no-store");
      _server.send(503, "text/plain", "No image");
      return;
    }

    if (!frame.data || !frame.length)
    {
      _release(frame);
      log_e("Camera frame is empty");
      _server.send(503, "text/plain", "No image");
      return;
    }

    _server.sendHeader("Cache-Control", "no-store");
    _server.setContentLength(frame.length);
    _server.send(200, _content_type, "");
    const size_t written = _server.client().write(frame.data, frame.length);
    if (written != frame.length)
      log_e("Camera frame write failed: %u of %u bytes", static_cast<unsigned>(written), static_cast<unsigned>(frame.length));

    _release(frame);
  }
}  // namespace pixeler
