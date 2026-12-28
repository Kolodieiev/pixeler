#include "TinyMscStack.h"

#ifndef CONFIG_IDF_TARGET_ESP32

#include <esp_heap_caps.h>

#include <cstring>

#include "manager/UsbManager.h"

#if defined(SOC_USB_OTG_SUPPORTED) && SOC_USB_OTG_SUPPORTED && __has_include(<device/dcd.h>) && \
    (!defined(ARDUINO_USB_MODE) || (ARDUINO_USB_MODE == 1))
#include <class/msc/msc.h>
#include <device/dcd.h>
#define PIXELER_TINY_MSC_ENABLED 1
#endif

static constexpr uint8_t MSC_EP_OUT = 0x01;
static constexpr uint8_t MSC_EP_IN = 0x81;
static constexpr uint8_t EP0_OUT = 0x00;
static constexpr uint8_t EP0_IN = 0x80;
static constexpr uint16_t EP0_MPS = 64;
static constexpr size_t MSC_BUF_SIZE = 4096;
static constexpr size_t EP0_BUF_SIZE = 64;
static constexpr size_t DMA_BUF_ALIGN = 64;
static constexpr UBaseType_t DCD_EVENT_QUEUE_LEN = 32;

static constexpr uint8_t SCSI_CMD_MODE_SENSE_10 = 0x5A;
static constexpr uint8_t SCSI_CMD_SYNCHRONIZE_CACHE_10 = 0x35;

#if defined(PIXELER_TINY_MSC_ENABLED)

static const tusb_desc_device_t MSC_DEVICE_DESC = {
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0200,
    .bDeviceClass = 0x00,
    .bDeviceSubClass = 0x00,
    .bDeviceProtocol = 0x00,
    .bMaxPacketSize0 = EP0_MPS,
    .idVendor = 0x303A,
    .idProduct = 0x4004,
    .bcdDevice = 0x0100,
    .iManufacturer = 0x01,
    .iProduct = 0x02,
    .iSerialNumber = 0x03,
    .bNumConfigurations = 0x01,
};

static const char* const MSC_STRING_DESCS[] = {
    "",
    "Pixeler",
    "Pixeler Card Reader",
    "00000001",
};

static constexpr char SCSI_VID[8] = {'P', 'i', 'x', 'e', 'l', 'e', 'r', ' '};
static constexpr char SCSI_PID[16] = {'S', 'D', ' ', 'C', 'a', 'r', 'd', ' ', 'R', 'e', 'a', 'd', 'e', 'r', ' ', ' '};
static constexpr char SCSI_REV[4] = {'1', '.', '0', ' '};

static inline uint32_t readBe32(const uint8_t* p)
{
  return (static_cast<uint32_t>(p[0]) << 24) |
      (static_cast<uint32_t>(p[1]) << 16) |
      (static_cast<uint32_t>(p[2]) << 8) |
      static_cast<uint32_t>(p[3]);
}

static inline uint16_t readBe16(const uint8_t* p)
{
  return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | p[1]);
}

static inline void writeBe32(uint8_t* p, uint32_t val)
{
  p[0] = static_cast<uint8_t>(val >> 24);
  p[1] = static_cast<uint8_t>(val >> 16);
  p[2] = static_cast<uint8_t>(val >> 8);
  p[3] = static_cast<uint8_t>(val);
}

static inline uint16_t minU16(uint16_t a, uint16_t b)
{
  return a < b ? a : b;
}

static inline uint32_t minU32(uint32_t a, uint32_t b)
{
  return a < b ? a : b;
}

extern "C" void dcd_event_handler(dcd_event_t const* event, bool in_isr)
{
  pixeler::_usb.__mscDevOnDcdEvent(event, in_isr);
}

extern "C" void usbd_spin_lock(bool in_isr)
{
  pixeler::_usb.__mscDevSpinLock(in_isr);
}

extern "C" void usbd_spin_unlock(bool in_isr)
{
  pixeler::_usb.__mscDevSpinUnlock(in_isr);
}

extern "C" void hcd_int_handler(uint8_t rhport, bool in_isr)
{
  (void)rhport;
  (void)in_isr;
}

#endif  // PIXELER_TINY_MSC_ENABLED

namespace pixeler
{
  TinyMscStack::~TinyMscStack()
  {
    end();
  }

  bool TinyMscStack::begin(const Callbacks& callbacks)
  {
#if defined(PIXELER_TINY_MSC_ENABLED)
    if (_inited)
      return true;

    if (!callbacks.read_sectors || !callbacks.write_sectors || !callbacks.get_capacity)
      return false;

    _cb = callbacks;
    _event_queue = xQueueCreate(DCD_EVENT_QUEUE_LEN, sizeof(dcd_event_t));
    _msc_buf = static_cast<uint8_t*>(heap_caps_aligned_alloc(DMA_BUF_ALIGN, MSC_BUF_SIZE, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    _ep0_buf = static_cast<uint8_t*>(heap_caps_aligned_alloc(DMA_BUF_ALIGN, EP0_BUF_SIZE, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));

    if (!_event_queue || !_msc_buf || !_ep0_buf)
    {
      log_e("TinyMscStack: не вдалося виділити динамічні буфери");
      end();
      return false;
    }

    _config_num = 0;
    _ep_mps = 64;
    _mounted = false;
    _suspended = false;
    _ctrl_stage = CtrlStage::IDLE;
    resetMscState();

    const tusb_rhport_init_t dev_init = {
        .role = TUSB_ROLE_DEVICE,
        .speed = TUSB_SPEED_AUTO};
    if (!dcd_init(0, &dev_init))
    {
      log_e("TinyMscStack: dcd_init(0) failed");
      end();
      return false;
    }

    _inited = true;
    dcd_int_enable(0);
    dcd_connect(0);
    return true;
#else
    (void)callbacks;
    log_e("TinyMscStack: DCD недоступний у поточній збірці");
    return false;
#endif
  }

  void TinyMscStack::end()
  {
#if defined(PIXELER_TINY_MSC_ENABLED)
    if (_inited)
    {
      dcd_disconnect(0);
      delay(50);
      dcd_int_disable(0);
      dcd_deinit(0);
      _inited = false;
    }

    QueueHandle_t q = _event_queue;
    _event_queue = nullptr;
    if (q)
      vQueueDelete(q);

    if (_msc_buf)
    {
      heap_caps_free(_msc_buf);
      _msc_buf = nullptr;
    }

    if (_ep0_buf)
    {
      heap_caps_free(_ep0_buf);
      _ep0_buf = nullptr;
    }

    _mounted = false;
    _suspended = false;
    _config_num = 0;
    _cb = Callbacks{};
#endif
  }

  bool TinyMscStack::isConnected() const
  {
    return _inited && _mounted && !_suspended;
  }

  void TinyMscStack::__spinLock(bool in_isr)
  {
    if (in_isr)
      portENTER_CRITICAL_ISR(&_spinlock);
    else
      portENTER_CRITICAL(&_spinlock);
  }

  void TinyMscStack::__spinUnlock(bool in_isr)
  {
    if (in_isr)
      portEXIT_CRITICAL_ISR(&_spinlock);
    else
      portEXIT_CRITICAL(&_spinlock);
  }

  void TinyMscStack::__onDcdEvent(const void* event_ptr, bool in_isr)
  {
#if defined(PIXELER_TINY_MSC_ENABLED)
    QueueHandle_t q = _event_queue;
    if (!q || !event_ptr)
      return;

    if (in_isr)
    {
      BaseType_t woken = pdFALSE;
      xQueueSendFromISR(q, event_ptr, &woken);
      if (woken == pdTRUE)
        portYIELD_FROM_ISR();
    }
    else
    {
      xQueueSend(q, event_ptr, 0);
    }
#else
    (void)event_ptr;
    (void)in_isr;
#endif
  }

  void TinyMscStack::processEvents(uint32_t timeout_ms)
  {
#if defined(PIXELER_TINY_MSC_ENABLED)
    if (!_event_queue)
      return;

    dcd_event_t event;
    if (xQueueReceive(_event_queue, &event, pdMS_TO_TICKS(timeout_ms)) != pdTRUE)
      return;

    switch (event.event_id)
    {
      case DCD_EVENT_BUS_RESET_START:
      case DCD_EVENT_BUS_RESET_END:
        _config_num = 0;
        _mounted = false;
        _suspended = false;
        _ctrl_stage = CtrlStage::IDLE;
        if (event.event_id == DCD_EVENT_BUS_RESET_END)
          _ep_mps = (event.bus_reset.speed == TUSB_SPEED_HIGH) ? 512 : 64;
        resetMscState();
        break;

      case DCD_EVENT_UNPLUGGED:
        _config_num = 0;
        _mounted = false;
        _suspended = false;
        _ctrl_stage = CtrlStage::IDLE;
        resetMscState();
        break;

      case DCD_EVENT_SUSPEND:
        _suspended = true;
        break;

      case DCD_EVENT_RESUME:
        _suspended = false;
        break;

      case DCD_EVENT_SETUP_RECEIVED:
        handleSetup(&event.setup_received);
        break;

      case DCD_EVENT_XFER_COMPLETE:
      {
        const uint8_t ep = event.xfer_complete.ep_addr;
        if (ep == EP0_OUT || ep == EP0_IN)
          handleEp0Complete(ep, event.xfer_complete.len);
        else if (ep == MSC_EP_OUT || ep == MSC_EP_IN)
          handleMscComplete(ep, event.xfer_complete.len);
        break;
      }

      default:
        break;
    }
#else
    (void)timeout_ms;
#endif
  }

  void TinyMscStack::resetMscState()
  {
    _msc_stage = MscStage::CMD;
    _ep_in_stalled = false;
    _ep_out_stalled = false;
    _need_bot_reset = false;
    _rw_remaining_bytes = 0;
    setSense(0, 0, 0);
  }

  void TinyMscStack::setSense(uint8_t key, uint8_t asc, uint8_t ascq)
  {
    _sense_key = key;
    _sense_asc = asc;
    _sense_ascq = ascq;
  }

  void TinyMscStack::ep0Stall()
  {
#if defined(PIXELER_TINY_MSC_ENABLED)
    _ctrl_stage = CtrlStage::IDLE;
    dcd_edpt_stall(0, EP0_IN);
    dcd_edpt_stall(0, EP0_OUT);
#endif
  }

  void TinyMscStack::ep0SendStatusIn()
  {
#if defined(PIXELER_TINY_MSC_ENABLED)
    _ctrl_stage = CtrlStage::STATUS_IN;
    dcd_edpt_xfer(0, EP0_IN, nullptr, 0, false);
#endif
  }

  void TinyMscStack::ep0Send(const uint8_t* data, uint16_t len, uint16_t req_len)
  {
#if defined(PIXELER_TINY_MSC_ENABLED)
    const uint16_t send_len = minU16(len, req_len);
    _ctrl_data = data;
    _ctrl_total_len = send_len;
    _ctrl_remaining = send_len;
    _ctrl_req_len = req_len;

    if (send_len == 0)
    {
      ep0SendStatusIn();
      return;
    }

    _ctrl_stage = CtrlStage::DATA_IN;
    const uint16_t chunk = minU16(send_len, EP0_MPS);
    memcpy(_ep0_buf, data, chunk);
    _ctrl_data += chunk;
    _ctrl_remaining -= chunk;
    dcd_edpt_xfer(0, EP0_IN, _ep0_buf, chunk, false);
#else
    (void)data;
    (void)len;
    (void)req_len;
#endif
  }

  void TinyMscStack::handleSetup(const void* setup_ptr)
  {
#if defined(PIXELER_TINY_MSC_ENABLED)
    const tusb_control_request_t& req = *static_cast<const tusb_control_request_t*>(setup_ptr);
    _ctrl_stage = CtrlStage::IDLE;

    // Class-specific MSC requests on Interface 0
    if (req.bmRequestType_bit.type == TUSB_REQ_TYPE_CLASS &&
        req.bmRequestType_bit.recipient == TUSB_REQ_RCPT_INTERFACE &&
        req.wIndex == 0)
    {
      if (req.bRequest == MSC_REQ_GET_MAX_LUN &&
          req.bmRequestType_bit.direction == TUSB_DIR_IN &&
          req.wValue == 0 && req.wLength == 1)
      {
        const uint8_t max_lun = 0;
        ep0Send(&max_lun, 1, 1);
        return;
      }

      if (req.bRequest == MSC_REQ_RESET &&
          req.bmRequestType_bit.direction == TUSB_DIR_OUT &&
          req.wValue == 0 && req.wLength == 0)
      {
        _need_bot_reset = false;
        _rw_remaining_bytes = 0;
        const bool was_cmd = (_msc_stage == MscStage::CMD);
        _msc_stage = MscStage::CMD;
        if (!was_cmd && !_ep_out_stalled)
          armCbwReceive();
        ep0SendStatusIn();
        return;
      }

      ep0Stall();
      return;
    }

    if (req.bmRequestType_bit.type != TUSB_REQ_TYPE_STANDARD)
    {
      ep0Stall();
      return;
    }

    switch (req.bRequest)
    {
      case TUSB_REQ_GET_STATUS:
      {
        uint16_t status = 0;
        if (req.bmRequestType_bit.recipient == TUSB_REQ_RCPT_ENDPOINT)
        {
          const uint8_t ep = static_cast<uint8_t>(req.wIndex & 0xFFu);
          if (ep == MSC_EP_IN && _ep_in_stalled)
            status = 1;
          else if (ep == MSC_EP_OUT && _ep_out_stalled)
            status = 1;
        }
        ep0Send(reinterpret_cast<const uint8_t*>(&status), sizeof(status), req.wLength);
        break;
      }

      case TUSB_REQ_CLEAR_FEATURE:
      {
        if (req.bmRequestType_bit.recipient == TUSB_REQ_RCPT_ENDPOINT && req.wValue == TUSB_REQ_FEATURE_EDPT_HALT)
        {
          const uint8_t ep = static_cast<uint8_t>(req.wIndex & 0xFFu);
          if (!_need_bot_reset)
          {
            const bool was_out_stalled = (ep == MSC_EP_OUT && _ep_out_stalled);
            dcd_edpt_clear_stall(0, ep);
            if (ep == MSC_EP_IN)
              _ep_in_stalled = false;
            else if (ep == MSC_EP_OUT)
              _ep_out_stalled = false;

            if (_msc_stage == MscStage::WAIT_CLEAR_STALL && !_ep_in_stalled && !_ep_out_stalled)
              sendCsw();
            else if (was_out_stalled && _msc_stage == MscStage::CMD)
              armCbwReceive();
          }
          ep0SendStatusIn();
        }
        else
        {
          ep0Stall();
        }
        break;
      }

      case TUSB_REQ_SET_FEATURE:
      {
        if (req.bmRequestType_bit.recipient == TUSB_REQ_RCPT_ENDPOINT && req.wValue == TUSB_REQ_FEATURE_EDPT_HALT)
        {
          const uint8_t ep = static_cast<uint8_t>(req.wIndex & 0xFFu);
          dcd_edpt_stall(0, ep);
          if (ep == MSC_EP_IN)
            _ep_in_stalled = true;
          else if (ep == MSC_EP_OUT)
            _ep_out_stalled = true;
          ep0SendStatusIn();
        }
        else
        {
          ep0Stall();
        }
        break;
      }

      case TUSB_REQ_SET_ADDRESS:
        _ctrl_stage = CtrlStage::STATUS_IN;
        dcd_set_address(0, static_cast<uint8_t>(req.wValue & 0x7Fu));
        break;

      case TUSB_REQ_GET_DESCRIPTOR:
      {
        const uint8_t desc_type = static_cast<uint8_t>(req.wValue >> 8);
        const uint8_t desc_idx = static_cast<uint8_t>(req.wValue & 0xFFu);

        if (desc_type == TUSB_DESC_DEVICE)
        {
          ep0Send(reinterpret_cast<const uint8_t*>(&MSC_DEVICE_DESC), sizeof(MSC_DEVICE_DESC), req.wLength);
        }
        else if (desc_type == TUSB_DESC_CONFIGURATION)
        {
          const uint8_t cfg_desc[32] = {
              // Configuration Descriptor (9)
              9, TUSB_DESC_CONFIGURATION, 32, 0, 1, 1, 0, 0x80, 50,
              // Interface Descriptor (9)
              9, TUSB_DESC_INTERFACE, 0, 0, 2, TUSB_CLASS_MSC, MSC_SUBCLASS_SCSI, MSC_PROTOCOL_BOT, 0,
              // Endpoint Bulk OUT (7)
              7, TUSB_DESC_ENDPOINT, MSC_EP_OUT, TUSB_XFER_BULK,
              static_cast<uint8_t>(_ep_mps & 0xFFu), static_cast<uint8_t>(_ep_mps >> 8), 0,
              // Endpoint Bulk IN (7)
              7, TUSB_DESC_ENDPOINT, MSC_EP_IN, TUSB_XFER_BULK,
              static_cast<uint8_t>(_ep_mps & 0xFFu), static_cast<uint8_t>(_ep_mps >> 8), 0};
          ep0Send(cfg_desc, sizeof(cfg_desc), req.wLength);
        }
        else if (desc_type == TUSB_DESC_STRING)
        {
          uint8_t str_buf[EP0_BUF_SIZE];
          uint8_t byte_len = 0;
          if (desc_idx == 0)
          {
            str_buf[0] = 4;
            str_buf[1] = TUSB_DESC_STRING;
            str_buf[2] = 0x09;
            str_buf[3] = 0x04;
            byte_len = 4;
          }
          else if (desc_idx < sizeof(MSC_STRING_DESCS) / sizeof(MSC_STRING_DESCS[0]))
          {
            const char* s = MSC_STRING_DESCS[desc_idx];
            uint8_t char_count = static_cast<uint8_t>(strlen(s));
            if (char_count > (EP0_BUF_SIZE - 2) / 2)
              char_count = (EP0_BUF_SIZE - 2) / 2;
            byte_len = static_cast<uint8_t>(2 + char_count * 2);
            str_buf[0] = byte_len;
            str_buf[1] = TUSB_DESC_STRING;
            for (uint8_t i = 0; i < char_count; ++i)
            {
              str_buf[2 + i * 2] = static_cast<uint8_t>(s[i]);
              str_buf[3 + i * 2] = 0;
            }
          }
          else
          {
            ep0Stall();
            break;
          }
          ep0Send(str_buf, byte_len, req.wLength);
        }
        else
        {
          ep0Stall();
        }
        break;
      }

      case TUSB_REQ_GET_CONFIGURATION:
        ep0Send(&_config_num, 1, req.wLength);
        break;

      case TUSB_REQ_SET_CONFIGURATION:
      {
        const uint8_t cfg = static_cast<uint8_t>(req.wValue & 0xFFu);
        if (cfg > 1)
        {
          ep0Stall();
          break;
        }

        dcd_edpt_close_all(0);
        _config_num = cfg;
        resetMscState();

        if (cfg == 1)
        {
          tusb_desc_endpoint_t ep_out{};
          ep_out.bLength = sizeof(tusb_desc_endpoint_t);
          ep_out.bDescriptorType = TUSB_DESC_ENDPOINT;
          ep_out.bEndpointAddress = MSC_EP_OUT;
          ep_out.bmAttributes.xfer = TUSB_XFER_BULK;
          ep_out.wMaxPacketSize = _ep_mps;

          tusb_desc_endpoint_t ep_in = ep_out;
          ep_in.bEndpointAddress = MSC_EP_IN;

          if (!dcd_edpt_open(0, &ep_out) || !dcd_edpt_open(0, &ep_in))
          {
            ep0Stall();
            break;
          }

          _mounted = true;
          _suspended = false;
          armCbwReceive();
        }
        else
        {
          _mounted = false;
        }

        ep0SendStatusIn();
        break;
      }

      case TUSB_REQ_GET_INTERFACE:
      {
        const uint8_t alt = 0;
        ep0Send(&alt, 1, req.wLength);
        break;
      }

      case TUSB_REQ_SET_INTERFACE:
        if (req.wValue == 0)
          ep0SendStatusIn();
        else
          ep0Stall();
        break;

      default:
        ep0Stall();
        break;
    }
#else
    (void)setup_ptr;
#endif
  }

  void TinyMscStack::handleEp0Complete(uint8_t ep_addr, uint32_t xferred)
  {
#if defined(PIXELER_TINY_MSC_ENABLED)
    (void)xferred;
    if (_ctrl_stage == CtrlStage::DATA_IN && ep_addr == EP0_IN)
    {
      if (_ctrl_remaining > 0)
      {
        const uint16_t chunk = minU16(_ctrl_remaining, EP0_MPS);
        memcpy(_ep0_buf, _ctrl_data, chunk);
        _ctrl_data += chunk;
        _ctrl_remaining -= chunk;
        dcd_edpt_xfer(0, EP0_IN, _ep0_buf, chunk, false);
      }
      else if (_ctrl_total_len < _ctrl_req_len && (_ctrl_total_len % EP0_MPS) == 0)
      {
        // ZLP to terminate short IN data stage aligned to EP0_MPS
        _ctrl_total_len = _ctrl_req_len;
        dcd_edpt_xfer(0, EP0_IN, nullptr, 0, false);
      }
      else
      {
        _ctrl_stage = CtrlStage::STATUS_OUT;
        dcd_edpt_xfer(0, EP0_OUT, nullptr, 0, false);
      }
    }
    else if ((_ctrl_stage == CtrlStage::STATUS_OUT && ep_addr == EP0_OUT) ||
             (_ctrl_stage == CtrlStage::STATUS_IN && ep_addr == EP0_IN))
    {
      _ctrl_stage = CtrlStage::IDLE;
    }
#else
    (void)ep_addr;
    (void)xferred;
#endif
  }

  void TinyMscStack::armCbwReceive()
  {
#if defined(PIXELER_TINY_MSC_ENABLED)
    _msc_stage = MscStage::CMD;
    dcd_edpt_xfer(0, MSC_EP_OUT, _msc_buf, sizeof(msc_cbw_t), false);
#endif
  }

  void TinyMscStack::sendCsw()
  {
#if defined(PIXELER_TINY_MSC_ENABLED)
    msc_csw_t csw{};
    csw.signature = MSC_CSW_SIGNATURE;
    csw.tag = _cbw_tag;
    csw.data_residue = _csw_residue;
    csw.status = _csw_status;
    memcpy(_msc_buf, &csw, sizeof(csw));
    _msc_stage = MscStage::STATUS;
    dcd_edpt_xfer(0, MSC_EP_IN, _msc_buf, sizeof(csw), false);
#endif
  }

  void TinyMscStack::failCommand(uint8_t sense_key, uint8_t asc, uint8_t ascq)
  {
#if defined(PIXELER_TINY_MSC_ENABLED)
    setSense(sense_key, asc, ascq);
    _csw_status = MSC_CSW_STATUS_FAILED;

    if (_csw_residue > 0)
    {
      _msc_stage = MscStage::WAIT_CLEAR_STALL;
      if (_cbw_dir & 0x80u)
      {
        _ep_in_stalled = true;
        dcd_edpt_stall(0, MSC_EP_IN);
      }
      else
      {
        _ep_out_stalled = true;
        dcd_edpt_stall(0, MSC_EP_OUT);
      }
    }
    else
    {
      sendCsw();
    }
#else
    (void)sense_key;
    (void)asc;
    (void)ascq;
#endif
  }

  void TinyMscStack::handleMscComplete(uint8_t ep_addr, uint32_t xferred)
  {
#if defined(PIXELER_TINY_MSC_ENABLED)
    switch (_msc_stage)
    {
      case MscStage::CMD:
        if (ep_addr == MSC_EP_OUT)
          handleBulkOutCmd(xferred);
        break;

      case MscStage::DATA_IN:
        if (ep_addr != MSC_EP_IN)
          break;

        if (xferred <= _csw_residue)
          _csw_residue -= xferred;
        else
          _csw_residue = 0;

        if (_rw_remaining_bytes > 0)
        {
          startRead10();
        }
        else if (_csw_residue > 0 && (xferred == 0 || (xferred % _ep_mps) == 0))
        {
          _msc_stage = MscStage::WAIT_CLEAR_STALL;
          _ep_in_stalled = true;
          dcd_edpt_stall(0, MSC_EP_IN);
        }
        else
        {
          sendCsw();
        }
        break;

      case MscStage::DATA_OUT:
      {
        if (ep_addr != MSC_EP_OUT)
          break;

        if (xferred <= _csw_residue)
          _csw_residue -= xferred;
        else
          _csw_residue = 0;

        const uint32_t sectors = xferred / _sector_size;
        if (sectors == 0 || (xferred % _sector_size) != 0 ||
            !_cb.write_sectors(_rw_lba, _msc_buf, sectors, _cb.ctx))
        {
          _rw_remaining_bytes = 0;
          failCommand(SCSI_SENSE_MEDIUM_ERROR, 0x0C, 0x00);
          break;
        }

        _rw_lba += sectors;
        if (xferred <= _rw_remaining_bytes)
          _rw_remaining_bytes -= xferred;
        else
          _rw_remaining_bytes = 0;

        if (_rw_remaining_bytes > 0)
          startWrite10();
        else
          sendCsw();
        break;
      }

      case MscStage::STATUS:
        if (ep_addr == MSC_EP_IN)
          armCbwReceive();
        break;

      default:
        break;
    }
#else
    (void)ep_addr;
    (void)xferred;
#endif
  }

  void TinyMscStack::handleBulkOutCmd(uint32_t xferred)
  {
#if defined(PIXELER_TINY_MSC_ENABLED)
    msc_cbw_t cbw{};
    if (xferred == sizeof(msc_cbw_t))
      memcpy(&cbw, _msc_buf, sizeof(msc_cbw_t));

    if (xferred != sizeof(msc_cbw_t) ||
        cbw.signature != MSC_CBW_SIGNATURE ||
        cbw.lun != 0 ||
        cbw.cmd_len < 1 || cbw.cmd_len > 16)
    {
      _need_bot_reset = true;
      _ep_in_stalled = true;
      _ep_out_stalled = true;
      dcd_edpt_stall(0, MSC_EP_IN);
      dcd_edpt_stall(0, MSC_EP_OUT);
      return;
    }

    _cbw_tag = cbw.tag;
    _cbw_total_bytes = cbw.total_bytes;
    _csw_residue = cbw.total_bytes;
    _cbw_dir = cbw.dir;
    _cbw_cmd_len = cbw.cmd_len;
    memcpy(_cbw_cmd, cbw.command, sizeof(_cbw_cmd));
    _csw_status = MSC_CSW_STATUS_PASSED;
    _rw_remaining_bytes = 0;

    dispatchScsi();
#else
    (void)xferred;
#endif
  }

  void TinyMscStack::dispatchScsi()
  {
#if defined(PIXELER_TINY_MSC_ENABLED)
    const uint8_t opcode = _cbw_cmd[0];
    const bool ready = !_cb.is_unit_ready || _cb.is_unit_ready(_cb.ctx);

    switch (opcode)
    {
      case SCSI_CMD_TEST_UNIT_READY:
        if (!ready)
          failCommand(SCSI_SENSE_NOT_READY, 0x3A, 0x00);
        else
          sendCsw();
        break;

      case SCSI_CMD_INQUIRY:
      {
        scsi_inquiry_resp_t resp{};
        resp.is_removable = 0;
        resp.version = 2;
        resp.response_data_format = 2;
        resp.additional_length = sizeof(scsi_inquiry_resp_t) - 5;
        memcpy(resp.vendor_id, SCSI_VID, sizeof(SCSI_VID));
        memcpy(resp.product_id, SCSI_PID, sizeof(SCSI_PID));
        memcpy(resp.product_rev, SCSI_REV, sizeof(SCSI_REV));

        const uint32_t send_len = minU32(sizeof(resp), _cbw_total_bytes);
        if (send_len == 0)
        {
          sendCsw();
          break;
        }
        memcpy(_msc_buf, &resp, send_len);
        _msc_stage = MscStage::DATA_IN;
        dcd_edpt_xfer(0, MSC_EP_IN, _msc_buf, static_cast<uint16_t>(send_len), false);
        break;
      }

      case SCSI_CMD_REQUEST_SENSE:
      {
        scsi_sense_fixed_resp_t resp{};
        resp.response_code = 0x70;
        resp.sense_key = _sense_key;
        resp.add_sense_len = sizeof(resp) - 8;
        resp.add_sense_code = _sense_asc;
        resp.add_sense_qualifier = _sense_ascq;
        setSense(0, 0, 0);

        const uint32_t send_len = minU32(sizeof(resp), _cbw_total_bytes);
        if (send_len == 0)
        {
          sendCsw();
          break;
        }
        memcpy(_msc_buf, &resp, send_len);
        _msc_stage = MscStage::DATA_IN;
        dcd_edpt_xfer(0, MSC_EP_IN, _msc_buf, static_cast<uint16_t>(send_len), false);
        break;
      }

      case SCSI_CMD_READ_CAPACITY_10:
      {
        if (!ready)
        {
          failCommand(SCSI_SENSE_NOT_READY, 0x3A, 0x00);
          break;
        }

        uint32_t block_count = 0;
        uint16_t block_size = 512;
        _cb.get_capacity(&block_count, &block_size, _cb.ctx);
        if (block_count == 0 || block_size == 0)
        {
          failCommand(SCSI_SENSE_NOT_READY, 0x3A, 0x00);
          break;
        }

        _sector_size = block_size;
        uint8_t resp[8]{};
        writeBe32(resp, block_count - 1);
        writeBe32(resp + 4, block_size);

        const uint32_t send_len = minU32(sizeof(resp), _cbw_total_bytes);
        if (send_len == 0)
        {
          sendCsw();
          break;
        }
        memcpy(_msc_buf, resp, send_len);
        _msc_stage = MscStage::DATA_IN;
        dcd_edpt_xfer(0, MSC_EP_IN, _msc_buf, static_cast<uint16_t>(send_len), false);
        break;
      }

      case SCSI_CMD_READ_FORMAT_CAPACITY:
      {
        if (!ready)
        {
          failCommand(SCSI_SENSE_NOT_READY, 0x3A, 0x00);
          break;
        }

        uint32_t block_count = 0;
        uint16_t block_size = 512;
        _cb.get_capacity(&block_count, &block_size, _cb.ctx);
        if (block_count == 0 || block_size == 0)
        {
          failCommand(SCSI_SENSE_NOT_READY, 0x3A, 0x00);
          break;
        }

        _sector_size = block_size;
        uint8_t resp[12]{};
        resp[3] = 8;
        writeBe32(resp + 4, block_count);
        writeBe32(resp + 8, (2u << 24) | block_size);

        const uint32_t send_len = minU32(sizeof(resp), _cbw_total_bytes);
        if (send_len == 0)
        {
          sendCsw();
          break;
        }
        memcpy(_msc_buf, resp, send_len);
        _msc_stage = MscStage::DATA_IN;
        dcd_edpt_xfer(0, MSC_EP_IN, _msc_buf, static_cast<uint16_t>(send_len), false);
        break;
      }

      case SCSI_CMD_MODE_SENSE_6:
      {
        const uint8_t resp[4] = {3, 0, 0, 0};
        const uint32_t send_len = minU32(sizeof(resp), _cbw_total_bytes);
        if (send_len == 0)
        {
          sendCsw();
          break;
        }
        memcpy(_msc_buf, resp, send_len);
        _msc_stage = MscStage::DATA_IN;
        dcd_edpt_xfer(0, MSC_EP_IN, _msc_buf, static_cast<uint16_t>(send_len), false);
        break;
      }

      case SCSI_CMD_MODE_SENSE_10:
      {
        const uint8_t resp[8] = {0, 6, 0, 0, 0, 0, 0, 0};
        const uint32_t send_len = minU32(sizeof(resp), _cbw_total_bytes);
        if (send_len == 0)
        {
          sendCsw();
          break;
        }
        memcpy(_msc_buf, resp, send_len);
        _msc_stage = MscStage::DATA_IN;
        dcd_edpt_xfer(0, MSC_EP_IN, _msc_buf, static_cast<uint16_t>(send_len), false);
        break;
      }

      case SCSI_CMD_START_STOP_UNIT:
      {
        const bool start = (_cbw_cmd[4] & 0x01u) != 0;
        const bool load_eject = (_cbw_cmd[4] & 0x02u) != 0;
        if (_cb.on_start_stop && !_cb.on_start_stop(start, load_eject, _cb.ctx))
          failCommand(SCSI_SENSE_ILLEGAL_REQUEST, 0x24, 0x00);
        else
          sendCsw();
        break;
      }

      case SCSI_CMD_PREVENT_ALLOW_MEDIUM_REMOVAL:
      case SCSI_CMD_SYNCHRONIZE_CACHE_10:
        sendCsw();
        break;

      case SCSI_CMD_READ_10:
      {
        if (!ready)
        {
          failCommand(SCSI_SENSE_NOT_READY, 0x3A, 0x00);
          break;
        }

        uint32_t block_count = 0;
        uint16_t block_size = 512;
        _cb.get_capacity(&block_count, &block_size, _cb.ctx);
        _sector_size = block_size;

        const uint32_t lba = readBe32(_cbw_cmd + 2);
        const uint32_t count = readBe16(_cbw_cmd + 7);
        if (count == 0)
        {
          sendCsw();
          break;
        }

        if (lba >= block_count || count > block_count - lba)
        {
          failCommand(SCSI_SENSE_ILLEGAL_REQUEST, 0x21, 0x00);
          break;
        }

        _rw_lba = lba;
        _rw_remaining_bytes = minU32(count * _sector_size, _cbw_total_bytes);
        startRead10();
        break;
      }

      case SCSI_CMD_WRITE_10:
      {
        if (!ready)
        {
          failCommand(SCSI_SENSE_NOT_READY, 0x3A, 0x00);
          break;
        }

        uint32_t block_count = 0;
        uint16_t block_size = 512;
        _cb.get_capacity(&block_count, &block_size, _cb.ctx);
        _sector_size = block_size;

        const uint32_t lba = readBe32(_cbw_cmd + 2);
        const uint32_t count = readBe16(_cbw_cmd + 7);
        if (count == 0)
        {
          sendCsw();
          break;
        }

        if (lba >= block_count || count > block_count - lba)
        {
          failCommand(SCSI_SENSE_ILLEGAL_REQUEST, 0x21, 0x00);
          break;
        }

        _rw_lba = lba;
        _rw_remaining_bytes = minU32(count * _sector_size, _cbw_total_bytes);
        startWrite10();
        break;
      }

      default:
        failCommand(SCSI_SENSE_ILLEGAL_REQUEST, 0x20, 0x00);
        break;
    }
#endif
  }

  void TinyMscStack::startRead10()
  {
#if defined(PIXELER_TINY_MSC_ENABLED)
    const uint32_t max_chunk = (MSC_BUF_SIZE / _sector_size) * _sector_size;
    const uint32_t chunk = minU32(_rw_remaining_bytes, max_chunk);
    const uint32_t sectors = chunk / _sector_size;

    if (sectors == 0 || !_cb.read_sectors(_rw_lba, _msc_buf, sectors, _cb.ctx))
    {
      _rw_remaining_bytes = 0;
      failCommand(SCSI_SENSE_MEDIUM_ERROR, 0x11, 0x00);
      return;
    }

    _rw_lba += sectors;
    _rw_remaining_bytes -= chunk;
    _msc_stage = MscStage::DATA_IN;
    dcd_edpt_xfer(0, MSC_EP_IN, _msc_buf, static_cast<uint16_t>(chunk), false);
#endif
  }

  void TinyMscStack::startWrite10()
  {
#if defined(PIXELER_TINY_MSC_ENABLED)
    const uint32_t max_chunk = (MSC_BUF_SIZE / _sector_size) * _sector_size;
    const uint32_t chunk = minU32(_rw_remaining_bytes, max_chunk);
    _msc_stage = MscStage::DATA_OUT;
    dcd_edpt_xfer(0, MSC_EP_OUT, _msc_buf, static_cast<uint16_t>(chunk), false);
#endif
  }
}  // namespace pixeler

#endif  // #ifndef CONFIG_IDF_TARGET_ESP32
