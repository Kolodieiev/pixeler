/**
 * @file UsbManager.h
 * @brief Менеджер апаратного контролера USB-OTG (USB Host: HID/MSC та USB Device: кардрідер).
 */

#pragma once

#include <sdkconfig.h>

#ifndef CONFIG_IDF_TARGET_ESP32

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "driver/usb/UsbTypes.h"
#include "driver/usb/device/UsbMscDevice.h"
#include "driver/usb/host/UsbHostCore.h"

namespace pixeler
{
  class UsbManager
  {
  public:
    enum class Mode : uint8_t
    {
      OFF = 0,
      HOST,
      CARD_READER
    };

    UsbManager();
    ~UsbManager();
    UsbManager(const UsbManager&) = delete;
    UsbManager& operator=(const UsbManager&) = delete;

    /**
     * @brief Повертає поточний режим роботи контролера USB-OTG.
     *
     * @return Активний режим (OFF, HOST або CARD_READER).
     */
    Mode getMode() const;

    /**
     * @brief Підключає обробник USB-клавіатури та за потреби запускає USB Host.
     *
     * @param callback Обробник подій клавіатури.
     * @param arg Користувацький аргумент.
     * @return true, якщо HID-клавіатуру активовано; false, якщо порт зайнятий кардрідером або сталася помилка.
     */
    bool attachKeyboard(UsbHostCore::KeyboardCallback callback, void* arg = nullptr);

    /**
     * @brief Відключає обробник USB-клавіатури та зупиняє USB Host, якщо інших споживачів немає.
     */
    void detachKeyboard();

    /**
     * @brief Встановлює розкладку для USB-клавіатури.
     *
     * @param layout Активна розкладка (EN_US або UK_UA).
     */
    void setKeyboardLayout(UsbKeyboardLayout layout);

    /**
     * @brief Активує режим USB MSC Host для роботи з зовнішніми накопичувачами.
     * Якщо накопичувач уже підключено, виконує його монтування у FileManager::USB_MOUNTPOINT.
     *
     * @return true, якщо USB Host запущено; false у разі помилки або конфлікту режимів.
     */
    bool enableMscHost();

    /**
     * @brief Безпечно відмонтовує зовнішній накопичувач та вимикає MSC Host.
     * Якщо HID-споживачі відсутні, зупиняє USB Host і повертає USB PHY для прошивки.
     */
    void disableMscHost();

    /**
     * @brief Монтує підключений USB-накопичувач у VFS за точкою FileManager::USB_MOUNTPOINT.
     *
     * @return true, якщо накопичувач змонтовано; false інакше.
     */
    bool mountMsc();

    /**
     * @brief Безпечно відмонтовує USB-накопичувач, не вимикаючи USB Host.
     *
     * @return true у разі успіху; false інакше.
     */
    bool unmountMsc();

    /**
     * @brief Перевіряє, чи активовано режим USB MSC Host.
     *
     * @return true, якщо MSC Host увімкнено; false інакше.
     */
    bool isMscHostEnabled() const;

    /**
     * @brief Перевіряє наявність підключеного USB Mass Storage пристрою.
     *
     * @return true, якщо MSC-пристрій виявлено; false інакше.
     */
    bool isMscDeviceConnected() const;

    /**
     * @brief Перевіряє, чи змонтований зараз USB-накопичувач у VFS.
     *
     * @return true, якщо змонтовано; false інакше.
     */
    bool isMscMounted() const;

    /**
     * @brief Переводить плату в режим USB-кардрідера (SD-карта віддається ПК).
     * Автоматично зупиняє USB Host (якщо активний) і переводить FileManager у блочний режим.
     *
     * @return true, якщо режим кардрідера успішно запущено; false інакше.
     */
    bool startCardReader();

    /**
     * @brief Виходить із режиму кардрідера, повертає USB PHY для прошивки та знову монтує SD у FileManager.
     */
    void stopCardReader();

    /**
     * @brief Перевіряє активність режиму кардрідера.
     *
     * @return true, якщо активний режим кардрідера; false інакше.
     */
    bool isCardReaderActive() const;

    /**
     * @brief Перевіряє, чи виконав ПК безпечне вилучення кардрідера.
     *
     * @return true, якщо ПК відключив накопичувач; false інакше.
     */
    bool isCardReaderEjected() const;

    /**
     * @brief Перевіряє, чи підключена плата в режимі кардрідера до активного USB-хоста (ПК).
     *
     * @return true, якщо USB-з'єднання з ПК активне; false, якщо кабелю немає або хост відключився.
     */
    bool isCardReaderConnected() const;

    /**
     * @brief Перевіряє, чи мав FAT32-том прапор некоректного відмонтування (dirty bit).
     *
     * @return true, якщо dirty bit було виявлено; false інакше.
     */
    bool isCardReaderVolumeDirty() const;

    /**
     * @brief Повторно перечитує dirty bit FAT32 з SD-карти після безпечного вилучення диска хостом.
     *
     * @return Актуальний стан dirty bit (true, якщо прапор досі встановлений).
     */
    bool refreshCardReaderVolumeDirty();

    /** @brief Внутрішні диспетчери для FatFs diskio (MSC Host). */
    DSTATUS __mscDiskStatus(uint8_t pdrv) const;
    DRESULT __mscDiskRead(uint8_t pdrv, uint8_t* buff, uint32_t sector, unsigned count);
    DRESULT __mscDiskWrite(uint8_t pdrv, const uint8_t* buff, uint32_t sector, unsigned count);
    DRESULT __mscDiskIoctl(uint8_t pdrv, uint8_t cmd, void* buff);

    /** @brief Внутрішні диспетчери для TinyUSB MSC (Card Reader). */
    const uint16_t* __mscDevGetStringDesc(uint8_t index);
    bool __mscDevIsUnitReady() const;
    void __mscDevGetCapacity(uint32_t* block_count, uint16_t* block_size) const;
    bool __mscDevStartStop(bool start, bool load_eject);
    int32_t __mscDevRead10(uint32_t lba, uint32_t offset, void* buffer, uint32_t bufsize);
    int32_t __mscDevWrite10(uint32_t lba, uint32_t offset, uint8_t* buffer, uint32_t bufsize);

  private:
    bool ensureHostStartedUnlocked();
    void stopHostIfUnusedUnlocked();
    void stopHostUnlocked();
    static void onHostMscUnmounted(const char* path, void* arg);
    static bool cardReadSectors(uint32_t lba, uint8_t* buffer, uint32_t count, void* ctx);
    static bool cardWriteSectors(uint32_t lba, const uint8_t* buffer, uint32_t count, void* ctx);
    void releaseSerialJtagPhyUnlocked();
    void restoreSerialJtagPhyUnlocked();

    UsbHostCore::KeyboardCallback _keyboard_cb{nullptr};
    void* _keyboard_arg{nullptr};
    UsbHostCore* _host{nullptr};
    UsbMscDevice* _msc_device{nullptr};
    SemaphoreHandle_t _mutex{nullptr};
#if defined(SOC_USB_SERIAL_JTAG_SUPPORTED) && SOC_USB_SERIAL_JTAG_SUPPORTED && !defined(CONFIG_IDF_TARGET_ESP32P4)
    usb_phy_handle_t _jtag_phy{nullptr};
#endif
    UsbKeyboardLayout _keyboard_layout{USB_KEYBOARD_LAYOUT_EN_US};
    Mode _mode{Mode::OFF};
    bool _hid_active{false};
    bool _msc_host_active{false};
    bool _card_volume_dirty{false};
  };

  /**
   * @brief Глобальний менеджер USB-OTG (Host HID/MSC та Card Reader).
   */
  extern UsbManager _usb;
}  // namespace pixeler

#endif  // #ifndef CONFIG_IDF_TARGET_ESP32
