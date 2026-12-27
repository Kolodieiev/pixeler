#include "UsbMscDevice.h"

#ifndef CONFIG_IDF_TARGET_ESP32

#include <soc/soc_caps.h>
#if defined(SOC_USB_SERIAL_JTAG_SUPPORTED) && SOC_USB_SERIAL_JTAG_SUPPORTED && \
    !defined(CONFIG_IDF_TARGET_ESP32P4) && __has_include(<soc/usb_serial_jtag_struct.h>)
#include <soc/usb_serial_jtag_struct.h>
#define PIXELER_HAS_SHARED_USB_JTAG_PHY 1
#endif

#include <cstring>

#include "manager/UsbManager.h"

#if defined(SOC_USB_OTG_SUPPORTED) && SOC_USB_OTG_SUPPORTED && __has_include(<tusb.h>)
#include <tusb.h>
#if defined(CFG_TUD_MSC) && CFG_TUD_MSC && (!defined(ARDUINO_USB_MODE) || (ARDUINO_USB_MODE == 1))
#define PIXELER_MSC_DEV_ENABLED 1
#endif
#endif

static constexpr uint32_t MSC_DEV_TASK_STACK_BYTES = 4096;
static constexpr UBaseType_t MSC_DEV_TASK_PRIORITY = 10;
static constexpr BaseType_t MSC_DEV_TASK_CORE = 0;

#if defined(PIXELER_MSC_DEV_ENABLED)

static constexpr uint8_t MSC_ITF_NUM = 0;
static constexpr uint8_t MSC_EP_OUT = 0x01;
static constexpr uint8_t MSC_EP_IN = 0x81;
static constexpr uint16_t MSC_CONFIG_TOTAL_LEN = TUD_CONFIG_DESC_LEN + TUD_MSC_DESC_LEN;

static const tusb_desc_device_t MSC_DEVICE_DESC = {
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0200,
    .bDeviceClass = 0x00,
    .bDeviceSubClass = 0x00,
    .bDeviceProtocol = 0x00,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = 0x303A,
    .idProduct = 0x4004,
    .bcdDevice = 0x0100,
    .iManufacturer = 0x01,
    .iProduct = 0x02,
    .iSerialNumber = 0x03,
    .bNumConfigurations = 0x01,
};

static const uint8_t MSC_CONFIG_DESC[] = {
    TUD_CONFIG_DESCRIPTOR(1, 1, 0, MSC_CONFIG_TOTAL_LEN, 0x00, 100),
    TUD_MSC_DESCRIPTOR(MSC_ITF_NUM, 0, MSC_EP_OUT, MSC_EP_IN, 64),
};

static const char* const MSC_STRING_DESCS[] = {
    "",
    "Pixeler",
    "Pixeler Card Reader",
    "00000001",
};

extern "C"
{
  uint8_t const* tud_descriptor_device_cb(void)
  {
    return reinterpret_cast<uint8_t const*>(&MSC_DEVICE_DESC);
  }

  uint8_t const* tud_descriptor_configuration_cb(uint8_t index)
  {
    (void)index;
    return MSC_CONFIG_DESC;
  }

  uint16_t const* tud_descriptor_string_cb(uint8_t index, uint16_t langid)
  {
    (void)langid;
    return pixeler::_usb.__mscDevGetStringDesc(index);
  }

  void tud_msc_inquiry_cb(uint8_t lun, uint8_t vendor_id[8], uint8_t product_id[16], uint8_t product_rev[4])
  {
    (void)lun;
    static constexpr char VID[8] = {'P', 'i', 'x', 'e', 'l', 'e', 'r', ' '};
    static constexpr char PID[16] = {'S', 'D', ' ', 'C', 'a', 'r', 'd', ' ', 'R', 'e', 'a', 'd', 'e', 'r', ' ', ' '};
    static constexpr char REV[4] = {'1', '.', '0', ' '};
    memcpy(vendor_id, VID, sizeof(VID));
    memcpy(product_id, PID, sizeof(PID));
    memcpy(product_rev, REV, sizeof(REV));
  }

  uint32_t tud_msc_inquiry2_cb(uint8_t lun, scsi_inquiry_resp_t* inquiry_resp, uint32_t bufsize)
  {
    (void)lun;
    if (!inquiry_resp || bufsize < sizeof(scsi_inquiry_resp_t))
      return 0;

    static constexpr char VID[8] = {'P', 'i', 'x', 'e', 'l', 'e', 'r', ' '};
    static constexpr char PID[16] = {'S', 'D', ' ', 'C', 'a', 'r', 'd', ' ', 'R', 'e', 'a', 'd', 'e', 'r', ' ', ' '};
    static constexpr char REV[4] = {'1', '.', '0', ' '};

    memset(inquiry_resp, 0, sizeof(scsi_inquiry_resp_t));
    inquiry_resp->is_removable = 0;
    inquiry_resp->version = 2;
    inquiry_resp->response_data_format = 2;
    inquiry_resp->additional_length = sizeof(scsi_inquiry_resp_t) - 5;
    memcpy(inquiry_resp->vendor_id, VID, sizeof(VID));
    memcpy(inquiry_resp->product_id, PID, sizeof(PID));
    memcpy(inquiry_resp->product_rev, REV, sizeof(REV));
    return sizeof(scsi_inquiry_resp_t);
  }

  bool tud_msc_test_unit_ready_cb(uint8_t lun)
  {
    (void)lun;
    return pixeler::_usb.__mscDevIsUnitReady();
  }

  void tud_msc_capacity_cb(uint8_t lun, uint32_t* block_count, uint16_t* block_size)
  {
    (void)lun;
    pixeler::_usb.__mscDevGetCapacity(block_count, block_size);
  }

  bool tud_msc_start_stop_cb(uint8_t lun, uint8_t power_condition, bool start, bool load_eject)
  {
    (void)lun;
    (void)power_condition;
    return pixeler::_usb.__mscDevStartStop(start, load_eject);
  }

  int32_t tud_msc_read10_cb(uint8_t lun, uint32_t lba, uint32_t offset, void* buffer, uint32_t bufsize)
  {
    (void)lun;
    return pixeler::_usb.__mscDevRead10(lba, offset, buffer, bufsize);
  }

  int32_t tud_msc_write10_cb(uint8_t lun, uint32_t lba, uint32_t offset, uint8_t* buffer, uint32_t bufsize)
  {
    (void)lun;
    return pixeler::_usb.__mscDevWrite10(lba, offset, buffer, bufsize);
  }

  int32_t tud_msc_scsi_cb(uint8_t lun, uint8_t const scsi_cmd[16], void* buffer, uint16_t bufsize)
  {
    (void)buffer;
    (void)bufsize;
    switch (scsi_cmd[0])
    {
      case SCSI_CMD_PREVENT_ALLOW_MEDIUM_REMOVAL:
      case 0x35:  // SYNCHRONIZE CACHE (10)
        return 0;
      default:
        tud_msc_set_sense(lun, SCSI_SENSE_ILLEGAL_REQUEST, 0x20, 0x00);
        return -1;
    }
  }
}  // extern "C"

#endif  // PIXELER_MSC_DEV_ENABLED

namespace pixeler
{
  UsbMscDevice::~UsbMscDevice()
  {
    end();
  }

  bool UsbMscDevice::begin(const BlockDevice& block_dev)
  {
#if defined(PIXELER_MSC_DEV_ENABLED)
    if (_running)
      return true;

    if (!block_dev.read_sectors || !block_dev.write_sectors ||
        block_dev.sector_count == 0 || block_dev.sector_size == 0)
      return false;

#if defined(PIXELER_HAS_SHARED_USB_JTAG_PHY)
    USB_SERIAL_JTAG.conf0.dp_pullup = 0;
    USB_SERIAL_JTAG.conf0.usb_pad_enable = 0;
#endif

    usb_phy_config_t phy_cfg{};
    phy_cfg.controller = USB_PHY_CTRL_OTG;
    phy_cfg.target = USB_PHY_TARGET_INT;
    phy_cfg.otg_mode = USB_OTG_MODE_DEVICE;
    phy_cfg.otg_speed = USB_PHY_SPEED_FULL;

    const esp_err_t phy_err = usb_new_phy(&phy_cfg, &_phy_handle);
    if (phy_err != ESP_OK)
    {
      log_e("UsbMscDevice: usb_new_phy failed: %s", esp_err_to_name(phy_err));
      _phy_handle = nullptr;
      return false;
    }

    // Пауза SE0 після відключення Serial/JTAG, щоб хост гарантовано почав нову енумерацію
    delay(60);

    _block_dev = block_dev;
    _ejected = false;
    _running = true;

    const tusb_rhport_init_t dev_init = {
        .role = TUSB_ROLE_DEVICE,
        .speed = TUSB_SPEED_AUTO};
    if (!tusb_init(0, &dev_init))
    {
      log_e("UsbMscDevice: tusb_init(0) failed");
      _running = false;
      usb_del_phy(_phy_handle);
      _phy_handle = nullptr;
      return false;
    }

    const BaseType_t created = xTaskCreatePinnedToCore(
        taskEntry, "UsbMscDev", MSC_DEV_TASK_STACK_BYTES, this,
        MSC_DEV_TASK_PRIORITY, &_task_handle, MSC_DEV_TASK_CORE);
    if (created != pdPASS)
    {
      log_e("UsbMscDevice: не вдалося створити задачу TinyUSB");
      _running = false;
      tud_disconnect();
      tud_deinit(0);
      usb_del_phy(_phy_handle);
      _phy_handle = nullptr;
      return false;
    }

    tud_connect();

    log_i("UsbMscDevice: режим кардрідера активовано (%lu секторів)", static_cast<unsigned long>(_block_dev.sector_count));
    return true;
#else
    (void)block_dev;
#if !defined(SOC_USB_OTG_SUPPORTED) || !SOC_USB_OTG_SUPPORTED
    log_e("UsbMscDevice: SOC_USB_OTG_SUPPORTED не увімкнено");
#elif !__has_include(<tusb.h>)
    log_e("UsbMscDevice: заголовок <tusb.h> недоступний");
#elif !defined(CFG_TUD_MSC) || !CFG_TUD_MSC
    log_e("UsbMscDevice: CFG_TUD_MSC вимкнено в tusb_config.h");
#elif defined(ARDUINO_USB_MODE) && (ARDUINO_USB_MODE == 0)
    log_e("UsbMscDevice: ARDUINO_USB_MODE == 0 (використовуйте USBMSC або ARDUINO_USB_MODE=1)");
#else
    log_e("UsbMscDevice: TinyUSB MSC недоступний у поточній збірці");
#endif
    return false;
#endif
  }

  void UsbMscDevice::end()
  {
#if defined(PIXELER_MSC_DEV_ENABLED)
    if (!_running && !_task_handle && !_phy_handle)
      return;

    _running = false;

    const uint32_t deadline = millis() + 1000;
    while (_task_handle && millis() < deadline)
      delay(5);

    if (_task_handle)
    {
      vTaskDelete(_task_handle);
      _task_handle = nullptr;
    }

    tud_disconnect();
    delay(50);
    tud_deinit(0);

    if (_phy_handle)
    {
      usb_del_phy(_phy_handle);
      _phy_handle = nullptr;
    }

    _block_dev = BlockDevice();
    _ejected = false;
    log_i("UsbMscDevice: режим кардрідера зупинено, USB PHY повернуто");
#endif
  }

  bool UsbMscDevice::isRunning() const
  {
    return _running;
  }

  bool UsbMscDevice::isHostEjected() const
  {
    return _ejected;
  }

  bool UsbMscDevice::isHostConnected() const
  {
#if defined(PIXELER_MSC_DEV_ENABLED)
    return _running && tud_mounted() && !tud_suspended();
#else
    return false;
#endif
  }

  void UsbMscDevice::taskEntry(void* arg)
  {
    static_cast<UsbMscDevice*>(arg)->taskLoop();
  }

  void UsbMscDevice::taskLoop()
  {
#if defined(PIXELER_MSC_DEV_ENABLED)
    while (_running)
      tud_task_ext(50, false);
#endif
    _task_handle = nullptr;
    vTaskDelete(nullptr);
  }

  const uint16_t* UsbMscDevice::__getStringDesc(uint8_t index)
  {
#if defined(PIXELER_MSC_DEV_ENABLED)
    uint8_t chr_count = 0;
    if (index == 0)
    {
      _desc_str[1] = 0x0409;
      chr_count = 1;
    }
    else
    {
      if (index >= sizeof(MSC_STRING_DESCS) / sizeof(MSC_STRING_DESCS[0]))
        return nullptr;

      const char* str = MSC_STRING_DESCS[index];
      chr_count = static_cast<uint8_t>(strlen(str));
      if (chr_count > 31)
        chr_count = 31;

      for (uint8_t i = 0; i < chr_count; ++i)
        _desc_str[1 + i] = static_cast<uint16_t>(str[i]);
    }

    _desc_str[0] = static_cast<uint16_t>((TUSB_DESC_STRING << 8) | (2 * chr_count + 2));
    return _desc_str;
#else
    (void)index;
    return nullptr;
#endif
  }

  bool UsbMscDevice::__isUnitReady() const
  {
    return _running && !_ejected && _block_dev.sector_count > 0;
  }

  void UsbMscDevice::__getCapacity(uint32_t* block_count, uint16_t* block_size) const
  {
    if (block_count)
      *block_count = _block_dev.sector_count;
    if (block_size)
      *block_size = static_cast<uint16_t>(_block_dev.sector_size);
  }

  bool UsbMscDevice::__onStartStop(bool start, bool load_eject)
  {
    (void)load_eject;
    _ejected = !start;
    return true;
  }

  int32_t UsbMscDevice::__onRead10(uint32_t lba, uint32_t offset, void* buffer, uint32_t bufsize)
  {
    if (!_running || _ejected || !buffer || offset != 0 || _block_dev.sector_size == 0 ||
        (bufsize % _block_dev.sector_size) != 0)
      return -1;

    const uint32_t count = bufsize / _block_dev.sector_size;
    if (lba >= _block_dev.sector_count || count > _block_dev.sector_count - lba)
      return -1;

    return _block_dev.read_sectors(lba, static_cast<uint8_t*>(buffer), count, _block_dev.ctx) ? static_cast<int32_t>(bufsize) : -1;
  }

  int32_t UsbMscDevice::__onWrite10(uint32_t lba, uint32_t offset, uint8_t* buffer, uint32_t bufsize)
  {
    if (!_running || _ejected || !buffer || offset != 0 || _block_dev.sector_size == 0 ||
        (bufsize % _block_dev.sector_size) != 0)
      return -1;

    const uint32_t count = bufsize / _block_dev.sector_size;
    if (lba >= _block_dev.sector_count || count > _block_dev.sector_count - lba)
      return -1;

    return _block_dev.write_sectors(lba, buffer, count, _block_dev.ctx) ? static_cast<int32_t>(bufsize) : -1;
  }
}  // namespace pixeler

#endif  // #ifndef CONFIG_IDF_TARGET_ESP32
