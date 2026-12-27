#pragma once

#include <sdkconfig.h>

#ifndef CONFIG_IDF_TARGET_ESP32

#include <Arduino.h>
#include <class/hid/hid.h>
#include <usb/usb_host.h>

#include <cstddef>
#include <cstdint>

namespace pixeler
{
  enum UsbKeyboardLayout : uint16_t
  {
    USB_KEYBOARD_LAYOUT_EN_US = 0x0409,
    USB_KEYBOARD_LAYOUT_UK_UA = 0x0422,
  };

  enum UsbHostPort : uint8_t
  {
    USB_HOST_PORT_DEFAULT = 0,
    USB_HOST_PORT_HIGH_SPEED,
    USB_HOST_PORT_FULL_SPEED,
  };

  struct UsbHostConfig
  {
    uint32_t task_stack_size{4096};
    UBaseType_t task_priority{5};
    BaseType_t task_core{tskNO_AFFINITY};
    UsbHostPort port{USB_HOST_PORT_DEFAULT};
  };

  struct UsbDeviceInfo
  {
    const char* manufacturer{""};
    const char* product{""};
    const char* serial{""};
    usb_speed_t speed{USB_SPEED_FULL};
    uint16_t vid{0};
    uint16_t pid{0};
    uint16_t usb_version{0};
    uint16_t device_version{0};
    uint16_t configuration_total_length{0};
    uint8_t address{0};
    uint8_t parent_address{0};
    uint8_t port_id{0};
    uint8_t device_class{0};
    uint8_t device_sub_class{0};
    uint8_t device_protocol{0};
    uint8_t max_packet_size0{0};
    uint8_t configuration_value{0};
    uint8_t configuration_attributes{0};
    uint8_t configuration_max_power{0};
    uint8_t configuration_interface_count{0};
    bool supported{false};
    bool is_hub{false};
  };

  struct UsbHidReportData
  {
    const char* manufacturer{""};
    const char* product{""};
    const char* serial{""};
    const uint8_t* raw_data{nullptr};
    const uint8_t* report_data{nullptr};
    size_t raw_length{0};
    size_t report_length{0};
    uint16_t vid{0};
    uint16_t pid{0};
  };

  struct UsbKeyboardEvent : UsbHidReportData
  {
    uint16_t unicode{0};
    char utf8[4]{};
    uint8_t address{0};
    uint8_t interface_number{0};
    uint8_t keycode{0};
    uint8_t ascii{0};
    uint8_t modifiers{0};
    bool pressed{false};
    bool released{false};
    bool num_lock{false};
    bool caps_lock{false};
    bool scroll_lock{false};
  };

  struct UsbMouseEvent : UsbHidReportData
  {
    int16_t x{0};
    int16_t y{0};
    int16_t wheel{0};
    uint8_t address{0};
    uint8_t interface_number{0};
    uint8_t buttons{0};
    uint8_t previous_buttons{0};
    bool moved{false};
    bool buttons_changed{false};
  };

  struct UsbMscInquiry
  {
    char product[17]{};
    char vendor[9]{};
    char revision[5]{};
    uint8_t peripheral_device_type{0};
    bool removable{false};
  };

  struct UsbMscSense
  {
    uint8_t response_code{0};
    uint8_t sense_key{0};
    uint8_t additional_sense_code{0};
    uint8_t additional_sense_qualifier{0};
  };

  struct UsbMscBlockInfo
  {
    uint64_t block_count{0};
    uint64_t capacity_bytes{0};
    uint32_t block_size{0};
    uint8_t address{0};
    uint8_t interface_number{0};
    uint8_t lun{0};
    uint8_t max_lun{0};
  };

  void printUsbDeviceInfo(const UsbDeviceInfo& device, Print& out = Serial);
}  // namespace pixeler

// Псевдоніми зворотної сумісності для існуючих контекстів
using EspUsbHostKeyboardLayout = pixeler::UsbKeyboardLayout;
using EspUsbHostKeyboardEvent = pixeler::UsbKeyboardEvent;
using EspUsbHostMouseEvent = pixeler::UsbMouseEvent;
using EspUsbHostDeviceInfo = pixeler::UsbDeviceInfo;

static constexpr pixeler::UsbKeyboardLayout ESP_USB_HOST_KEYBOARD_LAYOUT_EN_US = pixeler::USB_KEYBOARD_LAYOUT_EN_US;
static constexpr pixeler::UsbKeyboardLayout ESP_USB_HOST_KEYBOARD_LAYOUT_UK_UA = pixeler::USB_KEYBOARD_LAYOUT_UK_UA;

#endif  // #ifndef CONFIG_IDF_TARGET_ESP32
