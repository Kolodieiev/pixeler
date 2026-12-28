#include "UsbManager.h"

#ifndef CONFIG_IDF_TARGET_ESP32

#include "cpu_config.h"
#include "manager/FileManager.h"
#include "util/MutexGuard.h"
#if defined(SOC_USB_SERIAL_JTAG_SUPPORTED) && SOC_USB_SERIAL_JTAG_SUPPORTED && \
    !defined(CONFIG_IDF_TARGET_ESP32P4) && __has_include(<soc/usb_serial_jtag_struct.h>)
#include <soc/usb_serial_jtag_struct.h>
#define PIXELER_HAS_SHARED_JTAG_REGS 1
#endif

static constexpr uint32_t USB_HOST_TASK_STACK = 8 * 1024;
static constexpr UBaseType_t USB_HOST_TASK_PRIO = 10;
static constexpr BaseType_t USB_HOST_TASK_CORE = 1;

namespace pixeler
{
  UsbManager::UsbManager() : _mutex{xSemaphoreCreateMutex()}
  {
  }

  UsbManager::~UsbManager()
  {
    stopCardReader();
    disableMscHost();
    detachKeyboard();
    releaseSerialJtagPhyUnlocked();

    if (_mutex)
    {
      vSemaphoreDelete(_mutex);
      _mutex = nullptr;
    }
  }

  UsbManager::Mode UsbManager::getMode() const
  {
    MutexGuard lock(_mutex);
    return _mode;
  }

  void UsbManager::releaseSerialJtagPhyUnlocked()
  {
#if defined(SOC_USB_SERIAL_JTAG_SUPPORTED) && SOC_USB_SERIAL_JTAG_SUPPORTED && !defined(CONFIG_IDF_TARGET_ESP32P4)
    if (_jtag_phy)
    {
      usb_del_phy(_jtag_phy);
      _jtag_phy = nullptr;
    }
#endif
  }

  void UsbManager::restoreSerialJtagPhyUnlocked()
  {
#if defined(SOC_USB_SERIAL_JTAG_SUPPORTED) && SOC_USB_SERIAL_JTAG_SUPPORTED && !defined(CONFIG_IDF_TARGET_ESP32P4)
    if (_jtag_phy)
      return;

    usb_phy_config_t jtag_cfg{};
    jtag_cfg.controller = USB_PHY_CTRL_SERIAL_JTAG;
    jtag_cfg.target = USB_PHY_TARGET_INT;

    const esp_err_t err = usb_new_phy(&jtag_cfg, &_jtag_phy);
    if (err != ESP_OK)
    {
      log_e("UsbManager: не вдалося відновити USB-Serial/JTAG PHY: %s", esp_err_to_name(err));
      _jtag_phy = nullptr;
      return;
    }

#if defined(PIXELER_HAS_SHARED_JTAG_REGS)
    USB_SERIAL_JTAG.conf0.pad_pull_override = 0;
    USB_SERIAL_JTAG.conf0.dp_pullup = 1;
    USB_SERIAL_JTAG.conf0.usb_pad_enable = 1;
#endif
#endif
  }

  bool UsbManager::ensureHostStartedUnlocked()
  {
    if (_mode == Mode::CARD_READER)
    {
      log_e("UsbManager: USB зайнято режимом кардрідера");
      return false;
    }

    if (_host && _host->isReady())
      return true;

    releaseSerialJtagPhyUnlocked();

    if (!_host)
      _host = new UsbHostCore();

    _host->setKeyboardLayout(_keyboard_layout);
    _host->onKeyboard(_keyboard_cb, _keyboard_arg);
    _host->onMscUnmounted(onHostMscUnmounted, this);
    _host->onDeviceConnected([](const UsbDeviceInfo& device, void*)
                             { printUsbDeviceInfo(device); });
    _host->onDeviceDisconnected([](const UsbDeviceInfo& device, void*)
                                { printUsbDeviceInfo(device); });

    const UsbHostConfig cfg{
        .task_stack_size = USB_HOST_TASK_STACK,
        .task_priority = USB_HOST_TASK_PRIO,
        .task_core = USB_HOST_TASK_CORE,
        .port = USB_HOST_PORT_DEFAULT};

    if (!_host->begin(cfg))
    {
      log_e("UsbManager: помилка запуску USB Host: %s", _host->lastErrorName());
      delete _host;
      _host = nullptr;
      _mode = Mode::OFF;
      restoreSerialJtagPhyUnlocked();
      return false;
    }

    _mode = Mode::HOST;
    return true;
  }

  void UsbManager::stopHostUnlocked()
  {
    if (!_host)
    {
      if (_mode == Mode::HOST)
        _mode = Mode::OFF;
      return;
    }

    if (_host->mscMounted(FileManager::USB_MOUNTPOINT))
      _host->mscUnmount(FileManager::USB_MOUNTPOINT);

    _fs.__setUsbMounted(false);
    delete _host;
    _host = nullptr;
    if (_mode == Mode::HOST)
      _mode = Mode::OFF;

    restoreSerialJtagPhyUnlocked();
  }

  void UsbManager::stopHostIfUnusedUnlocked()
  {
    if (!_hid_active && !_msc_host_active)
      stopHostUnlocked();
  }

  bool UsbManager::attachKeyboard(UsbHostCore::KeyboardCallback callback, void* arg)
  {
    MutexGuard lock(_mutex);
    _keyboard_cb = callback;
    _keyboard_arg = arg;
    _hid_active = (callback != nullptr);

    if (!_hid_active)
    {
      if (_host)
        _host->onKeyboard(nullptr, nullptr);
      stopHostIfUnusedUnlocked();
      return true;
    }

    if (!ensureHostStartedUnlocked())
    {
      _hid_active = false;
      _keyboard_cb = nullptr;
      _keyboard_arg = nullptr;
      return false;
    }

    _host->onKeyboard(_keyboard_cb, _keyboard_arg);
    return true;
  }

  void UsbManager::detachKeyboard()
  {
    MutexGuard lock(_mutex);
    _hid_active = false;
    _keyboard_cb = nullptr;
    _keyboard_arg = nullptr;
    if (_host)
      _host->onKeyboard(nullptr, nullptr);
    stopHostIfUnusedUnlocked();
  }

  void UsbManager::setKeyboardLayout(UsbKeyboardLayout layout)
  {
    MutexGuard lock(_mutex);
    _keyboard_layout = layout;
    if (_host)
      _host->setKeyboardLayout(layout);
  }

  bool UsbManager::enableMscHost()
  {
    MutexGuard lock(_mutex);
    _msc_host_active = true;
    if (!ensureHostStartedUnlocked())
    {
      _msc_host_active = false;
      return false;
    }

    if (_host->mscReady() && !_host->mscMounted(FileManager::USB_MOUNTPOINT))
    {
      if (_host->mscMount(FileManager::USB_MOUNTPOINT))
        _fs.__setUsbMounted(true);
    }

    return true;
  }

  void UsbManager::disableMscHost()
  {
    MutexGuard lock(_mutex);
    _msc_host_active = false;
    if (_host && _host->mscMounted(FileManager::USB_MOUNTPOINT))
      _host->mscUnmount(FileManager::USB_MOUNTPOINT);
    _fs.__setUsbMounted(false);
    stopHostIfUnusedUnlocked();
  }

  bool UsbManager::mountMsc()
  {
    MutexGuard lock(_mutex);
    if (!_host || !_host->isReady())
      return false;

    if (_host->mscMounted(FileManager::USB_MOUNTPOINT))
    {
      _fs.__setUsbMounted(true);
      return true;
    }

    if (!_host->mscReady())
      return false;

    const bool ok = _host->mscMount(FileManager::USB_MOUNTPOINT);
    _fs.__setUsbMounted(ok);
    return ok;
  }

  bool UsbManager::unmountMsc()
  {
    MutexGuard lock(_mutex);
    if (!_host || !_host->mscMounted(FileManager::USB_MOUNTPOINT))
    {
      _fs.__setUsbMounted(false);
      return true;
    }

    const bool ok = _host->mscUnmount(FileManager::USB_MOUNTPOINT);
    _fs.__setUsbMounted(false);
    return ok;
  }

  bool UsbManager::isMscHostEnabled() const
  {
    MutexGuard lock(_mutex);
    return _msc_host_active;
  }

  bool UsbManager::isMscDeviceConnected() const
  {
    MutexGuard lock(_mutex);
    return _host && _host->isReady() && _host->mscReady();
  }

  bool UsbManager::isMscMounted() const
  {
    MutexGuard lock(_mutex);
    return _host && _host->mscMounted(FileManager::USB_MOUNTPOINT);
  }

  void UsbManager::onHostMscUnmounted(const char* path, void* arg)
  {
    (void)path;
    (void)arg;
    _fs.__setUsbMounted(false);
  }

  bool UsbManager::cardReadSectors(uint32_t lba, uint8_t* buffer, uint32_t count, void* ctx)
  {
    (void)ctx;
    return _fs.readRawSectors(lba, buffer, count);
  }

  bool UsbManager::cardWriteSectors(uint32_t lba, const uint8_t* buffer, uint32_t count, void* ctx)
  {
    (void)ctx;
    return _fs.writeRawSectors(lba, buffer, count);
  }

  bool UsbManager::startCardReader()
  {
    MutexGuard lock(_mutex);
    if (_mode == Mode::CARD_READER)
      return true;

    _saved_cpu_freq_mhz = getCpuFrequencyMhz();
    if (_saved_cpu_freq_mhz < MAX_CPU_FREQ_MHZ)
      setCpuFrequencyMhz(MAX_CPU_FREQ_MHZ);

    // Зупиняємо USB Host, якщо був активний, щоб звільнити OTG PHY
    _msc_host_active = false;
    stopHostUnlocked();
    releaseSerialJtagPhyUnlocked();

    FileManager::RawBlockAccess raw_info{};
    if (!_fs.acquireRawBlockAccess(raw_info))
    {
      log_e("UsbManager: не вдалося отримати блочний доступ до SD-карти");
      restoreSerialJtagPhyUnlocked();
      if (_saved_cpu_freq_mhz > 0 && _saved_cpu_freq_mhz != getCpuFrequencyMhz())
        setCpuFrequencyMhz(_saved_cpu_freq_mhz);
      _saved_cpu_freq_mhz = 0;
      return false;
    }

    _card_volume_dirty = _fs.isRawFat32Dirty();

    _msc_device = new UsbMscDevice();
    const UsbMscDevice::BlockDevice block_dev{
        .read_sectors = cardReadSectors,
        .write_sectors = cardWriteSectors,
        .ctx = nullptr,
        .sector_count = raw_info.sector_count,
        .sector_size = raw_info.sector_size};

    if (!_msc_device->begin(block_dev))
    {
      delete _msc_device;
      _msc_device = nullptr;
      _card_volume_dirty = false;
      _fs.releaseRawBlockAccess();
      restoreSerialJtagPhyUnlocked();
      if (_saved_cpu_freq_mhz > 0 && _saved_cpu_freq_mhz != getCpuFrequencyMhz())
        setCpuFrequencyMhz(_saved_cpu_freq_mhz);
      _saved_cpu_freq_mhz = 0;
      return false;
    }

    _mode = Mode::CARD_READER;
    return true;
  }

  void UsbManager::stopCardReader()
  {
    MutexGuard lock(_mutex);
    if (_mode != Mode::CARD_READER && !_msc_device)
      return;

    if (_msc_device)
    {
      delete _msc_device;
      _msc_device = nullptr;
    }

    _mode = Mode::OFF;
    _card_volume_dirty = false;
    _fs.releaseRawBlockAccess();

    // Якщо клавіатура була підписана до кардрідера, відновлюємо USB Host; інакше повертаємо USB-Serial/JTAG
    if (_hid_active)
      ensureHostStartedUnlocked();
    else
      restoreSerialJtagPhyUnlocked();

    if (_saved_cpu_freq_mhz > 0 && _saved_cpu_freq_mhz != getCpuFrequencyMhz())
      setCpuFrequencyMhz(_saved_cpu_freq_mhz);
    _saved_cpu_freq_mhz = 0;
  }

  bool UsbManager::isCardReaderActive() const
  {
    MutexGuard lock(_mutex);
    return _mode == Mode::CARD_READER && _msc_device && _msc_device->isRunning();
  }

  bool UsbManager::isCardReaderEjected() const
  {
    MutexGuard lock(_mutex);
    return _msc_device && _msc_device->isHostEjected();
  }

  bool UsbManager::isCardReaderConnected() const
  {
    MutexGuard lock(_mutex);
    return _msc_device && _msc_device->isHostConnected();
  }

  bool UsbManager::isCardReaderVolumeDirty() const
  {
    MutexGuard lock(_mutex);
    return _card_volume_dirty;
  }

  bool UsbManager::refreshCardReaderVolumeDirty()
  {
    MutexGuard lock(_mutex);
    if (_mode == Mode::CARD_READER && _msc_device && _msc_device->isHostEjected())
      _card_volume_dirty = _fs.isRawFat32Dirty();

    return _card_volume_dirty;
  }

  DSTATUS UsbManager::__mscDiskStatus(uint8_t pdrv) const
  {
    return _host ? _host->__mscDiskStatus(pdrv) : STA_NOINIT;
  }

  DRESULT UsbManager::__mscDiskRead(uint8_t pdrv, uint8_t* buff, uint32_t sector, unsigned count)
  {
    return _host ? _host->__mscDiskRead(pdrv, buff, sector, count) : RES_NOTRDY;
  }

  DRESULT UsbManager::__mscDiskWrite(uint8_t pdrv, const uint8_t* buff, uint32_t sector, unsigned count)
  {
    return _host ? _host->__mscDiskWrite(pdrv, buff, sector, count) : RES_NOTRDY;
  }

  DRESULT UsbManager::__mscDiskIoctl(uint8_t pdrv, uint8_t cmd, void* buff)
  {
    return _host ? _host->__mscDiskIoctl(pdrv, cmd, buff) : RES_NOTRDY;
  }

  void UsbManager::__mscDevOnDcdEvent(const void* event, bool in_isr)
  {
    if (_msc_device)
      _msc_device->__onDcdEvent(event, in_isr);
  }

  void UsbManager::__mscDevSpinLock(bool in_isr)
  {
    if (_msc_device)
      _msc_device->__spinLock(in_isr);
  }

  void UsbManager::__mscDevSpinUnlock(bool in_isr)
  {
    if (_msc_device)
      _msc_device->__spinUnlock(in_isr);
  }

  UsbManager _usb;
}  // namespace pixeler

#endif  // #ifndef CONFIG_IDF_TARGET_ESP32
