#include "UsbHostCore.h"

#ifndef CONFIG_IDF_TARGET_ESP32

#include <class/hid/hid.h>

#include "UsbHidReport.h"

namespace pixeler
{
  static constexpr uint8_t USB_CLASS_HID_VALUE = 0x03;
  static constexpr uint8_t HID_SUBCLASS_BOOT_VALUE = 0x01;
  static constexpr uint8_t HID_PROTOCOL_KEYBOARD_VALUE = 0x01;
  static constexpr uint8_t HID_PROTOCOL_MOUSE_VALUE = 0x02;
  static constexpr uint8_t HID_CLASS_REQUEST_SET_REPORT = 0x09;
  static constexpr uint8_t HID_SET_REPORT_REQUEST_TYPE = 0x21;
  static constexpr uint8_t USB_HID_REPORT_TYPE_OUTPUT = 0x02;
  static constexpr uint8_t HID_REPORT_ID_KEYBOARD = 0x01;
  static constexpr uint8_t HID_REPORT_ID_MOUSE = 0x02;
  static constexpr size_t BOOT_KEYBOARD_REPORT_SIZE = 8;
  static constexpr size_t BOOT_KEYBOARD_MAX_EVENTS = 12;
  void UsbHostCore::setKeyboardLayout(UsbKeyboardLayout layout)
  {
    _keyboard_layout = layout;
  }

  UsbKeyboardLayout UsbHostCore::getKeyboardLayout() const
  {
    return _keyboard_layout;
  }

  bool UsbHostCore::sendHidReport(uint8_t interface_number,
                                  uint8_t report_type,
                                  uint8_t report_id,
                                  const uint8_t* data,
                                  size_t length,
                                  uint8_t address)
  {
    if (!_client_handle || (!data && length > 0))
      return false;

    DeviceState* device = findDevice(address);
    if (!device || !device->handle)
      return false;

    usb_transfer_t* transfer = nullptr;
    esp_err_t err = usb_host_transfer_alloc(USB_SETUP_PACKET_SIZE + length, 0, &transfer);
    if (err != ESP_OK)
    {
      setLastError(err);
      return false;
    }

    usb_setup_packet_t* setup = reinterpret_cast<usb_setup_packet_t*>(transfer->data_buffer);
    setup->bmRequestType = HID_SET_REPORT_REQUEST_TYPE;
    setup->bRequest = HID_CLASS_REQUEST_SET_REPORT;
    setup->wValue = static_cast<uint16_t>((static_cast<uint16_t>(report_type) << 8) | report_id);
    setup->wIndex = interface_number;
    setup->wLength = static_cast<uint16_t>(length);
    if (length > 0)
      memcpy(transfer->data_buffer + USB_SETUP_PACKET_SIZE, data, length);

    transfer->device_handle = device->handle;
    transfer->bEndpointAddress = 0;
    transfer->callback = controlTransferCallback;
    transfer->context = this;
    transfer->num_bytes = USB_SETUP_PACKET_SIZE + length;

    err = usb_host_transfer_submit_control(_client_handle, transfer);
    if (err != ESP_OK)
    {
      setLastError(err);
      usb_host_transfer_free(transfer);
      return false;
    }

    return true;
  }

  bool UsbHostCore::setKeyboardLeds(bool num_lock, bool caps_lock, bool scroll_lock, uint8_t address)
  {
    DeviceState* device = findKeyboardDevice(address);
    if (!device)
      return false;

    device->keyboard_num_lock = num_lock;
    device->keyboard_caps_lock = caps_lock;
    device->keyboard_scroll_lock = scroll_lock;
    const uint8_t leds = buildKeyboardLedReport(num_lock, caps_lock, scroll_lock);
    return sendKeyboardLedReport(*device, leds);
  }

  bool UsbHostCore::sendKeyboardLedReport(DeviceState& device, uint8_t leds)
  {
    if (!device.has_keyboard_interface)
      return false;

    device.keyboard_led_pending = true;
    device.keyboard_led_last_sent = leds;
    const bool ok = sendHidReport(device.keyboard_interface_number, USB_HID_REPORT_TYPE_OUTPUT,
                                  0, &leds, 1, device.info.address);
    if (!ok)
      device.keyboard_led_pending = false;

    return ok;
  }

  void UsbHostCore::handleTransfer(usb_transfer_t* transfer)
  {
    EndpointState* endpoint = findEndpoint(transfer->device_handle, transfer->bEndpointAddress);
    if (!endpoint)
      return;

    DeviceState* device = findDeviceByHandle(endpoint->device_handle);

    if (transfer->status == USB_TRANSFER_STATUS_COMPLETED && transfer->actual_num_bytes > 0)
    {
      if (endpoint->interface_class == USB_CLASS_HID_VALUE)
      {
        if (endpoint->interface_sub_class == HID_SUBCLASS_BOOT_VALUE &&
            endpoint->interface_protocol == HID_PROTOCOL_KEYBOARD_VALUE)
        {
          handleKeyboard(*endpoint, transfer->data_buffer, transfer->actual_num_bytes,
                         transfer->data_buffer, transfer->actual_num_bytes);
        }
        else if (endpoint->interface_sub_class == HID_SUBCLASS_BOOT_VALUE &&
                 endpoint->interface_protocol == HID_PROTOCOL_MOUSE_VALUE)
        {
          handleMouse(*endpoint, transfer->data_buffer, transfer->actual_num_bytes);
        }
        else if (transfer->actual_num_bytes >= 5 && transfer->data_buffer[0] == HID_REPORT_ID_MOUSE)
        {
          handleMouse(*endpoint, transfer->data_buffer, transfer->actual_num_bytes);
        }
        else if (transfer->actual_num_bytes >= 9 && transfer->data_buffer[0] == HID_REPORT_ID_KEYBOARD)
        {
          handleKeyboard(*endpoint, transfer->data_buffer + 1, transfer->actual_num_bytes - 1,
                         transfer->data_buffer, transfer->actual_num_bytes);
        }
      }
    }

    if (transfer->status == USB_TRANSFER_STATUS_NO_DEVICE ||
        transfer->status == USB_TRANSFER_STATUS_CANCELED)
      return;

    if (_running && endpoint->device_handle)
    {
      const bool is_kb_ep = device && device->has_keyboard_interface &&
          endpoint->interface_number == device->keyboard_interface_number;
      if (is_kb_ep && device->keyboard_led_dirty)
      {
        endpoint->resubmit_after_led = true;
      }
      else
      {
        const esp_err_t err = usb_host_transfer_submit(transfer);
        if (err != ESP_OK && err != ESP_ERR_INVALID_STATE && err != ESP_ERR_NOT_FINISHED)
          setLastError(err);
      }
    }
  }

  void UsbHostCore::handleKeyboard(EndpointState& endpoint,
                                   const uint8_t* data,
                                   size_t length,
                                   const uint8_t* raw_data,
                                   size_t raw_length)
  {
    if (length < BOOT_KEYBOARD_REPORT_SIZE || !isBootKeyboardReportValid(data, length))
      return;

    DeviceState* device = findDeviceByHandle(endpoint.device_handle);

    UsbKeyboardReport previous_report;
    UsbKeyboardReport current_report;
    memcpy(previous_report.data, endpoint.last_keyboard_report, BOOT_KEYBOARD_REPORT_SIZE);
    memcpy(current_report.data, data, BOOT_KEYBOARD_REPORT_SIZE);

    if (device)
    {
      const uint8_t* keys = current_report.data + 2;
      const uint8_t* last_keys = previous_report.data + 2;
      bool led_changed = false;
      for (int i = 0; i < 6; ++i)
      {
        const uint8_t key = keys[i];
        if (key == 0)
          continue;

        bool existed = false;
        for (int j = 0; j < 6; ++j)
        {
          if (last_keys[j] == key)
          {
            existed = true;
            break;
          }
        }

        if (!existed)
        {
          if (key == HID_KEY_NUM_LOCK)
          {
            device->keyboard_num_lock = !device->keyboard_num_lock;
            led_changed = true;
          }
          else if (key == HID_KEY_CAPS_LOCK)
          {
            device->keyboard_caps_lock = !device->keyboard_caps_lock;
            led_changed = true;
          }
          else if (key == HID_KEY_SCROLL_LOCK)
          {
            device->keyboard_scroll_lock = !device->keyboard_scroll_lock;
            led_changed = true;
          }
        }
      }

      if (led_changed)
      {
        device->keyboard_led_dirty = true;
        device->keyboard_led_dirty_ms = millis();
      }
    }

    const bool caps_lock = device ? device->keyboard_caps_lock : false;
    const bool num_lock = device ? device->keyboard_num_lock : false;
    const bool scroll_lock = device ? device->keyboard_scroll_lock : false;

    UsbKeyboardEvent events[BOOT_KEYBOARD_MAX_EVENTS];
    const size_t event_count = buildKeyboardEvents(
        endpoint.interface_number, previous_report, current_report, _keyboard_layout,
        caps_lock, num_lock, events, BOOT_KEYBOARD_MAX_EVENTS);

    endpoint.keyboard_report_ready = true;

    for (size_t i = 0; i < event_count; ++i)
    {
      events[i].address = endpoint.device_address;
      if (device)
      {
        events[i].vid = device->info.vid;
        events[i].pid = device->info.pid;
        events[i].manufacturer = device->info.manufacturer;
        events[i].product = device->info.product;
        events[i].serial = device->info.serial;
      }
      events[i].num_lock = num_lock;
      events[i].caps_lock = caps_lock;
      events[i].scroll_lock = scroll_lock;
      events[i].raw_data = raw_data;
      events[i].raw_length = raw_length;
      events[i].report_data = data;
      events[i].report_length = length;
      if (_keyboard_cb)
        _keyboard_cb(events[i], _keyboard_arg);
    }

    memcpy(endpoint.last_keyboard_report, data, BOOT_KEYBOARD_REPORT_SIZE);
  }

  void UsbHostCore::handleMouse(EndpointState& endpoint, const uint8_t* data, size_t length)
  {
    if (!_mouse_cb)
      return;

    const uint8_t* raw_data = data;
    const size_t raw_length = length;

    if (endpoint.interface_protocol != HID_PROTOCOL_MOUSE_VALUE && length >= 5 &&
        data[0] == HID_REPORT_ID_MOUSE)
    {
      data += 1;
      length -= 1;
    }

    UsbMouseEvent event;
    if (!parseBootMouseReport(endpoint.interface_number, data, length, endpoint.last_mouse_buttons, event))
      return;

    event.address = endpoint.device_address;
    DeviceState* device = findDeviceByHandle(endpoint.device_handle);
    if (device)
    {
      event.vid = device->info.vid;
      event.pid = device->info.pid;
      event.manufacturer = device->info.manufacturer;
      event.product = device->info.product;
      event.serial = device->info.serial;
    }
    event.raw_data = raw_data;
    event.raw_length = raw_length;
    event.report_data = data;
    event.report_length = length;

    _mouse_cb(event, _mouse_arg);
    endpoint.last_mouse_buttons = event.buttons;
  }

  UsbHostCore::DeviceState* UsbHostCore::findKeyboardDevice(uint8_t address)
  {
    return const_cast<DeviceState*>(static_cast<const UsbHostCore*>(this)->findKeyboardDevice(address));
  }

  const UsbHostCore::DeviceState* UsbHostCore::findKeyboardDevice(uint8_t address) const
  {
    for (const DeviceState& device : _devices)
    {
      if (!device.in_use || !device.handle || !device.has_keyboard_interface)
        continue;
      if (address == ANY_ADDRESS || device.info.address == address)
        return &device;
    }
    return nullptr;
  }
}  // namespace pixeler

#endif  // #ifndef CONFIG_IDF_TARGET_ESP32
