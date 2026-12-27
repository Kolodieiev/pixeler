#pragma once

#include <sdkconfig.h>

#ifndef CONFIG_IDF_TARGET_ESP32

#include <Arduino.h>
#include <soc/soc_caps.h>

#if defined(SOC_USB_OTG_SUPPORTED) && SOC_USB_OTG_SUPPORTED
#include <esp_private/usb_phy.h>
#endif

#include <cstdint>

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

    /** @brief Внутрішні обробники TinyUSB MSC (викликаються з C-колбеків через UsbManager). */
    const uint16_t* __getStringDesc(uint8_t index);
    bool __isUnitReady() const;
    void __getCapacity(uint32_t* block_count, uint16_t* block_size) const;
    bool __onStartStop(bool start, bool load_eject);
    int32_t __onRead10(uint32_t lba, uint32_t offset, void* buffer, uint32_t bufsize);
    int32_t __onWrite10(uint32_t lba, uint32_t offset, uint8_t* buffer, uint32_t bufsize);

  private:
    static void taskEntry(void* arg);
    void taskLoop();

    BlockDevice _block_dev;
#if defined(SOC_USB_OTG_SUPPORTED) && SOC_USB_OTG_SUPPORTED
    usb_phy_handle_t _phy_handle{nullptr};
#endif
    TaskHandle_t _task_handle{nullptr};
    uint16_t _desc_str[32]{};
    volatile bool _running{false};
    volatile bool _ejected{false};
  };
}  // namespace pixeler

#endif  // #ifndef CONFIG_IDF_TARGET_ESP32
