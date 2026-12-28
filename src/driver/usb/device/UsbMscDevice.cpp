#include "UsbMscDevice.h"

#ifndef CONFIG_IDF_TARGET_ESP32

#include <soc/soc_caps.h>
#if defined(SOC_USB_SERIAL_JTAG_SUPPORTED) && SOC_USB_SERIAL_JTAG_SUPPORTED && \
    !defined(CONFIG_IDF_TARGET_ESP32P4) && __has_include(<soc/usb_serial_jtag_struct.h>)
#include <soc/usb_serial_jtag_struct.h>
#define PIXELER_HAS_SHARED_USB_JTAG_PHY 1
#endif

static constexpr uint32_t MSC_DEV_TASK_STACK_BYTES = 4096;
static constexpr UBaseType_t MSC_DEV_TASK_PRIORITY = 10;
static constexpr BaseType_t MSC_DEV_TASK_CORE = 0;

namespace pixeler
{
  UsbMscDevice::~UsbMscDevice()
  {
    end();
  }

  bool UsbMscDevice::begin(const BlockDevice& block_dev)
  {
#if defined(SOC_USB_OTG_SUPPORTED) && SOC_USB_OTG_SUPPORTED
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

    TinyMscStack::Callbacks cb{};
    cb.is_unit_ready = cbIsUnitReady;
    cb.get_capacity = cbGetCapacity;
    cb.on_start_stop = cbOnStartStop;
    cb.read_sectors = cbReadSectors;
    cb.write_sectors = cbWriteSectors;
    cb.ctx = this;

    if (!_stack.begin(cb))
    {
      log_e("UsbMscDevice: TinyMscStack::begin() failed");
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
      log_e("UsbMscDevice: не вдалося створити задачу USB MSC");
      _running = false;
      _stack.end();
      usb_del_phy(_phy_handle);
      _phy_handle = nullptr;
      return false;
    }

    log_i("UsbMscDevice: режим кардрідера активовано (%lu секторів)", static_cast<unsigned long>(_block_dev.sector_count));
    return true;
#else
    (void)block_dev;
    log_e("UsbMscDevice: SOC_USB_OTG_SUPPORTED не увімкнено");
    return false;
#endif
  }

  void UsbMscDevice::end()
  {
#if defined(SOC_USB_OTG_SUPPORTED) && SOC_USB_OTG_SUPPORTED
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

    _stack.end();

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
    return _running && _stack.isConnected();
  }

  void UsbMscDevice::__onDcdEvent(const void* event, bool in_isr)
  {
    _stack.__onDcdEvent(event, in_isr);
  }

  void UsbMscDevice::__spinLock(bool in_isr)
  {
    _stack.__spinLock(in_isr);
  }

  void UsbMscDevice::__spinUnlock(bool in_isr)
  {
    _stack.__spinUnlock(in_isr);
  }

  void UsbMscDevice::taskEntry(void* arg)
  {
    static_cast<UsbMscDevice*>(arg)->taskLoop();
  }

  void UsbMscDevice::taskLoop()
  {
    while (_running)
      _stack.processEvents(50);

    _task_handle = nullptr;
    vTaskDelete(nullptr);
  }

  bool UsbMscDevice::cbIsUnitReady(void* ctx)
  {
    const UsbMscDevice* self = static_cast<const UsbMscDevice*>(ctx);
    return self->_running && !self->_ejected && self->_block_dev.sector_count > 0;
  }

  void UsbMscDevice::cbGetCapacity(uint32_t* block_count, uint16_t* block_size, void* ctx)
  {
    const UsbMscDevice* self = static_cast<const UsbMscDevice*>(ctx);
    if (block_count)
      *block_count = self->_block_dev.sector_count;
    if (block_size)
      *block_size = static_cast<uint16_t>(self->_block_dev.sector_size);
  }

  bool UsbMscDevice::cbOnStartStop(bool start, bool load_eject, void* ctx)
  {
    (void)load_eject;
    UsbMscDevice* self = static_cast<UsbMscDevice*>(ctx);
    self->_ejected = !start;
    return true;
  }

  bool UsbMscDevice::cbReadSectors(uint32_t lba, uint8_t* buffer, uint32_t count, void* ctx)
  {
    UsbMscDevice* self = static_cast<UsbMscDevice*>(ctx);
    if (!self->_running || self->_ejected || !buffer || count == 0)
      return false;

    if (lba >= self->_block_dev.sector_count || count > self->_block_dev.sector_count - lba)
      return false;

    return self->_block_dev.read_sectors(lba, buffer, count, self->_block_dev.ctx);
  }

  bool UsbMscDevice::cbWriteSectors(uint32_t lba, const uint8_t* buffer, uint32_t count, void* ctx)
  {
    UsbMscDevice* self = static_cast<UsbMscDevice*>(ctx);
    if (!self->_running || self->_ejected || !buffer || count == 0)
      return false;

    if (lba >= self->_block_dev.sector_count || count > self->_block_dev.sector_count - lba)
      return false;

    return self->_block_dev.write_sectors(lba, buffer, count, self->_block_dev.ctx);
  }
}  // namespace pixeler

#endif  // #ifndef CONFIG_IDF_TARGET_ESP32
