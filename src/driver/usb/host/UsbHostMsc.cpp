#include "UsbHostCore.h"

#ifndef CONFIG_IDF_TARGET_ESP32

#include <esp_vfs_fat.h>

#include <cstring>

#include "manager/UsbManager.h"
#include "util/MutexGuard.h"

static constexpr uint32_t USB_MSC_CBW_SIGNATURE = 0x43425355;
static constexpr uint32_t USB_MSC_CSW_SIGNATURE = 0x53425355;
static constexpr uint8_t USB_MSC_CSW_STATUS_PASSED = 0x00;
static constexpr uint8_t USB_MSC_CSW_STATUS_PHASE_ERROR = 0x02;
static constexpr uint8_t USB_MSC_RESET_REQUEST = 0xFF;
static constexpr uint8_t USB_MSC_RESET_REQUEST_TYPE = 0x21;
static constexpr uint8_t USB_MSC_GET_MAX_LUN_REQUEST = 0xFE;
static constexpr uint8_t USB_MSC_GET_MAX_LUN_REQUEST_TYPE = 0xA1;
static constexpr uint8_t USB_REQUEST_CLEAR_FEATURE = 0x01;
static constexpr uint8_t USB_ENDPOINT_REQUEST_TYPE = 0x02;
static constexpr uint16_t USB_FEATURE_ENDPOINT_HALT = 0x0000;

static constexpr uint8_t SCSI_CMD_TEST_UNIT_READY = 0x00;
static constexpr uint8_t SCSI_CMD_REQUEST_SENSE = 0x03;
static constexpr uint8_t SCSI_CMD_START_STOP_UNIT = 0x1B;
static constexpr uint8_t SCSI_CMD_READ_CAPACITY_10 = 0x25;
static constexpr uint8_t SCSI_CMD_READ_10 = 0x28;
static constexpr uint8_t SCSI_CMD_WRITE_10 = 0x2A;
static constexpr uint8_t SCSI_CMD_SYNCHRONIZE_CACHE_10 = 0x35;
static constexpr uint8_t SCSI_CMD_READ_16 = 0x88;
static constexpr uint8_t SCSI_CMD_WRITE_16 = 0x8A;
static constexpr uint8_t SCSI_CMD_SERVICE_ACTION_IN_16 = 0x9E;
static constexpr uint8_t SCSI_SERVICE_ACTION_READ_CAPACITY_16 = 0x10;
static constexpr size_t USB_MSC_MAX_TRANSFER_BYTES = 4096;

#pragma pack(push, 1)
struct UsbMscCbw
{
  uint32_t signature;
  uint32_t tag;
  uint32_t data_transfer_length;
  uint8_t flags;
  uint8_t lun;
  uint8_t command_block_length;
  uint8_t command_block[16];
};

struct UsbMscCsw
{
  uint32_t signature;
  uint32_t tag;
  uint32_t data_residue;
  uint8_t status;
};
#pragma pack(pop)

struct SyncTransferContext
{
  SemaphoreHandle_t done{nullptr};
  size_t actual_length{0};
  usb_transfer_status_t status{USB_TRANSFER_STATUS_ERROR};
};

namespace pixeler
{
  static void syncTransferCallback(usb_transfer_t* transfer)
  {
    SyncTransferContext* ctx = static_cast<SyncTransferContext*>(transfer->context);
    if (!ctx)
      return;

    ctx->status = transfer->status;
    ctx->actual_length = transfer->actual_num_bytes;
    xSemaphoreGive(ctx->done);
  }

  static uint32_t readBe32(const uint8_t* data)
  {
    return (static_cast<uint32_t>(data[0]) << 24) |
        (static_cast<uint32_t>(data[1]) << 16) |
        (static_cast<uint32_t>(data[2]) << 8) |
        static_cast<uint32_t>(data[3]);
  }

  static uint64_t readBe64(const uint8_t* data)
  {
    return (static_cast<uint64_t>(readBe32(data)) << 32) | static_cast<uint64_t>(readBe32(data + 4));
  }

  static void writeBe32(uint8_t* data, uint32_t value)
  {
    data[0] = static_cast<uint8_t>((value >> 24) & 0xFF);
    data[1] = static_cast<uint8_t>((value >> 16) & 0xFF);
    data[2] = static_cast<uint8_t>((value >> 8) & 0xFF);
    data[3] = static_cast<uint8_t>(value & 0xFF);
  }

  static void writeBe64(uint8_t* data, uint64_t value)
  {
    writeBe32(data, static_cast<uint32_t>(value >> 32));
    writeBe32(data + 4, static_cast<uint32_t>(value & 0xFFFFFFFFu));
  }

  static DSTATUS mscFatDiskInitialize(BYTE pdrv)
  {
    return _usb.__mscDiskStatus(pdrv);
  }

  static DSTATUS mscFatDiskStatus(BYTE pdrv)
  {
    return _usb.__mscDiskStatus(pdrv);
  }

  static DRESULT mscFatDiskRead(BYTE pdrv, BYTE* buff, uint32_t sector, unsigned count)
  {
    return _usb.__mscDiskRead(pdrv, buff, sector, count);
  }

  static DRESULT mscFatDiskWrite(BYTE pdrv, const BYTE* buff, uint32_t sector, unsigned count)
  {
    return _usb.__mscDiskWrite(pdrv, buff, sector, count);
  }

  static DRESULT mscFatDiskIoctl(BYTE pdrv, BYTE cmd, void* buff)
  {
    return _usb.__mscDiskIoctl(pdrv, cmd, buff);
  }

  static const ff_diskio_impl_t MSC_FAT_DISKIO = {
      .init = mscFatDiskInitialize,
      .status = mscFatDiskStatus,
      .read = mscFatDiskRead,
      .write = mscFatDiskWrite,
      .ioctl = mscFatDiskIoctl,
  };

  UsbHostCore::DeviceState* UsbHostCore::findMscDevice(uint8_t address)
  {
    return const_cast<DeviceState*>(static_cast<const UsbHostCore*>(this)->findMscDevice(address));
  }

  const UsbHostCore::DeviceState* UsbHostCore::findMscDevice(uint8_t address) const
  {
    for (const DeviceState& device : _devices)
    {
      if (!device.in_use || !device.handle || !device.has_msc_interface ||
          !device.has_msc_in_ep || !device.has_msc_out_ep)
        continue;
      if (address == ANY_ADDRESS || device.info.address == address)
        return &device;
    }
    return nullptr;
  }

  bool UsbHostCore::mscReady(uint8_t address) const
  {
    return findMscDevice(address) != nullptr;
  }

  bool UsbHostCore::mscClearEndpointStall(DeviceState& device, uint8_t ep_addr, uint32_t timeout_ms)
  {
    if (!device.handle || xTaskGetCurrentTaskHandle() == _client_task_handle)
      return false;

    const uint32_t ctrl_timeout = timeout_ms < 500 ? timeout_ms : 500;
    usb_host_endpoint_halt(device.handle, ep_addr);
    usb_host_endpoint_flush(device.handle, ep_addr);

    SyncTransferContext ctx;
    ctx.done = xSemaphoreCreateBinary();
    if (!ctx.done)
    {
      usb_host_endpoint_clear(device.handle, ep_addr);
      setLastError(ESP_ERR_NO_MEM);
      return false;
    }

    usb_transfer_t* transfer = nullptr;
    esp_err_t err = usb_host_transfer_alloc(USB_SETUP_PACKET_SIZE, 0, &transfer);
    if (err != ESP_OK)
    {
      vSemaphoreDelete(ctx.done);
      usb_host_endpoint_clear(device.handle, ep_addr);
      setLastError(err);
      return false;
    }

    usb_setup_packet_t* setup = reinterpret_cast<usb_setup_packet_t*>(transfer->data_buffer);
    setup->bmRequestType = USB_ENDPOINT_REQUEST_TYPE;
    setup->bRequest = USB_REQUEST_CLEAR_FEATURE;
    setup->wValue = USB_FEATURE_ENDPOINT_HALT;
    setup->wIndex = ep_addr;
    setup->wLength = 0;

    transfer->device_handle = device.handle;
    transfer->bEndpointAddress = 0;
    transfer->callback = syncTransferCallback;
    transfer->context = &ctx;
    transfer->num_bytes = USB_SETUP_PACKET_SIZE;

    err = usb_host_transfer_submit_control(_client_handle, transfer);
    bool ok = false;
    if (err == ESP_OK)
    {
      if (xSemaphoreTake(ctx.done, pdMS_TO_TICKS(ctrl_timeout)) == pdTRUE)
      {
        ok = (ctx.status == USB_TRANSFER_STATUS_COMPLETED);
      }
      else
      {
        usb_host_endpoint_halt(device.handle, 0);
        usb_host_endpoint_flush(device.handle, 0);
        usb_host_endpoint_clear(device.handle, 0);
        xSemaphoreTake(ctx.done, pdMS_TO_TICKS(100));
      }
    }

    usb_host_transfer_free(transfer);
    vSemaphoreDelete(ctx.done);
    usb_host_endpoint_clear(device.handle, ep_addr);
    return ok;
  }

  bool UsbHostCore::mscResetRecovery(DeviceState& device, uint32_t timeout_ms)
  {
    if (!device.handle || xTaskGetCurrentTaskHandle() == _client_task_handle)
      return false;

    const uint32_t ctrl_timeout = timeout_ms < 500 ? timeout_ms : 500;
    SyncTransferContext ctx;
    ctx.done = xSemaphoreCreateBinary();
    if (!ctx.done)
    {
      setLastError(ESP_ERR_NO_MEM);
      return false;
    }

    usb_transfer_t* transfer = nullptr;
    esp_err_t err = usb_host_transfer_alloc(USB_SETUP_PACKET_SIZE, 0, &transfer);
    if (err != ESP_OK)
    {
      setLastError(err);
      vSemaphoreDelete(ctx.done);
      return false;
    }

    usb_setup_packet_t* setup = reinterpret_cast<usb_setup_packet_t*>(transfer->data_buffer);
    setup->bmRequestType = USB_MSC_RESET_REQUEST_TYPE;
    setup->bRequest = USB_MSC_RESET_REQUEST;
    setup->wValue = 0;
    setup->wIndex = device.msc_interface_number;
    setup->wLength = 0;

    transfer->device_handle = device.handle;
    transfer->bEndpointAddress = 0;
    transfer->callback = syncTransferCallback;
    transfer->context = &ctx;
    transfer->num_bytes = USB_SETUP_PACKET_SIZE;

    err = usb_host_transfer_submit_control(_client_handle, transfer);
    bool ok = false;
    if (err == ESP_OK)
    {
      if (xSemaphoreTake(ctx.done, pdMS_TO_TICKS(ctrl_timeout)) == pdTRUE)
      {
        ok = (ctx.status == USB_TRANSFER_STATUS_COMPLETED);
      }
      else
      {
        usb_host_endpoint_halt(device.handle, 0);
        usb_host_endpoint_flush(device.handle, 0);
        usb_host_endpoint_clear(device.handle, 0);
        xSemaphoreTake(ctx.done, pdMS_TO_TICKS(100));
      }
    }

    usb_host_transfer_free(transfer);
    vSemaphoreDelete(ctx.done);
    mscClearEndpointStall(device, device.msc_in_ep, ctrl_timeout);
    mscClearEndpointStall(device, device.msc_out_ep, ctrl_timeout);
    return ok;
  }

  bool UsbHostCore::mscCommand(DeviceState& device,
                               const uint8_t* command,
                               uint8_t command_length,
                               uint8_t* data,
                               size_t data_length,
                               bool data_in,
                               uint32_t timeout_ms)
  {
    if (!device.handle || !command || command_length == 0 || command_length > 16)
      return false;
    if (xTaskGetCurrentTaskHandle() == _client_task_handle)
      return false;

    SyncTransferContext ctx;
    ctx.done = xSemaphoreCreateBinary();
    if (!ctx.done)
    {
      setLastError(ESP_ERR_NO_MEM);
      return false;
    }

    auto submitAndWait = [&](uint8_t ep_addr, const uint8_t* out, uint8_t* in,
                             size_t length, size_t& actual) -> bool
    {
      size_t xfer_len = length;
      if ((ep_addr & USB_B_ENDPOINT_ADDRESS_EP_DIR_MASK) != 0 && device.msc_in_packet_size > 0)
        xfer_len = ((length + device.msc_in_packet_size - 1) / device.msc_in_packet_size) * device.msc_in_packet_size;

      const size_t alloc_len = xfer_len > 0 ? xfer_len : 1;
      usb_transfer_t* transfer = nullptr;
      esp_err_t err = usb_host_transfer_alloc(alloc_len, 0, &transfer);
      if (err != ESP_OK)
      {
        setLastError(err);
        return false;
      }

      if (out && length > 0)
        memcpy(transfer->data_buffer, out, length);

      ctx.status = USB_TRANSFER_STATUS_ERROR;
      ctx.actual_length = 0;
      transfer->device_handle = device.handle;
      transfer->bEndpointAddress = ep_addr;
      transfer->callback = syncTransferCallback;
      transfer->context = &ctx;
      transfer->num_bytes = xfer_len;

      err = usb_host_transfer_submit(transfer);
      if (err != ESP_OK)
      {
        setLastError(err);
        usb_host_transfer_free(transfer);
        return false;
      }

      if (xSemaphoreTake(ctx.done, pdMS_TO_TICKS(timeout_ms)) != pdTRUE)
      {
        usb_host_endpoint_halt(device.handle, ep_addr);
        usb_host_endpoint_flush(device.handle, ep_addr);
        usb_host_endpoint_clear(device.handle, ep_addr);
        xSemaphoreTake(ctx.done, pdMS_TO_TICKS(100));
        usb_host_transfer_free(transfer);
        setLastError(ESP_ERR_TIMEOUT);
        return false;
      }

      actual = ctx.actual_length;
      const bool ok = (ctx.status == USB_TRANSFER_STATUS_COMPLETED);
      if (ok && in && length > 0)
        memcpy(in, transfer->data_buffer, actual < length ? actual : length);

      usb_host_transfer_free(transfer);
      if (!ok)
        setLastError(ESP_FAIL);
      return ok;
    };

    const uint8_t opcode = command[0];
    bool need_sense = false;
    const uint32_t tag = device.msc_tag++;

    UsbMscCbw cbw{};
    cbw.signature = USB_MSC_CBW_SIGNATURE;
    cbw.tag = tag;
    cbw.data_transfer_length = static_cast<uint32_t>(data_length);
    cbw.flags = data_in ? 0x80 : 0x00;
    cbw.lun = device.msc_lun;
    cbw.command_block_length = command_length;
    memcpy(cbw.command_block, command, command_length);

    size_t actual = 0;
    bool ok = submitAndWait(device.msc_out_ep, reinterpret_cast<const uint8_t*>(&cbw), nullptr, sizeof(cbw), actual);
    if (ok && data_length > 0)
    {
      if (data_in)
        ok = submitAndWait(device.msc_in_ep, nullptr, data, data_length, actual);
      else
        ok = submitAndWait(device.msc_out_ep, data, nullptr, data_length, actual);

      if (!ok)
        mscClearEndpointStall(device, data_in ? device.msc_in_ep : device.msc_out_ep, timeout_ms);
    }

    UsbMscCsw csw{};
    bool csw_ok = submitAndWait(device.msc_in_ep, nullptr, reinterpret_cast<uint8_t*>(&csw), sizeof(csw), actual);
    if (!csw_ok)
    {
      mscClearEndpointStall(device, device.msc_in_ep, timeout_ms);
      csw_ok = submitAndWait(device.msc_in_ep, nullptr, reinterpret_cast<uint8_t*>(&csw), sizeof(csw), actual);
    }

    if (!csw_ok || actual < sizeof(csw) || csw.signature != USB_MSC_CSW_SIGNATURE || csw.tag != tag ||
        csw.status == USB_MSC_CSW_STATUS_PHASE_ERROR)
    {
      ok = false;
      mscResetRecovery(device, timeout_ms);
    }
    else if (csw.status != USB_MSC_CSW_STATUS_PASSED)
    {
      ok = false;
      need_sense = (opcode != SCSI_CMD_REQUEST_SENSE);
    }

    vSemaphoreDelete(ctx.done);
    if (need_sense)
    {
      UsbMscSense sense;
      mscRequestSense(sense, device.info.address, timeout_ms);
    }
    return ok;
  }

  bool UsbHostCore::mscMaxLun(uint8_t& max_lun, uint8_t address, uint32_t timeout_ms)
  {
    DeviceState* device = findMscDevice(address);
    if (!device)
      return false;
    if (device->has_msc_max_lun)
    {
      max_lun = device->msc_max_lun;
      return true;
    }
    if (xTaskGetCurrentTaskHandle() == _client_task_handle)
      return false;

    SyncTransferContext ctx;
    ctx.done = xSemaphoreCreateBinary();
    if (!ctx.done)
    {
      setLastError(ESP_ERR_NO_MEM);
      return false;
    }

    usb_transfer_t* transfer = nullptr;
    esp_err_t err = usb_host_transfer_alloc(USB_SETUP_PACKET_SIZE + 1, 0, &transfer);
    if (err != ESP_OK)
    {
      setLastError(err);
      vSemaphoreDelete(ctx.done);
      return false;
    }

    usb_setup_packet_t* setup = reinterpret_cast<usb_setup_packet_t*>(transfer->data_buffer);
    setup->bmRequestType = USB_MSC_GET_MAX_LUN_REQUEST_TYPE;
    setup->bRequest = USB_MSC_GET_MAX_LUN_REQUEST;
    setup->wValue = 0;
    setup->wIndex = device->msc_interface_number;
    setup->wLength = 1;

    transfer->device_handle = device->handle;
    transfer->bEndpointAddress = 0;
    transfer->callback = syncTransferCallback;
    transfer->context = &ctx;
    transfer->num_bytes = USB_SETUP_PACKET_SIZE + 1;

    err = usb_host_transfer_submit_control(_client_handle, transfer);
    if (err == ESP_OK && xSemaphoreTake(ctx.done, pdMS_TO_TICKS(timeout_ms)) == pdTRUE &&
        ctx.status == USB_TRANSFER_STATUS_COMPLETED && ctx.actual_length >= USB_SETUP_PACKET_SIZE + 1)
      device->msc_max_lun = transfer->data_buffer[USB_SETUP_PACKET_SIZE];
    else
      device->msc_max_lun = 0;

    device->has_msc_max_lun = true;
    max_lun = device->msc_max_lun;
    usb_host_transfer_free(transfer);
    vSemaphoreDelete(ctx.done);
    return true;
  }

  bool UsbHostCore::mscSelectLun(uint8_t lun, uint8_t address, uint32_t timeout_ms)
  {
    DeviceState* device = findMscDevice(address);
    if (!device)
      return false;

    uint8_t max_lun = 0;
    if (!mscMaxLun(max_lun, device->info.address, timeout_ms) || lun > max_lun)
      return false;

    if (device->msc_lun == lun)
      return true;

    device->msc_lun = lun;
    device->msc_block_count = 0;
    device->msc_block_count64 = 0;
    device->msc_block_size = 0;
    device->has_msc_last_sense = false;
    return true;
  }

  bool UsbHostCore::mscRequestSense(UsbMscSense& sense, uint8_t address, uint32_t timeout_ms)
  {
    DeviceState* device = findMscDevice(address);
    if (!device)
      return false;

    uint8_t cmd[6]{};
    uint8_t data[18]{};
    cmd[0] = SCSI_CMD_REQUEST_SENSE;
    cmd[4] = sizeof(data);
    if (!mscCommand(*device, cmd, sizeof(cmd), data, sizeof(data), true, timeout_ms))
      return false;

    sense.response_code = data[0] & 0x7F;
    sense.sense_key = data[2] & 0x0F;
    sense.additional_sense_code = data[12];
    sense.additional_sense_qualifier = data[13];
    device->msc_last_sense = sense;
    device->has_msc_last_sense = true;
    return true;
  }

  bool UsbHostCore::mscTestUnitReady(uint8_t address, uint32_t timeout_ms)
  {
    DeviceState* device = findMscDevice(address);
    if (!device)
      return false;

    uint8_t cmd[6]{};
    cmd[0] = SCSI_CMD_TEST_UNIT_READY;
    return mscCommand(*device, cmd, sizeof(cmd), nullptr, 0, false, timeout_ms);
  }

  bool UsbHostCore::mscWaitReady(uint8_t address, uint32_t ready_timeout_ms, uint32_t command_timeout_ms)
  {
    const uint32_t deadline = millis() + ready_timeout_ms;
    while (true)
    {
      if (mscTestUnitReady(address, command_timeout_ms))
        return true;

      if (millis() >= deadline || !mscReady(address))
        return false;

      delay(50);
    }
  }

  bool UsbHostCore::mscCapacity64(uint64_t& block_count, uint32_t& block_size, uint8_t address, uint32_t timeout_ms)
  {
    DeviceState* device = findMscDevice(address);
    if (!device)
      return false;

    uint8_t cmd10[10]{};
    uint8_t data10[8]{};
    cmd10[0] = SCSI_CMD_READ_CAPACITY_10;
    if (!mscCommand(*device, cmd10, sizeof(cmd10), data10, sizeof(data10), true, timeout_ms))
      return false;

    const uint32_t last_lba32 = readBe32(data10);
    block_size = readBe32(data10 + 4);
    if (last_lba32 == 0xFFFFFFFFu)
    {
      uint8_t cmd16[16]{};
      uint8_t data16[32]{};
      cmd16[0] = SCSI_CMD_SERVICE_ACTION_IN_16;
      cmd16[1] = SCSI_SERVICE_ACTION_READ_CAPACITY_16;
      writeBe32(cmd16 + 10, sizeof(data16));
      if (!mscCommand(*device, cmd16, sizeof(cmd16), data16, sizeof(data16), true, timeout_ms))
        return false;

      block_count = readBe64(data16) + 1ULL;
      block_size = readBe32(data16 + 8);
    }
    else
    {
      block_count = static_cast<uint64_t>(last_lba32) + 1ULL;
    }

    device->msc_block_count64 = block_count;
    device->msc_block_count = block_count <= 0xFFFFFFFFULL ? static_cast<uint32_t>(block_count) : 0;
    device->msc_block_size = block_size;
    return block_size > 0;
  }

  bool UsbHostCore::mscGetBlockDeviceInfo(UsbMscBlockInfo& info, uint8_t address, uint32_t timeout_ms)
  {
    DeviceState* device = findMscDevice(address);
    if (!device)
      return false;

    uint8_t max_lun = 0;
    if (!mscMaxLun(max_lun, device->info.address, timeout_ms))
      return false;

    uint64_t block_count = 0;
    uint32_t block_size = 0;
    if (!mscCapacity64(block_count, block_size, device->info.address, timeout_ms))
      return false;

    info = UsbMscBlockInfo();
    info.address = device->info.address;
    info.interface_number = device->msc_interface_number;
    info.lun = device->msc_lun;
    info.max_lun = max_lun;
    info.block_count = block_count;
    info.block_size = block_size;
    info.capacity_bytes = block_count * block_size;
    return true;
  }

  bool UsbHostCore::mscReadBlocks(uint64_t lba, uint8_t* data, uint32_t block_count, uint8_t address, uint32_t timeout_ms)
  {
    MutexGuard lock(_msc_mutex);
    DeviceState* device = findMscDevice(address);
    if (!device || !data || block_count == 0)
      return false;

    if (device->msc_block_size == 0)
    {
      uint64_t cap_blocks = 0;
      uint32_t blk_size = 0;
      if (!mscCapacity64(cap_blocks, blk_size, device->info.address, timeout_ms))
        return false;
    }

    if (device->msc_block_count64 > 0 &&
        (lba >= device->msc_block_count64 || block_count > device->msc_block_count64 - lba))
      return false;

    const uint32_t max_blocks_per_chunk = device->msc_block_size >= USB_MSC_MAX_TRANSFER_BYTES ? 1u : static_cast<uint32_t>(USB_MSC_MAX_TRANSFER_BYTES / device->msc_block_size);

    uint32_t remaining = block_count;
    uint64_t current_lba = lba;
    uint8_t* ptr = data;

    while (remaining > 0)
    {
      const uint32_t chunk = remaining < max_blocks_per_chunk ? remaining : max_blocks_per_chunk;
      const size_t bytes = static_cast<size_t>(chunk) * device->msc_block_size;
      bool ok = false;
      if (current_lba + chunk - 1 <= 0xFFFFFFFFULL && chunk <= 0xFFFFu)
      {
        uint8_t cmd[10]{};
        cmd[0] = SCSI_CMD_READ_10;
        writeBe32(cmd + 2, static_cast<uint32_t>(current_lba));
        cmd[7] = static_cast<uint8_t>((chunk >> 8) & 0xFF);
        cmd[8] = static_cast<uint8_t>(chunk & 0xFF);
        ok = mscCommand(*device, cmd, sizeof(cmd), ptr, bytes, true, timeout_ms);
      }
      else
      {
        uint8_t cmd[16]{};
        cmd[0] = SCSI_CMD_READ_16;
        writeBe64(cmd + 2, current_lba);
        writeBe32(cmd + 10, chunk);
        ok = mscCommand(*device, cmd, sizeof(cmd), ptr, bytes, true, timeout_ms);
      }
      if (!ok)
        return false;

      remaining -= chunk;
      current_lba += chunk;
      ptr += bytes;
    }

    return true;
  }

  bool UsbHostCore::mscWriteBlocks(uint64_t lba, const uint8_t* data, uint32_t block_count, uint8_t address, uint32_t timeout_ms)
  {
    MutexGuard lock(_msc_mutex);
    DeviceState* device = findMscDevice(address);
    if (!device || !data || block_count == 0)
      return false;

    if (device->msc_block_size == 0)
    {
      uint64_t cap_blocks = 0;
      uint32_t blk_size = 0;
      if (!mscCapacity64(cap_blocks, blk_size, device->info.address, timeout_ms))
        return false;
    }

    if (device->msc_block_count64 > 0 &&
        (lba >= device->msc_block_count64 || block_count > device->msc_block_count64 - lba))
      return false;

    const uint32_t max_blocks_per_chunk = device->msc_block_size >= USB_MSC_MAX_TRANSFER_BYTES ? 1u : static_cast<uint32_t>(USB_MSC_MAX_TRANSFER_BYTES / device->msc_block_size);

    uint32_t remaining = block_count;
    uint64_t current_lba = lba;
    const uint8_t* ptr = data;

    while (remaining > 0)
    {
      const uint32_t chunk = remaining < max_blocks_per_chunk ? remaining : max_blocks_per_chunk;
      const size_t bytes = static_cast<size_t>(chunk) * device->msc_block_size;
      bool ok = false;
      if (current_lba + chunk - 1 <= 0xFFFFFFFFULL && chunk <= 0xFFFFu)
      {
        uint8_t cmd[10]{};
        cmd[0] = SCSI_CMD_WRITE_10;
        writeBe32(cmd + 2, static_cast<uint32_t>(current_lba));
        cmd[7] = static_cast<uint8_t>((chunk >> 8) & 0xFF);
        cmd[8] = static_cast<uint8_t>(chunk & 0xFF);
        ok = mscCommand(*device, cmd, sizeof(cmd), const_cast<uint8_t*>(ptr), bytes, false, timeout_ms);
      }
      else
      {
        uint8_t cmd[16]{};
        cmd[0] = SCSI_CMD_WRITE_16;
        writeBe64(cmd + 2, current_lba);
        writeBe32(cmd + 10, chunk);
        ok = mscCommand(*device, cmd, sizeof(cmd), const_cast<uint8_t*>(ptr), bytes, false, timeout_ms);
      }
      if (!ok)
        return false;

      remaining -= chunk;
      current_lba += chunk;
      ptr += bytes;
    }

    return true;
  }

  bool UsbHostCore::mscSynchronizeCache(uint8_t address, uint32_t timeout_ms)
  {
    MutexGuard lock(_msc_mutex);
    DeviceState* device = findMscDevice(address);
    if (!device)
      return false;

    if (device->msc_sync_unsupported)
      return true;

    uint8_t cmd[10]{};
    cmd[0] = SCSI_CMD_SYNCHRONIZE_CACHE_10;
    if (!mscCommand(*device, cmd, sizeof(cmd), nullptr, 0, false, timeout_ms))
    {
      device->msc_sync_unsupported = true;
      return false;
    }

    return true;
  }

  bool UsbHostCore::mscMount(const char* base_path,
                             uint8_t address,
                             uint8_t lun,
                             uint8_t max_files,
                             uint32_t timeout_ms)
  {
    if (!base_path || base_path[0] != '/' || strlen(base_path) >= sizeof(_msc_mount.base_path))
      return false;
    if (_msc_mount.in_use)
      return strcmp(_msc_mount.base_path, base_path) == 0;
    if (!mscWaitReady(address, timeout_ms, timeout_ms))
      return false;

    DeviceState* device = findMscDevice(address);
    if (!device || !mscSelectLun(lun, device->info.address, timeout_ms))
      return false;

    UsbMscBlockInfo block_info;
    if (!mscGetBlockDeviceInfo(block_info, device->info.address, timeout_ms))
      return false;
    if (block_info.block_count == 0 || block_info.block_size == 0 || block_info.block_count > 0xFFFFFFFFULL)
      return false;

    BYTE pdrv = FF_DRV_NOT_USED;
    esp_err_t err = ff_diskio_get_drive(&pdrv);
    if (err != ESP_OK)
    {
      setLastError(err);
      return false;
    }

    _msc_mount = MscFatMount();
    _msc_mount.in_use = true;
    _msc_mount.address = device->info.address;
    _msc_mount.lun = lun;
    _msc_mount.pdrv = pdrv;
    _msc_mount.block_count = block_info.block_count;
    _msc_mount.block_size = block_info.block_size;
    strncpy(_msc_mount.base_path, base_path, sizeof(_msc_mount.base_path) - 1);
    snprintf(_msc_mount.fat_drive, sizeof(_msc_mount.fat_drive), "%u:", static_cast<unsigned>(pdrv));

    ff_diskio_register(pdrv, &MSC_FAT_DISKIO);

    const esp_vfs_fat_conf_t conf = {
        .base_path = _msc_mount.base_path,
        .fat_drive = _msc_mount.fat_drive,
        .max_files = max_files,
    };
    err = esp_vfs_fat_register_cfg(&conf, &_msc_mount.fs);
    if (err != ESP_OK)
    {
      ff_diskio_unregister(pdrv);
      _msc_mount = MscFatMount();
      setLastError(err);
      return false;
    }

    const FRESULT mount_res = f_mount(_msc_mount.fs, _msc_mount.fat_drive, 1);
    if (mount_res != FR_OK)
    {
      esp_vfs_fat_unregister_path(_msc_mount.base_path);
      ff_diskio_unregister(pdrv);
      _msc_mount = MscFatMount();
      setLastError(ESP_FAIL);
      return false;
    }

    return true;
  }

  bool UsbHostCore::mscUnmount(const char* base_path)
  {
    if (!_msc_mount.in_use || !base_path || strcmp(_msc_mount.base_path, base_path) != 0)
      return false;

    f_mount(nullptr, _msc_mount.fat_drive, 0);

    {
      MutexGuard lock(_msc_mutex);
      if (DeviceState* device = findMscDevice(_msc_mount.address))
      {
        uint8_t cmd[6]{};
        cmd[0] = SCSI_CMD_START_STOP_UNIT;
        cmd[4] = 0x02;  // LoEj = 1, Start = 0 (безпечна зупинка носія)
        mscCommand(*device, cmd, sizeof(cmd), nullptr, 0, false, 500);
      }
    }

    const esp_err_t err = esp_vfs_fat_unregister_path(_msc_mount.base_path);
    ff_diskio_unregister(_msc_mount.pdrv);

    char unmounted_path[sizeof(_msc_mount.base_path)]{};
    strncpy(unmounted_path, _msc_mount.base_path, sizeof(unmounted_path) - 1);
    _msc_mount = MscFatMount();

    if (_msc_unmounted_cb)
      _msc_unmounted_cb(unmounted_path, _msc_unmounted_arg);

    if (err != ESP_OK)
    {
      setLastError(err);
      return false;
    }
    return true;
  }

  bool UsbHostCore::mscMounted(const char* base_path) const
  {
    return _msc_mount.in_use && base_path && strcmp(_msc_mount.base_path, base_path) == 0;
  }

  void UsbHostCore::mscUnmountAddress(uint8_t address)
  {
    if (!_msc_mount.in_use || _msc_mount.address != address)
      return;

    f_mount(nullptr, _msc_mount.fat_drive, 0);
    const esp_err_t err = esp_vfs_fat_unregister_path(_msc_mount.base_path);
    ff_diskio_unregister(_msc_mount.pdrv);
    if (err != ESP_OK)
      setLastError(err);

    char unmounted_path[sizeof(_msc_mount.base_path)]{};
    strncpy(unmounted_path, _msc_mount.base_path, sizeof(unmounted_path) - 1);
    _msc_mount = MscFatMount();

    if (_msc_unmounted_cb)
      _msc_unmounted_cb(unmounted_path, _msc_unmounted_arg);
  }

  DSTATUS UsbHostCore::__mscDiskStatus(uint8_t pdrv) const
  {
    if (!_msc_mount.in_use || _msc_mount.pdrv != pdrv || !mscReady(_msc_mount.address))
      return STA_NOINIT;

    return 0;
  }

  DRESULT UsbHostCore::__mscDiskRead(uint8_t pdrv, uint8_t* buff, uint32_t sector, unsigned count)
  {
    if (!_msc_mount.in_use || _msc_mount.pdrv != pdrv || !buff || count == 0)
      return RES_PARERR;

    return mscReadBlocks(sector, buff, static_cast<uint32_t>(count), _msc_mount.address) ? RES_OK : RES_ERROR;
  }

  DRESULT UsbHostCore::__mscDiskWrite(uint8_t pdrv, const uint8_t* buff, uint32_t sector, unsigned count)
  {
    if (!_msc_mount.in_use || _msc_mount.pdrv != pdrv || !buff || count == 0)
      return RES_PARERR;

    return mscWriteBlocks(sector, buff, static_cast<uint32_t>(count), _msc_mount.address) ? RES_OK : RES_ERROR;
  }

  DRESULT UsbHostCore::__mscDiskIoctl(uint8_t pdrv, uint8_t cmd, void* buff)
  {
    if (!_msc_mount.in_use || _msc_mount.pdrv != pdrv)
      return RES_PARERR;

    switch (cmd)
    {
      case CTRL_SYNC:
        // Усі операції mscWriteBlocks синхронні й чекають CSW; багато USB-флешок падають на SYNCHRONIZE_CACHE_10
        return RES_OK;
      case GET_SECTOR_COUNT:
        if (!buff)
          return RES_PARERR;
        *static_cast<DWORD*>(buff) = static_cast<DWORD>(_msc_mount.block_count);
        return RES_OK;
      case GET_SECTOR_SIZE:
        if (!buff)
          return RES_PARERR;
        *static_cast<WORD*>(buff) = static_cast<WORD>(_msc_mount.block_size);
        return RES_OK;
      case GET_BLOCK_SIZE:
        if (!buff)
          return RES_PARERR;
        *static_cast<DWORD*>(buff) = 1;
        return RES_OK;
      default:
        return RES_PARERR;
    }
  }
}  // namespace pixeler

#endif  // #ifndef CONFIG_IDF_TARGET_ESP32
