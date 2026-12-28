#pragma once

#include <sdkconfig.h>

#ifndef CONFIG_IDF_TARGET_ESP32

#include <Arduino.h>
#include <soc/soc_caps.h>

#if defined(SOC_USB_OTG_SUPPORTED) && SOC_USB_OTG_SUPPORTED
#include <esp_private/usb_phy.h>
#endif

#include <cstdint>

#include "lib/tiny_msc/TinyMscStack.h"

namespace pixeler
{
  /**
   * @brief Драйвер режиму USB Mass Storage Device (кардрідер) на базі TinyUSB.
   * Працює через абстрактний блочний інтерфейс і при зупинці повертає внутрішній USB PHY
   * контролеру USB-Serial/JTAG для збереження гарячої прошивки.
   */
  class UsbMscDevice
  {
  public:
    using ReadSectorsFn = bool (*)(uint32_t lba, uint8_t* buffer, uint32_t count, void* ctx);
    using WriteSectorsFn = bool (*)(uint32_t lba, const uint8_t* buffer, uint32_t count, void* ctx);

    struct BlockDevice
    {
      ReadSectorsFn read_sectors{nullptr};
      WriteSectorsFn write_sectors{nullptr};
      void* ctx{nullptr};
      uint32_t sector_count{0};
      uint32_t sector_size{512};
    };

    UsbMscDevice() = default;
    ~UsbMscDevice();
    UsbMscDevice(const UsbMscDevice&) = delete;
    UsbMscDevice& operator=(const UsbMscDevice&) = delete;

    /**
     * @brief Переводить USB-OTG у режим USB Mass Storage Device (кардрідер).
     *
     * @param block_dev Колбеки та геометрія блочного пристрою (SD-карти).
     * @return true, якщо кардрідер успішно запущено; false інакше.
     */
    bool begin(const BlockDevice& block_dev);

    /**
     * @brief Зупиняє режим кардрідера, відключає TinyUSB та повертає USB PHY до Serial/JTAG.
     */
    void end();

    /**
     * @brief Перевіряє активність режиму кардрідера.
     *
     * @return true, якщо кардрідер активний; false інакше.
     */
    bool isRunning() const;

    /**
     * @brief Перевіряє, чи виконав хост (ПК) безпечне вилучення диска.
     *
     * @return true, якщо ПК відключив накопичувач (eject); false інакше.
     */
    bool isHostEjected() const;

    /**
     * @brief Перевіряє, чи є зараз активне USB-з'єднання з хостом (ПК).
     *
     * @return true, якщо хост змонтував USB-пристрій і шина активна (не в suspend); false інакше.
     */
    bool isHostConnected() const;

    /** @brief Внутрішні обробники апаратного DCD (викликаються з UsbManager). */
    void __onDcdEvent(const void* event, bool in_isr);
    void __spinLock(bool in_isr);
    void __spinUnlock(bool in_isr);

  private:
    static void taskEntry(void* arg);
    void taskLoop();
    static bool cbIsUnitReady(void* ctx);
    static void cbGetCapacity(uint32_t* block_count, uint16_t* block_size, void* ctx);
    static bool cbOnStartStop(bool start, bool load_eject, void* ctx);
    static bool cbReadSectors(uint32_t lba, uint8_t* buffer, uint32_t count, void* ctx);
    static bool cbWriteSectors(uint32_t lba, const uint8_t* buffer, uint32_t count, void* ctx);

    TinyMscStack _stack;
    BlockDevice _block_dev;
#if defined(SOC_USB_OTG_SUPPORTED) && SOC_USB_OTG_SUPPORTED
    usb_phy_handle_t _phy_handle{nullptr};
#endif
    TaskHandle_t _task_handle{nullptr};
    volatile bool _running{false};
    volatile bool _ejected{false};
  };
}  // namespace pixeler

#endif  // #ifndef CONFIG_IDF_TARGET_ESP32
