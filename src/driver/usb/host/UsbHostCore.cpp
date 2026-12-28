#include "UsbHostCore.h"

#ifndef CONFIG_IDF_TARGET_ESP32

#include <esp_log.h>

#include "UsbHidReport.h"

#if __has_include(<rom/usb/usb_common.h>)
#include <rom/usb/usb_common.h>
#else
static constexpr uint8_t USB_INTERFACE_DESC = 0x04;
static constexpr uint8_t USB_ENDPOINT_DESC = 0x05;
#endif

namespace pixeler
{
  static constexpr uint8_t USB_CLASS_HID_VALUE = 0x03;
  static constexpr uint8_t USB_CLASS_MASS_STORAGE_VALUE = 0x08;
  static constexpr uint8_t USB_CLASS_HUB_VALUE = 0x09;
  static constexpr uint8_t HID_SUBCLASS_BOOT_VALUE = 0x01;
  static constexpr uint8_t HID_PROTOCOL_KEYBOARD_VALUE = 0x01;
  static constexpr uint8_t USB_MSC_SUBCLASS_SCSI = 0x06;
  static constexpr uint8_t USB_MSC_PROTOCOL_BULK_ONLY = 0x50;
  static constexpr uint8_t USB_REQUEST_SET_INTERFACE = 0x0B;
  static constexpr uint8_t USB_STANDARD_INTERFACE_REQUEST_TYPE = 0x01;
  static constexpr uint8_t HID_SET_REPORT_REQUEST_TYPE = 0x21;
  static constexpr uint8_t HID_CLASS_REQUEST_SET_REPORT = 0x09;
  static constexpr uint8_t USB_HID_REPORT_TYPE_OUTPUT = 0x02;
  static unsigned hostPeripheralMap(UsbHostPort port)
  {
#if defined(CONFIG_IDF_TARGET_ESP32P4)
    switch (port)
    {
      case USB_HOST_PORT_HIGH_SPEED:
        return BIT0;
      case USB_HOST_PORT_FULL_SPEED:
        return BIT1;
      case USB_HOST_PORT_DEFAULT:
      default:
        return 0;
    }
#else
    (void)port;
    return 0;
#endif
  }

  static bool configHasInterfaceClass(const usb_config_desc_t* config_desc, uint8_t interface_class)
  {
    if (!config_desc)
      return false;

    const uint8_t* p = reinterpret_cast<const uint8_t*>(config_desc);
    for (int i = 0; i < config_desc->wTotalLength;)
    {
      const uint8_t length = p[i];
      if (length < 2 || i + length > config_desc->wTotalLength)
        return false;

      if (p[i + 1] == USB_INTERFACE_DESC && length >= sizeof(usb_intf_desc_t))
      {
        const usb_intf_desc_t* intf = reinterpret_cast<const usb_intf_desc_t*>(&p[i]);
        if (intf->bInterfaceClass == interface_class)
          return true;
      }
      i += length;
    }

    return false;
  }

  static const char* speedName(usb_speed_t speed)
  {
    switch (speed)
    {
      case USB_SPEED_LOW:
        return "low";
      case USB_SPEED_FULL:
        return "full";
      case USB_SPEED_HIGH:
        return "high";
      default:
        return "unknown";
    }
  }

  void printUsbDeviceInfo(const UsbDeviceInfo& device, Print& out)
  {
    out.printf("USB dev addr=%u vid=0x%04x pid=0x%04x speed=%s class=0x%02x product=%s\n",
               device.address, device.vid, device.pid, speedName(device.speed),
               device.device_class, device.product);
  }

#if CONFIG_USB_HOST_ENABLE_ENUM_FILTER_CALLBACK
  static bool usbEnumFilterCb(const usb_device_desc_t* dev_desc, uint8_t* config_value)
  {
    (void)dev_desc;
    *config_value = 1;
    return true;
  }
#endif

  UsbHostCore::UsbHostCore() : _msc_mutex{xSemaphoreCreateMutex()}
  {
  }

  UsbHostCore::~UsbHostCore()
  {
    end();
    if (_msc_mutex)
    {
      vSemaphoreDelete(_msc_mutex);
      _msc_mutex = nullptr;
    }
  }

  bool UsbHostCore::begin(const UsbHostConfig& config)
  {
    if (_running)
      return true;

    _config = config;
    _running = true;
    _ready = false;
    _last_error = ESP_OK;
    _next_hub_index = 1;

    BaseType_t created;
    if (_config.task_core == tskNO_AFFINITY)
    {
      created = xTaskCreate(taskEntry, "UsbHostCore", _config.task_stack_size, this,
                            _config.task_priority, &_task_handle);
    }
    else
    {
      created = xTaskCreatePinnedToCore(taskEntry, "UsbHostCore", _config.task_stack_size, this,
                                        _config.task_priority, &_task_handle, _config.task_core);
    }

    if (created != pdPASS)
    {
      _running = false;
      setLastError(ESP_ERR_NO_MEM);
      return false;
    }

    const uint32_t start = millis();
    while (_running && !_ready && millis() - start < 1000)
      delay(1);

    return _ready;
  }

  void UsbHostCore::end()
  {
    if (!_running && !_task_handle && !_client_task_handle)
      return;

    _running = false;

    const uint32_t deadline = millis() + 2000;
    while ((_task_handle || _client_task_handle) && millis() < deadline)
      delay(5);

    if (_client_task_handle)
    {
      vTaskDelete(_client_task_handle);
      _client_task_handle = nullptr;
    }
    if (_task_handle)
    {
      vTaskDelete(_task_handle);
      _task_handle = nullptr;
    }
    _ready = false;
  }

  bool UsbHostCore::isReady() const
  {
    return _ready;
  }

  void UsbHostCore::onDeviceConnected(DeviceCallback callback, void* arg)
  {
    _device_connected_cb = callback;
    _device_connected_arg = arg;
  }

  void UsbHostCore::onDeviceDisconnected(DeviceCallback callback, void* arg)
  {
    _device_disconnected_cb = callback;
    _device_disconnected_arg = arg;
  }

  void UsbHostCore::onKeyboard(KeyboardCallback callback, void* arg)
  {
    _keyboard_cb = callback;
    _keyboard_arg = arg;
  }

  void UsbHostCore::onMouse(MouseCallback callback, void* arg)
  {
    _mouse_cb = callback;
    _mouse_arg = arg;
  }

  void UsbHostCore::onMscUnmounted(MscStateCallback callback, void* arg)
  {
    _msc_unmounted_cb = callback;
    _msc_unmounted_arg = arg;
  }

  esp_err_t UsbHostCore::lastError() const
  {
    return _last_error;
  }

  const char* UsbHostCore::lastErrorName() const
  {
    return esp_err_to_name(_last_error);
  }

  void UsbHostCore::setLastError(esp_err_t err)
  {
    _last_error = err;
  }

  String UsbHostCore::usbString(const usb_str_desc_t* str_desc)
  {
    if (!str_desc || str_desc->bLength <= 2)
      return String();

    String out;
    const size_t chars = (str_desc->bLength - 2) / 2;
    for (size_t i = 0; i < chars; ++i)
    {
      const uint16_t ch = str_desc->wData[i];
      if (ch == 0)
        break;
      out += (ch < 128) ? static_cast<char>(ch) : '?';
    }
    return out;
  }

  void UsbHostCore::taskEntry(void* arg)
  {
    static_cast<UsbHostCore*>(arg)->taskLoop();
  }

  void UsbHostCore::clientTaskEntry(void* arg)
  {
    static_cast<UsbHostCore*>(arg)->clientTaskLoop();
  }

  void UsbHostCore::taskLoop()
  {
    usb_host_config_t host_config{};
    host_config.skip_phy_setup = false;
    host_config.intr_flags = ESP_INTR_FLAG_LOWMED;
    host_config.peripheral_map = hostPeripheralMap(_config.port);

#if CONFIG_USB_HOST_ENABLE_ENUM_FILTER_CALLBACK
    host_config.enum_filter_cb = usbEnumFilterCb;
#endif

    esp_err_t err = usb_host_install(&host_config);
    if (err != ESP_OK)
    {
      log_e("usb_host_install() failed: %s", esp_err_to_name(err));
      setLastError(err);
      _running = false;
      _task_handle = nullptr;
      vTaskDelete(nullptr);
      return;
    }

    usb_host_client_config_t client_config{};
    client_config.is_synchronous = false;
    client_config.max_num_event_msg = 10;
    client_config.async.client_event_callback = clientEventCallback;
    client_config.async.callback_arg = this;

    err = usb_host_client_register(&client_config, &_client_handle);
    if (err != ESP_OK)
    {
      log_e("usb_host_client_register() failed: %s", esp_err_to_name(err));
      setLastError(err);
      usb_host_uninstall();
      _running = false;
      _task_handle = nullptr;
      vTaskDelete(nullptr);
      return;
    }

    BaseType_t created;
    if (_config.task_core == tskNO_AFFINITY)
    {
      created = xTaskCreate(clientTaskEntry, "UsbHostClient", _config.task_stack_size, this,
                            _config.task_priority, &_client_task_handle);
    }
    else
    {
      created = xTaskCreatePinnedToCore(clientTaskEntry, "UsbHostClient", _config.task_stack_size,
                                        this, _config.task_priority, &_client_task_handle,
                                        _config.task_core);
    }

    if (created != pdPASS)
    {
      setLastError(ESP_ERR_NO_MEM);
      _running = false;
    }

    _ready = _running;

    while (_running)
    {
      uint32_t event_flags = 0;
      err = usb_host_lib_handle_events(pdMS_TO_TICKS(50), &event_flags);
      if (err != ESP_OK && err != ESP_ERR_TIMEOUT)
        setLastError(err);
    }

    for (int i = 0; i < 40 && _client_task_handle; ++i)
      delay(5);
    if (_client_task_handle)
    {
      vTaskDelete(_client_task_handle);
      _client_task_handle = nullptr;
    }

    for (EndpointState& ep : _endpoints)
    {
      if (ep.in_use && ep.device_handle)
      {
        usb_host_endpoint_halt(ep.device_handle, ep.address);
        usb_host_endpoint_flush(ep.device_handle, ep.address);
        usb_host_endpoint_clear(ep.device_handle, ep.address);
      }
    }

    if (_client_handle)
    {
      for (int i = 0; i < 10; ++i)
      {
        if (usb_host_client_handle_events(_client_handle, pdMS_TO_TICKS(10)) == ESP_ERR_TIMEOUT)
          break;
      }
    }

    releaseAllEndpoints(false);
    for (DeviceState& device : _devices)
    {
      if (!device.in_use)
        continue;
      if (device.has_msc_interface)
        mscUnmountAddress(device.info.address);
      releaseInterfaces(device);
      if (device.handle)
        usb_host_device_close(_client_handle, device.handle);
      device = DeviceState();
    }

    if (_client_handle)
    {
      err = usb_host_client_deregister(_client_handle);
      if (err != ESP_OK)
        log_w("usb_host_client_deregister() failed: %s", esp_err_to_name(err));
      _client_handle = nullptr;
    }

    usb_host_lib_set_root_port_power(false);
    usb_host_device_free_all();

    // Прокачуємо події бібліотеки до повного звільнення клієнтів/пристроїв,
    // інакше usb_host_uninstall() поверне ESP_ERR_INVALID_STATE і залишить USB PHY заблокованим
    const uint32_t uninstall_deadline = millis() + 1000;
    do
    {
      uint32_t event_flags = 0;
      usb_host_lib_handle_events(pdMS_TO_TICKS(20), &event_flags);
      if (event_flags & USB_HOST_LIB_EVENT_FLAGS_NO_CLIENTS)
        usb_host_device_free_all();

      err = usb_host_uninstall();
    } while (err == ESP_ERR_INVALID_STATE && millis() < uninstall_deadline);

    if (err != ESP_OK)
    {
      log_e("usb_host_uninstall() failed: %s", esp_err_to_name(err));
      setLastError(err);
    }
    else
    {
      log_i("USB Host зупинено, USB PHY повернуто");
    }

    _ready = false;
    _task_handle = nullptr;
    vTaskDelete(nullptr);
  }

  void UsbHostCore::clientTaskLoop()
  {
    while (_running)
    {
      const esp_err_t err = usb_host_client_handle_events(_client_handle, pdMS_TO_TICKS(5));
      if (err != ESP_OK && err != ESP_ERR_TIMEOUT)
        setLastError(err);

      const uint32_t now = millis();
      if (now - _last_scan_ms >= 250)
      {
        _last_scan_ms = now;
        scanHostDevices();
      }

      for (DeviceState& device : _devices)
      {
        if (!device.in_use || !device.has_keyboard_interface)
          continue;

        if (device.keyboard_led_dirty && !device.keyboard_led_pending &&
            (now - device.keyboard_led_dirty_ms) >= 15)
        {
          const uint8_t leds = buildKeyboardLedReport(
              device.keyboard_num_lock, device.keyboard_caps_lock, device.keyboard_scroll_lock);
          device.keyboard_led_dirty = false;
          if (!sendKeyboardLedReport(device, leds))
            device.keyboard_led_pending = false;

          for (EndpointState& ep : _endpoints)
          {
            if (ep.in_use && ep.device_handle == device.handle && ep.resubmit_after_led)
            {
              ep.resubmit_after_led = false;
              ep.transfer_submitted = false;
              submitInputTransfer(ep);
            }
          }
        }
      }
    }

    _client_task_handle = nullptr;
    vTaskDelete(nullptr);
  }

  void UsbHostCore::clientEventCallback(const usb_host_client_event_msg_t* event_msg, void* arg)
  {
    static_cast<UsbHostCore*>(arg)->handleClientEvent(event_msg);
  }

  void UsbHostCore::handleClientEvent(const usb_host_client_event_msg_t* event_msg)
  {
    switch (event_msg->event)
    {
      case USB_HOST_CLIENT_EVENT_NEW_DEV:
        handleNewDevice(event_msg->new_dev.address);
        break;
      case USB_HOST_CLIENT_EVENT_DEV_GONE:
        handleDeviceGone(event_msg->dev_gone.dev_hdl);
        break;
      default:
        break;
    }
  }

  void UsbHostCore::handleNewDevice(uint8_t address)
  {
    DeviceState* device = allocateDevice();
    if (!device)
    {
      setLastError(ESP_ERR_NO_MEM);
      return;
    }
    device->in_use = true;
    device->info.address = address;

    esp_err_t err = usb_host_device_open(_client_handle, address, &device->handle);
    if (err != ESP_OK)
    {
      setLastError(err);
      *device = DeviceState();
      return;
    }

    const usb_device_desc_t* dev_desc = nullptr;
    if (usb_host_get_device_descriptor(device->handle, &dev_desc) == ESP_OK && dev_desc)
    {
      device->info.vid = dev_desc->idVendor;
      device->info.pid = dev_desc->idProduct;
      device->info.usb_version = dev_desc->bcdUSB;
      device->info.device_version = dev_desc->bcdDevice;
      device->info.device_class = dev_desc->bDeviceClass;
      device->info.device_sub_class = dev_desc->bDeviceSubClass;
      device->info.device_protocol = dev_desc->bDeviceProtocol;
      device->info.max_packet_size0 = dev_desc->bMaxPacketSize0;
    }

    usb_device_info_t dev_info{};
    if (usb_host_device_info(device->handle, &dev_info) == ESP_OK)
    {
      device->manufacturer = usbString(dev_info.str_desc_manufacturer);
      device->product = usbString(dev_info.str_desc_product);
      device->serial = usbString(dev_info.str_desc_serial_num);
      device->info.manufacturer = device->manufacturer.c_str();
      device->info.product = device->product.c_str();
      device->info.serial = device->serial.c_str();
      device->info.address = dev_info.dev_addr;
      device->info.speed = dev_info.speed;
      device->info.max_packet_size0 = dev_info.bMaxPacketSize0;
      device->info.configuration_value = dev_info.bConfigurationValue;

      const uint8_t upstream_port = dev_info.parent.port_num;
      if (dev_info.parent.dev_hdl)
      {
        DeviceState* parent = findDeviceByHandle(dev_info.parent.dev_hdl);
        device->info.parent_address = parent ? parent->info.address : 0;
        device->info.port_id = (parent && parent->hub_index && upstream_port > 0 && upstream_port <= 0x0F) ? static_cast<uint8_t>((parent->hub_index << 4) | upstream_port) : upstream_port;
      }
      else
      {
        device->info.port_id = upstream_port ? upstream_port : 0x01;
      }
    }

    const usb_config_desc_t* config_desc = nullptr;
    err = usb_host_get_active_config_descriptor(device->handle, &config_desc);
    if (err != ESP_OK || !config_desc)
    {
      setLastError(err);
      usb_host_device_close(_client_handle, device->handle);
      *device = DeviceState();
      return;
    }

    device->info.configuration_value = config_desc->bConfigurationValue;
    device->info.configuration_attributes = config_desc->bmAttributes;
    device->info.configuration_max_power = config_desc->bMaxPower;
    device->info.configuration_interface_count = config_desc->bNumInterfaces;
    device->info.configuration_total_length = config_desc->wTotalLength;

    const bool is_hub = dev_desc &&
        (dev_desc->bDeviceClass == USB_CLASS_HUB_VALUE || configHasInterfaceClass(config_desc, USB_CLASS_HUB_VALUE));
    device->is_hub = is_hub;
    if (is_hub && _next_hub_index <= 0x0F)
      device->hub_index = _next_hub_index++;

    parseConfigDescriptor(*device, config_desc);

    const bool has_hid = configHasInterfaceClass(config_desc, USB_CLASS_HID_VALUE);
    const bool has_msc = device->has_msc_interface && device->has_msc_in_ep && device->has_msc_out_ep;
    device->info.supported = is_hub || has_hid || has_msc;
    device->info.is_hub = is_hub;

    if (_device_connected_cb)
      _device_connected_cb(device->info, _device_connected_arg);

    if (device->has_keyboard_interface)
    {
      const uint8_t leds = buildKeyboardLedReport(
          device->keyboard_num_lock, device->keyboard_caps_lock, device->keyboard_scroll_lock);
      sendKeyboardLedReport(*device, leds);
    }
  }

  void UsbHostCore::handleDeviceGone(usb_device_handle_t gone_handle)
  {
    DeviceState* device = findDeviceByHandle(gone_handle);
    if (!device)
    {
      if (gone_handle)
        usb_host_device_close(_client_handle, gone_handle);
      return;
    }

    const UsbDeviceInfo info = device->info;
    if (device->has_msc_interface)
      mscUnmountAddress(device->info.address);
    releaseEndpoints(*device, false);
    releaseInterfaces(*device);
    if (device->handle)
      usb_host_device_close(_client_handle, device->handle);

    if (_device_disconnected_cb)
      _device_disconnected_cb(info, _device_disconnected_arg);
    *device = DeviceState();
  }

  void UsbHostCore::refreshDeviceTopology(DeviceState& device)
  {
    if (!device.in_use || !device.handle)
      return;

    usb_device_info_t dev_info{};
    if (usb_host_device_info(device.handle, &dev_info) != ESP_OK)
      return;

    const uint8_t upstream_port = dev_info.parent.port_num;
    device.info.address = dev_info.dev_addr;
    device.info.speed = dev_info.speed;
    device.info.max_packet_size0 = dev_info.bMaxPacketSize0;
    device.info.configuration_value = dev_info.bConfigurationValue;

    if (dev_info.parent.dev_hdl)
    {
      DeviceState* parent = findDeviceByHandle(dev_info.parent.dev_hdl);
      device.info.parent_address = parent ? parent->info.address : 0;
      device.info.port_id = (parent && parent->hub_index && upstream_port > 0 && upstream_port <= 0x0F) ? static_cast<uint8_t>((parent->hub_index << 4) | upstream_port) : upstream_port;
    }
    else
    {
      device.info.parent_address = 0;
      device.info.port_id = upstream_port ? upstream_port : 0x01;
    }
  }

  void UsbHostCore::scanHostDevices()
  {
    if (!_running || !_client_handle)
      return;

    uint8_t addresses[MAX_DEVICES * 2]{};
    int address_count = 0;
    if (usb_host_device_addr_list_fill(static_cast<int>(sizeof(addresses)), addresses, &address_count) != ESP_OK)
      return;

    for (int i = 0; i < address_count; ++i)
    {
      const uint8_t address = addresses[i];
      if (address == 0 || findDevice(address))
        continue;

      usb_device_handle_t handle = nullptr;
      if (usb_host_device_open(_client_handle, address, &handle) != ESP_OK)
        continue;

      const usb_device_desc_t* dev_desc = nullptr;
      const usb_config_desc_t* config_desc = nullptr;
      const bool has_dev_desc = usb_host_get_device_descriptor(handle, &dev_desc) == ESP_OK && dev_desc;
      const bool has_cfg_desc = usb_host_get_active_config_descriptor(handle, &config_desc) == ESP_OK && config_desc;
      const bool is_hub = has_dev_desc && has_cfg_desc &&
          (dev_desc->bDeviceClass == USB_CLASS_HUB_VALUE || configHasInterfaceClass(config_desc, USB_CLASS_HUB_VALUE));
      if (!is_hub)
      {
        usb_host_device_close(_client_handle, handle);
        continue;
      }

      DeviceState* device = allocateDevice();
      if (!device)
      {
        usb_host_device_close(_client_handle, handle);
        return;
      }

      device->in_use = true;
      device->handle = handle;
      device->info.address = address;

      usb_device_info_t dev_info{};
      if (usb_host_device_info(device->handle, &dev_info) == ESP_OK)
      {
        device->manufacturer = usbString(dev_info.str_desc_manufacturer);
        device->product = usbString(dev_info.str_desc_product);
        device->serial = usbString(dev_info.str_desc_serial_num);
        device->info.manufacturer = device->manufacturer.c_str();
        device->info.product = device->product.c_str();
        device->info.serial = device->serial.c_str();
      }

      device->info.vid = dev_desc->idVendor;
      device->info.pid = dev_desc->idProduct;
      device->info.usb_version = dev_desc->bcdUSB;
      device->info.device_version = dev_desc->bcdDevice;
      device->info.device_class = dev_desc->bDeviceClass;
      device->info.device_sub_class = dev_desc->bDeviceSubClass;
      device->info.device_protocol = dev_desc->bDeviceProtocol;
      device->info.max_packet_size0 = dev_desc->bMaxPacketSize0;
      device->info.configuration_value = config_desc->bConfigurationValue;
      device->info.configuration_attributes = config_desc->bmAttributes;
      device->info.configuration_max_power = config_desc->bMaxPower;
      device->info.configuration_interface_count = config_desc->bNumInterfaces;
      device->info.configuration_total_length = config_desc->wTotalLength;
      device->is_hub = true;
      device->info.is_hub = true;
      device->info.supported = true;
      if (_next_hub_index <= 0x0F)
        device->hub_index = _next_hub_index++;

      parseConfigDescriptor(*device, config_desc);
      refreshDeviceTopology(*device);

      if (_device_connected_cb)
        _device_connected_cb(device->info, _device_connected_arg);
    }

    for (DeviceState& device : _devices)
      refreshDeviceTopology(device);
  }

  void UsbHostCore::parseConfigDescriptor(DeviceState& device, const usb_config_desc_t* config_desc)
  {
    const uint8_t* p = reinterpret_cast<const uint8_t*>(config_desc);
    for (int i = 0; i < config_desc->wTotalLength;)
    {
      const uint8_t length = p[i];
      if (length < 2 || i + length > config_desc->wTotalLength)
        return;

      _current_device = &device;
      handleDescriptor(p[i + 1], &p[i]);
      i += length;
    }
    _current_device = nullptr;
  }

  void UsbHostCore::handleDescriptor(uint8_t descriptor_type, const uint8_t* data)
  {
    DeviceState* device = _current_device;
    if (!device)
      return;

    switch (descriptor_type)
    {
      case USB_INTERFACE_DESC:
      {
        const usb_intf_desc_t* intf = reinterpret_cast<const usb_intf_desc_t*>(data);
        _current_intf_number = intf->bInterfaceNumber;
        _current_intf_alternate = intf->bAlternateSetting;
        _current_intf_class = intf->bInterfaceClass;
        _current_intf_sub_class = intf->bInterfaceSubClass;
        _current_intf_protocol = intf->bInterfaceProtocol;
        _current_claim_result = ESP_FAIL;

        const bool is_hid = _current_intf_class == USB_CLASS_HID_VALUE;
        const bool is_msc = _current_intf_class == USB_CLASS_MASS_STORAGE_VALUE &&
            _current_intf_sub_class == USB_MSC_SUBCLASS_SCSI &&
            _current_intf_protocol == USB_MSC_PROTOCOL_BULK_ONLY &&
            !device->has_msc_interface;

        if (!is_hid && !is_msc)
          break;

        _current_claim_result = usb_host_interface_claim(_client_handle, device->handle,
                                                         _current_intf_number,
                                                         intf->bAlternateSetting);
        if (_current_claim_result == ESP_OK && device->interface_count < MAX_INTERFACES)
        {
          device->interfaces[device->interface_count++] = _current_intf_number;
          if (_current_intf_alternate > 0)
            submitSetInterface(*device, _current_intf_number, _current_intf_alternate);

          if (is_hid && _current_intf_sub_class == HID_SUBCLASS_BOOT_VALUE &&
              _current_intf_protocol == HID_PROTOCOL_KEYBOARD_VALUE &&
              !device->has_keyboard_interface)
          {
            device->has_keyboard_interface = true;
            device->keyboard_interface_number = _current_intf_number;
          }
          else if (is_msc)
          {
            device->has_msc_interface = true;
            device->msc_interface_number = _current_intf_number;
          }
        }
        else
        {
          setLastError(_current_claim_result);
        }
        break;
      }

      case USB_ENDPOINT_DESC:
      {
        if (_current_claim_result != ESP_OK)
          break;

        const usb_ep_desc_t* ep = reinterpret_cast<const usb_ep_desc_t*>(data);
        const bool is_in = (ep->bEndpointAddress & USB_B_ENDPOINT_ADDRESS_EP_DIR_MASK) != 0;
        const uint8_t xfer_type = ep->bmAttributes & USB_BM_ATTRIBUTES_XFERTYPE_MASK;

        if (_current_intf_class == USB_CLASS_MASS_STORAGE_VALUE &&
            _current_intf_sub_class == USB_MSC_SUBCLASS_SCSI &&
            _current_intf_protocol == USB_MSC_PROTOCOL_BULK_ONLY &&
            xfer_type == USB_BM_ATTRIBUTES_XFER_BULK)
        {
          if (is_in)
          {
            device->has_msc_in_ep = true;
            device->msc_in_ep = ep->bEndpointAddress;
            device->msc_in_packet_size = ep->wMaxPacketSize;
          }
          else
          {
            device->has_msc_out_ep = true;
            device->msc_out_ep = ep->bEndpointAddress;
            device->msc_out_packet_size = ep->wMaxPacketSize;
          }
          break;
        }

        if (_current_intf_class != USB_CLASS_HID_VALUE || !is_in ||
            xfer_type != USB_BM_ATTRIBUTES_XFER_INT)
          break;

        EndpointState* endpoint = allocateEndpoint(*device);
        if (!endpoint)
        {
          setLastError(ESP_ERR_NO_MEM);
          break;
        }

        const esp_err_t err = usb_host_transfer_alloc(ep->wMaxPacketSize, 0, &endpoint->transfer);
        if (err != ESP_OK)
        {
          endpoint->in_use = false;
          setLastError(err);
          break;
        }

        endpoint->address = ep->bEndpointAddress;
        endpoint->interface_number = _current_intf_number;
        endpoint->interface_class = _current_intf_class;
        endpoint->interface_sub_class = _current_intf_sub_class;
        endpoint->interface_protocol = _current_intf_protocol;
        endpoint->transfer->device_handle = device->handle;
        endpoint->transfer->bEndpointAddress = ep->bEndpointAddress;
        endpoint->transfer->callback = transferCallback;
        endpoint->transfer->context = this;
        endpoint->transfer->num_bytes = ep->wMaxPacketSize;

        submitInputTransfer(*endpoint);
        break;
      }

      default:
        break;
    }
  }

  void UsbHostCore::transferCallback(usb_transfer_t* transfer)
  {
    static_cast<UsbHostCore*>(transfer->context)->handleTransfer(transfer);
  }

  bool UsbHostCore::submitInputTransfer(EndpointState& endpoint)
  {
    if (!endpoint.transfer || endpoint.transfer_submitted)
      return endpoint.transfer_submitted;

    const esp_err_t err = usb_host_transfer_submit(endpoint.transfer);
    if (err != ESP_OK)
    {
      setLastError(err);
      return false;
    }
    endpoint.transfer_submitted = true;
    return true;
  }

  bool UsbHostCore::submitSetInterface(DeviceState& device, uint8_t interface_number, uint8_t alternate_setting)
  {
    if (!_client_handle || !device.handle)
      return false;

    usb_transfer_t* transfer = nullptr;
    esp_err_t err = usb_host_transfer_alloc(USB_SETUP_PACKET_SIZE, 0, &transfer);
    if (err != ESP_OK)
    {
      setLastError(err);
      return false;
    }

    usb_setup_packet_t* setup = reinterpret_cast<usb_setup_packet_t*>(transfer->data_buffer);
    USB_SETUP_PACKET_INIT_SET_INTERFACE(setup, interface_number, alternate_setting);
    transfer->device_handle = device.handle;
    transfer->bEndpointAddress = 0;
    transfer->callback = controlTransferCallback;
    transfer->context = this;
    transfer->num_bytes = USB_SETUP_PACKET_SIZE;

    err = usb_host_transfer_submit_control(_client_handle, transfer);
    if (err != ESP_OK)
    {
      setLastError(err);
      usb_host_transfer_free(transfer);
      return false;
    }
    return true;
  }

  void UsbHostCore::submitPendingTransfers(usb_device_handle_t device_handle, uint8_t interface_number)
  {
    for (EndpointState& endpoint : _endpoints)
    {
      if (!endpoint.in_use || endpoint.device_handle != device_handle ||
          endpoint.interface_number != interface_number || endpoint.transfer_submitted)
        continue;
      submitInputTransfer(endpoint);
    }
  }

  void UsbHostCore::controlTransferCallback(usb_transfer_t* transfer)
  {
    UsbHostCore* host = static_cast<UsbHostCore*>(transfer->context);
    usb_device_handle_t device_handle = transfer->device_handle;
    uint8_t set_interface_number = 0;
    bool is_set_interface = false;
    bool is_led_set_report = false;

    if (transfer->data_buffer && transfer->num_bytes >= USB_SETUP_PACKET_SIZE)
    {
      const usb_setup_packet_t* setup = reinterpret_cast<const usb_setup_packet_t*>(transfer->data_buffer);
      is_set_interface = (setup->bRequest == USB_REQUEST_SET_INTERFACE &&
                          setup->bmRequestType == USB_STANDARD_INTERFACE_REQUEST_TYPE);
      set_interface_number = setup->wIndex & 0xFF;
      is_led_set_report = (setup->bmRequestType == HID_SET_REPORT_REQUEST_TYPE &&
                           setup->bRequest == HID_CLASS_REQUEST_SET_REPORT &&
                           (setup->wValue >> 8) == USB_HID_REPORT_TYPE_OUTPUT);
    }

    if (transfer->status == USB_TRANSFER_STATUS_COMPLETED)
    {
      if (host && is_set_interface)
        host->submitPendingTransfers(device_handle, set_interface_number);
    }
    else if (host)
    {
      host->setLastError(ESP_FAIL);
    }

    if (host && is_led_set_report)
    {
      DeviceState* device = host->findDeviceByHandle(device_handle);
      if (device && device->has_keyboard_interface)
      {
        device->keyboard_led_pending = false;
        if (transfer->status == USB_TRANSFER_STATUS_COMPLETED)
        {
          const uint8_t current_leds = buildKeyboardLedReport(
              device->keyboard_num_lock, device->keyboard_caps_lock, device->keyboard_scroll_lock);
          if (current_leds != device->keyboard_led_last_sent)
            device->keyboard_led_dirty = true;
        }
      }
    }

    usb_host_transfer_free(transfer);
  }

  UsbHostCore::EndpointState* UsbHostCore::findEndpoint(usb_device_handle_t device_handle, uint8_t endpoint_address)
  {
    for (EndpointState& endpoint : _endpoints)
      if (endpoint.in_use && endpoint.device_handle == device_handle && endpoint.address == endpoint_address)
        return &endpoint;

    return nullptr;
  }

  UsbHostCore::EndpointState* UsbHostCore::allocateEndpoint(DeviceState& device)
  {
    for (EndpointState& endpoint : _endpoints)
    {
      if (!endpoint.in_use)
      {
        endpoint = EndpointState();
        endpoint.in_use = true;
        endpoint.device_index = static_cast<uint8_t>(&device - _devices);
        endpoint.device_address = device.info.address;
        endpoint.device_handle = device.handle;
        return &endpoint;
      }
    }
    return nullptr;
  }

  UsbHostCore::DeviceState* UsbHostCore::allocateDevice()
  {
    for (DeviceState& device : _devices)
    {
      if (!device.in_use)
      {
        device = DeviceState();
        return &device;
      }
    }
    return nullptr;
  }

  UsbHostCore::DeviceState* UsbHostCore::findDevice(uint8_t address)
  {
    return const_cast<DeviceState*>(static_cast<const UsbHostCore*>(this)->findDevice(address));
  }

  const UsbHostCore::DeviceState* UsbHostCore::findDevice(uint8_t address) const
  {
    for (const DeviceState& device : _devices)
    {
      if (!device.in_use)
        continue;
      if (address == ANY_ADDRESS || device.info.address == address)
        return &device;
    }
    return nullptr;
  }

  UsbHostCore::DeviceState* UsbHostCore::findDeviceByHandle(usb_device_handle_t handle)
  {
    for (DeviceState& device : _devices)
      if (device.in_use && device.handle == handle)
        return &device;

    return nullptr;
  }

  void UsbHostCore::releaseEndpoints(DeviceState& device, bool clear_endpoints)
  {
    for (EndpointState& endpoint : _endpoints)
    {
      if (!endpoint.in_use || endpoint.device_handle != device.handle)
        continue;
      if (endpoint.transfer)
      {
        if (clear_endpoints && device.handle)
          usb_host_endpoint_clear(device.handle, endpoint.address);
        usb_host_transfer_free(endpoint.transfer);
      }
      endpoint = EndpointState();
    }
  }

  void UsbHostCore::releaseAllEndpoints(bool clear_endpoints)
  {
    for (DeviceState& device : _devices)
      if (device.in_use)
        releaseEndpoints(device, clear_endpoints);
  }

  void UsbHostCore::releaseInterfaces(DeviceState& device)
  {
    for (uint8_t i = 0; i < device.interface_count; ++i)
    {
      usb_host_interface_release(_client_handle, device.handle, device.interfaces[i]);
      device.interfaces[i] = 0;
    }
    device.interface_count = 0;
  }
}  // namespace pixeler

#endif  // #ifndef CONFIG_IDF_TARGET_ESP32
