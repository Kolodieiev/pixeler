#pragma once

#include <sdkconfig.h>

#ifndef CONFIG_IDF_TARGET_ESP32

#include <diskio_impl.h>
#include <ff.h>

#include <functional>

#include "driver/usb/UsbTypes.h"

namespace pixeler
{
  class UsbHostCore
  {
  public:
    using DeviceCallback = std::function<void(const UsbDeviceInfo&, void*)>;
    using KeyboardCallback = std::function<void(const UsbKeyboardEvent&, void*)>;
    using MouseCallback = std::function<void(const UsbMouseEvent&, void*)>;
    using MscStateCallback = std::function<void(const char*, void*)>;

    static constexpr uint8_t ANY_ADDRESS = 0xFF;
    static constexpr size_t MAX_DEVICES = 4;
    static constexpr size_t MAX_INTERFACES = 4;
    static constexpr size_t MAX_ENDPOINTS = 6;
    static constexpr uint32_t MSC_DEFAULT_TIMEOUT_MS = 5000;

    UsbHostCore();
    ~UsbHostCore();
    UsbHostCore(const UsbHostCore&) = delete;
    UsbHostCore& operator=(const UsbHostCore&) = delete;

    /**
     * @brief Ініціалізує USB Host стек і запускає задачі обробки подій.
     *
     * @param config Параметри задач і порту USB Host.
     * @return true, якщо USB Host готовий до роботи; false у разі помилки.
     */
    bool begin(const UsbHostConfig& config = UsbHostConfig());

    /**
     * @brief Штатно зупиняє USB Host, відмонтовує MSC та повертає USB PHY для прошивки.
     */
    void end();

    /**
     * @brief Перевіряє готовність USB Host.
     *
     * @return true, якщо USB Host активний; false інакше.
     */
    bool isReady() const;

    /**
     * @brief Встановлює обробник підключення USB-пристрою.
     *
     * @param callback Обробник події або nullptr.
     * @param arg Користувацький аргумент.
     */
    void onDeviceConnected(DeviceCallback callback, void* arg = nullptr);

    /**
     * @brief Встановлює обробник відключення USB-пристрою.
     *
     * @param callback Обробник події або nullptr.
     * @param arg Користувацький аргумент.
     */
    void onDeviceDisconnected(DeviceCallback callback, void* arg = nullptr);

    /**
     * @brief Встановлює обробник подій USB-клавіатури.
     *
     * @param callback Обробник події або nullptr.
     * @param arg Користувацький аргумент.
     */
    void onKeyboard(KeyboardCallback callback, void* arg = nullptr);

    /**
     * @brief Встановлює обробник подій USB-миші.
     *
     * @param callback Обробник події або nullptr.
     * @param arg Користувацький аргумент.
     */
    void onMouse(MouseCallback callback, void* arg = nullptr);

    /**
     * @brief Встановлює обробник примусового або штатного відмонтування USB MSC.
     *
     * @param callback Обробник події або nullptr.
     * @param arg Користувацький аргумент.
     */
    void onMscUnmounted(MscStateCallback callback, void* arg = nullptr);

    /**
     * @brief Встановлює активну розкладку клавіатури.
     *
     * @param layout Розкладка (EN_US або UK_UA).
     */
    void setKeyboardLayout(UsbKeyboardLayout layout);

    /**
     * @brief Повертає активну розкладку клавіатури.
     *
     * @return Активна розкладка.
     */
    UsbKeyboardLayout getKeyboardLayout() const;

    /**
     * @brief Надсилає HID-репорт на пристрій (наприклад, стан LED клавіатури).
     *
     * @param interface_number Номер інтерфейсу HID.
     * @param report_type Тип репорту (Input/Output/Feature).
     * @param report_id Ідентифікатор репорту (0 для boot-протоколу).
     * @param data Буфер даних репорту.
     * @param length Довжина даних.
     * @param address Адреса пристрою або ANY_ADDRESS.
     * @return true, якщо передачу поставлено в чергу; false інакше.
     */
    bool sendHidReport(uint8_t interface_number,
                       uint8_t report_type,
                       uint8_t report_id,
                       const uint8_t* data,
                       size_t length,
                       uint8_t address = ANY_ADDRESS);

    /**
     * @brief Встановлює стан індикаторів (Num/Caps/Scroll Lock) клавіатури.
     *
     * @param num_lock Стан Num Lock.
     * @param caps_lock Стан Caps Lock.
     * @param scroll_lock Стан Scroll Lock.
     * @param address Адреса пристрою або ANY_ADDRESS.
     * @return true у разі успішного запиту; false інакше.
     */
    bool setKeyboardLeds(bool num_lock,
                         bool caps_lock,
                         bool scroll_lock,
                         uint8_t address = ANY_ADDRESS);

    /**
     * @brief Перевіряє, чи підключений хоча б один пристрій USB Mass Storage.
     *
     * @param address Адреса пристрою або ANY_ADDRESS.
     * @return true, якщо MSC-пристрій доступний; false інакше.
     */
    bool mscReady(uint8_t address = ANY_ADDRESS) const;

    /**
     * @brief Повертає параметри блочного пристрою USB MSC (кількість та розмір секторів).
     *
     * @param[out] info Інформація про блочний пристрій.
     * @param address Адреса пристрою або ANY_ADDRESS.
     * @param timeout_ms Таймаут SCSI-команд у мс.
     * @return true у разі успіху; false інакше.
     */
    bool mscGetBlockDeviceInfo(UsbMscBlockInfo& info,
                               uint8_t address = ANY_ADDRESS,
                               uint32_t timeout_ms = MSC_DEFAULT_TIMEOUT_MS);

    /**
     * @brief Очікує готовності USB MSC-пристрою до обміну даними (SCSI TEST UNIT READY).
     *
     * @param address Адреса пристрою або ANY_ADDRESS.
     * @param ready_timeout_ms Загальний таймаут очікування в мс.
     * @param command_timeout_ms Таймаут однієї команди в мс.
     * @return true, якщо пристрій готовий; false інакше.
     */
    bool mscWaitReady(uint8_t address = ANY_ADDRESS,
                      uint32_t ready_timeout_ms = MSC_DEFAULT_TIMEOUT_MS,
                      uint32_t command_timeout_ms = MSC_DEFAULT_TIMEOUT_MS);

    /**
     * @brief Читає послідовні блоки з USB MSC-пристрою.
     *
     * @param lba Початковий номер блоку.
     * @param[out] data Буфер призначення.
     * @param block_count Кількість блоків.
     * @param address Адреса пристрою або ANY_ADDRESS.
     * @param timeout_ms Таймаут у мс.
     * @return true у разі успіху; false інакше.
     */
    bool mscReadBlocks(uint64_t lba,
                       uint8_t* data,
                       uint32_t block_count,
                       uint8_t address = ANY_ADDRESS,
                       uint32_t timeout_ms = MSC_DEFAULT_TIMEOUT_MS);

    /**
     * @brief Записує послідовні блоки на USB MSC-пристрій.
     *
     * @param lba Початковий номер блоку.
     * @param data Буфер джерела.
     * @param block_count Кількість блоків.
     * @param address Адреса пристрою або ANY_ADDRESS.
     * @param timeout_ms Таймаут у мс.
     * @return true у разі успіху; false інакше.
     */
    bool mscWriteBlocks(uint64_t lba,
                        const uint8_t* data,
                        uint32_t block_count,
                        uint8_t address = ANY_ADDRESS,
                        uint32_t timeout_ms = MSC_DEFAULT_TIMEOUT_MS);

    /**
     * @brief Синхронізує кеш запису USB MSC-пристрою (SCSI SYNCHRONIZE CACHE).
     *
     * @param address Адреса пристрою або ANY_ADDRESS.
     * @param timeout_ms Таймаут у мс.
     * @return true у разі успіху; false інакше.
     */
    bool mscSynchronizeCache(uint8_t address = ANY_ADDRESS,
                             uint32_t timeout_ms = MSC_DEFAULT_TIMEOUT_MS);

    /**
     * @brief Монтує FATFS на підключеному USB MSC-пристрої в точку VFS.
     *
     * @param base_path Точка монтування VFS (наприклад, "/usb").
     * @param address Адреса пристрою або ANY_ADDRESS.
     * @param lun Номер логічного диска (LUN).
     * @param max_files Максимальна кількість одночасно відкритих файлів.
     * @param timeout_ms Таймаут операцій у мс.
     * @return true після успішного монтування; false інакше.
     */
    bool mscMount(const char* base_path = "/usb",
                  uint8_t address = ANY_ADDRESS,
                  uint8_t lun = 0,
                  uint8_t max_files = 4,
                  uint32_t timeout_ms = MSC_DEFAULT_TIMEOUT_MS);

    /**
     * @brief Безпечно синхронізує кеш та відмонтовує FATFS USB MSC.
     *
     * @param base_path Точка монтування VFS (наприклад, "/usb").
     * @return true у разі успіху; false інакше.
     */
    bool mscUnmount(const char* base_path = "/usb");

    /**
     * @brief Перевіряє, чи змонтовано USB MSC у вказану точку.
     *
     * @param base_path Точка монтування VFS.
     * @return true, якщо змонтовано; false інакше.
     */
    bool mscMounted(const char* base_path = "/usb") const;

    /**
     * @brief Повертає останній код помилки ESP-IDF.
     *
     * @return Код esp_err_t.
     */
    esp_err_t lastError() const;

    /**
     * @brief Повертає текстову назву останньої помилки ESP-IDF.
     *
     * @return Назва помилки.
     */
    const char* lastErrorName() const;

    /** @brief Внутрішні обробники FatFs diskio (викликаються через UsbManager). */
    DSTATUS __mscDiskStatus(uint8_t pdrv) const;
    DRESULT __mscDiskRead(uint8_t pdrv, uint8_t* buff, uint32_t sector, unsigned count);
    DRESULT __mscDiskWrite(uint8_t pdrv, const uint8_t* buff, uint32_t sector, unsigned count);
    DRESULT __mscDiskIoctl(uint8_t pdrv, uint8_t cmd, void* buff);

  private:
    struct EndpointState
    {
      usb_device_handle_t device_handle{nullptr};
      usb_transfer_t* transfer{nullptr};
      uint8_t last_keyboard_report[8]{};
      uint8_t device_index{0xFF};
      uint8_t device_address{0};
      uint8_t address{0};
      uint8_t interface_number{0};
      uint8_t interface_class{0};
      uint8_t interface_sub_class{0};
      uint8_t interface_protocol{0};
      uint8_t last_mouse_buttons{0};
      bool in_use{false};
      bool transfer_submitted{false};
      bool resubmit_after_led{false};
      bool keyboard_report_ready{false};
    };

    struct DeviceState
    {
      uint64_t msc_block_count64{0};
      usb_device_handle_t handle{nullptr};
      UsbDeviceInfo info;
      String manufacturer;
      String product;
      String serial;
      uint32_t keyboard_led_dirty_ms{0};
      uint32_t msc_tag{1};
      uint32_t msc_block_count{0};
      uint32_t msc_block_size{0};
      uint16_t msc_in_packet_size{0};
      uint16_t msc_out_packet_size{0};
      UsbMscSense msc_last_sense;
      uint8_t interfaces[MAX_INTERFACES]{};
      uint8_t interface_count{0};
      uint8_t keyboard_interface_number{0};
      uint8_t keyboard_led_last_sent{0};
      uint8_t hub_index{0};
      uint8_t msc_interface_number{0};
      uint8_t msc_in_ep{0};
      uint8_t msc_out_ep{0};
      uint8_t msc_max_lun{0};
      uint8_t msc_lun{0};
      bool in_use{false};
      bool is_hub{false};
      bool has_keyboard_interface{false};
      bool keyboard_num_lock{true};
      bool keyboard_caps_lock{false};
      bool keyboard_scroll_lock{false};
      bool keyboard_led_pending{false};
      bool keyboard_led_dirty{false};
      bool has_msc_interface{false};
      bool has_msc_in_ep{false};
      bool has_msc_out_ep{false};
      bool has_msc_last_sense{false};
      bool has_msc_max_lun{false};
      bool msc_sync_unsupported{false};
    };

    struct MscFatMount
    {
      uint64_t block_count{0};
      FATFS* fs{nullptr};
      uint32_t block_size{0};
      char base_path[16]{};
      char fat_drive[8]{};
      uint8_t address{0};
      uint8_t lun{0};
      uint8_t pdrv{FF_DRV_NOT_USED};
      bool in_use{false};
    };

    static void taskEntry(void* arg);
    static void clientTaskEntry(void* arg);
    static void clientEventCallback(const usb_host_client_event_msg_t* event_msg, void* arg);
    static void transferCallback(usb_transfer_t* transfer);
    static void controlTransferCallback(usb_transfer_t* transfer);
    static String usbString(const usb_str_desc_t* str_desc);

    void taskLoop();
    void clientTaskLoop();
    void handleClientEvent(const usb_host_client_event_msg_t* event_msg);
    void handleNewDevice(uint8_t address);
    void handleDeviceGone(usb_device_handle_t gone_handle);
    void scanHostDevices();
    void refreshDeviceTopology(DeviceState& device);
    void parseConfigDescriptor(DeviceState& device, const usb_config_desc_t* config_desc);
    void handleDescriptor(uint8_t descriptor_type, const uint8_t* data);
    void handleTransfer(usb_transfer_t* transfer);
    void handleKeyboard(EndpointState& endpoint,
                        const uint8_t* data,
                        size_t length,
                        const uint8_t* raw_data,
                        size_t raw_length);
    void handleMouse(EndpointState& endpoint, const uint8_t* data, size_t length);

    EndpointState* findEndpoint(usb_device_handle_t device_handle, uint8_t endpoint_address);
    EndpointState* allocateEndpoint(DeviceState& device);
    DeviceState* allocateDevice();
    DeviceState* findDevice(uint8_t address);
    const DeviceState* findDevice(uint8_t address) const;
    DeviceState* findDeviceByHandle(usb_device_handle_t handle);
    DeviceState* findKeyboardDevice(uint8_t address);
    const DeviceState* findKeyboardDevice(uint8_t address) const;
    DeviceState* findMscDevice(uint8_t address);
    const DeviceState* findMscDevice(uint8_t address) const;

    bool mscCommand(DeviceState& device,
                    const uint8_t* command,
                    uint8_t command_length,
                    uint8_t* data,
                    size_t data_length,
                    bool data_in,
                    uint32_t timeout_ms);
    bool mscClearEndpointStall(DeviceState& device, uint8_t ep_addr, uint32_t timeout_ms);
    bool mscResetRecovery(DeviceState& device, uint32_t timeout_ms);
    bool mscMaxLun(uint8_t& max_lun, uint8_t address, uint32_t timeout_ms);
    bool mscSelectLun(uint8_t lun, uint8_t address, uint32_t timeout_ms);
    bool mscRequestSense(UsbMscSense& sense, uint8_t address, uint32_t timeout_ms);
    bool mscTestUnitReady(uint8_t address, uint32_t timeout_ms);
    bool mscCapacity64(uint64_t& block_count, uint32_t& block_size, uint8_t address, uint32_t timeout_ms);
    void mscUnmountAddress(uint8_t address);

    void releaseEndpoints(DeviceState& device, bool clear_endpoints);
    void releaseAllEndpoints(bool clear_endpoints);
    void releaseInterfaces(DeviceState& device);
    bool submitInputTransfer(EndpointState& endpoint);
    bool submitSetInterface(DeviceState& device, uint8_t interface_number, uint8_t alternate_setting);
    void submitPendingTransfers(usb_device_handle_t device_handle, uint8_t interface_number);
    bool sendKeyboardLedReport(DeviceState& device, uint8_t leds);
    void setLastError(esp_err_t err);

    DeviceCallback _device_connected_cb{nullptr};
    void* _device_connected_arg{nullptr};
    DeviceCallback _device_disconnected_cb{nullptr};
    void* _device_disconnected_arg{nullptr};
    KeyboardCallback _keyboard_cb{nullptr};
    void* _keyboard_arg{nullptr};
    MouseCallback _mouse_cb{nullptr};
    void* _mouse_arg{nullptr};
    MscStateCallback _msc_unmounted_cb{nullptr};
    void* _msc_unmounted_arg{nullptr};

    DeviceState _devices[MAX_DEVICES];
    EndpointState _endpoints[MAX_ENDPOINTS];
    MscFatMount _msc_mount;
    UsbHostConfig _config;
    SemaphoreHandle_t _msc_mutex{nullptr};
    TaskHandle_t _task_handle{nullptr};
    TaskHandle_t _client_task_handle{nullptr};
    usb_host_client_handle_t _client_handle{nullptr};
    DeviceState* _current_device{nullptr};
    esp_err_t _last_error{ESP_OK};
    esp_err_t _current_claim_result{ESP_OK};
    uint32_t _last_scan_ms{0};
    UsbKeyboardLayout _keyboard_layout{USB_KEYBOARD_LAYOUT_EN_US};
    uint8_t _next_hub_index{1};
    uint8_t _current_intf_number{0};
    uint8_t _current_intf_alternate{0};
    uint8_t _current_intf_class{0};
    uint8_t _current_intf_sub_class{0};
    uint8_t _current_intf_protocol{0};
    volatile bool _running{false};
    volatile bool _ready{false};
  };
}  // namespace pixeler

#endif  // #ifndef CONFIG_IDF_TARGET_ESP32
