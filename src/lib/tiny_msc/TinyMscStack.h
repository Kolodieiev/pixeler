#pragma once

#include <sdkconfig.h>

#ifndef CONFIG_IDF_TARGET_ESP32

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <soc/soc_caps.h>

#include <cstdint>

namespace pixeler
{
  /**
   * @brief Мінімальний стек USB Mass Storage Device (BOT + SCSI) поверх апаратного DCD (DWC2).
   * Не лінкує usbd/usbh та невикористовувані класи TinyUSB; усі буфери виділяються
   * динамічно під час begin() і повністю звільняються в end().
   */
  class TinyMscStack
  {
  public:
    struct Callbacks
    {
      bool (*is_unit_ready)(void* ctx){nullptr};
      void (*get_capacity)(uint32_t* block_count, uint16_t* block_size, void* ctx){nullptr};
      bool (*on_start_stop)(bool start, bool load_eject, void* ctx){nullptr};
      bool (*read_sectors)(uint32_t lba, uint8_t* buffer, uint32_t count, void* ctx){nullptr};
      bool (*write_sectors)(uint32_t lba, const uint8_t* buffer, uint32_t count, void* ctx){nullptr};
      void* ctx{nullptr};
    };

    TinyMscStack() = default;
    ~TinyMscStack();
    TinyMscStack(const TinyMscStack&) = delete;
    TinyMscStack& operator=(const TinyMscStack&) = delete;

    /**
     * @brief Ініціалізує буфери, DCD-контролер та підключає USB-пристрій до шини.
     *
     * @param callbacks Колбеки блочного пристрою.
     * @return true, якщо стек успішно запущено; false у разі помилки.
     */
    bool begin(const Callbacks& callbacks);

    /**
     * @brief Відключає USB-пристрій, деініціалізує DCD та звільняє всі динамічні буфери.
     */
    void end();

    /**
     * @brief Обробляє події DCD із черги в межах заданого таймауту.
     *
     * @param timeout_ms Максимальний час очікування нової події в мілісекундах.
     */
    void processEvents(uint32_t timeout_ms);

    /**
     * @brief Перевіряє, чи змонтований USB-пристрій хостом і чи активна шина.
     *
     * @return true, якщо пристрій сконфігурований і не перебуває в suspend; false інакше.
     */
    bool isConnected() const;

    /**
     * @brief Внутрішній обробник подій від апаратного DCD (викликається з dcd_event_handler).
     *
     * @param event Вказівник на структуру dcd_event_t.
     * @param in_isr true, якщо виклик відбувся з контексту переривання.
     */
    void __onDcdEvent(const void* event, bool in_isr);

    /** @brief Внутрішні методи блокування для dcd_dwc2 (викликаються з usbd_spin_lock/unlock). */
    void __spinLock(bool in_isr);
    void __spinUnlock(bool in_isr);

  private:
    enum class CtrlStage : uint8_t
    {
      IDLE = 0,
      DATA_IN,
      STATUS_OUT,
      STATUS_IN
    };

    enum class MscStage : uint8_t
    {
      CMD = 0,
      DATA_IN,
      DATA_OUT,
      STATUS,
      WAIT_CLEAR_STALL
    };

    void handleSetup(const void* setup_ptr);
    void handleEp0Complete(uint8_t ep_addr, uint32_t xferred);
    void handleMscComplete(uint8_t ep_addr, uint32_t xferred);
    void handleBulkOutCmd(uint32_t xferred);
    void dispatchScsi();
    void startRead10();
    void startWrite10();
    void sendCsw();
    void failCommand(uint8_t sense_key, uint8_t asc, uint8_t ascq);
    void armCbwReceive();
    void resetMscState();
    void ep0Send(const uint8_t* data, uint16_t len, uint16_t req_len);
    void ep0SendStatusIn();
    void ep0Stall();
    void setSense(uint8_t key, uint8_t asc, uint8_t ascq);

    Callbacks _cb;
    portMUX_TYPE _spinlock = portMUX_INITIALIZER_UNLOCKED;
    QueueHandle_t _event_queue{nullptr};
    uint8_t* _msc_buf{nullptr};
    uint8_t* _ep0_buf{nullptr};
    const uint8_t* _ctrl_data{nullptr};
    uint32_t _cbw_tag{0};
    uint32_t _cbw_total_bytes{0};
    uint32_t _csw_residue{0};
    uint32_t _rw_lba{0};
    uint32_t _rw_remaining_bytes{0};
    uint32_t _sector_size{512};
    uint16_t _ep_mps{64};
    uint16_t _ctrl_remaining{0};
    uint16_t _ctrl_total_len{0};
    uint16_t _ctrl_req_len{0};
    uint8_t _cbw_dir{0};
    uint8_t _cbw_cmd_len{0};
    uint8_t _cbw_cmd[16]{};
    uint8_t _csw_status{0};
    uint8_t _sense_key{0};
    uint8_t _sense_asc{0};
    uint8_t _sense_ascq{0};
    uint8_t _config_num{0};
    CtrlStage _ctrl_stage{CtrlStage::IDLE};
    MscStage _msc_stage{MscStage::CMD};
    bool _ep_in_stalled{false};
    bool _ep_out_stalled{false};
    bool _need_bot_reset{false};
    bool _inited{false};
    volatile bool _mounted{false};
    volatile bool _suspended{false};
  };
}  // namespace pixeler

#endif  // #ifndef CONFIG_IDF_TARGET_ESP32
