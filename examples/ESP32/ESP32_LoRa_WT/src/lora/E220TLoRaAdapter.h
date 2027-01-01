/**
 * @file E220TLoRaAdapter.h
 * @brief Адаптер для UART-модуля LoRa E220-400T22D (LLCC68).
 */
#pragma once

#include "ILoRaAdapter.h"
#include "lib/lora/LRE220T.h"

class E220TLoRaAdapter final : public ILoRaAdapter
{
public:
  E220TLoRaAdapter();
  ~E220TLoRaAdapter() override;

  bool init() override;
  void end() override;
  bool applyRadioConfig(uint8_t channel,
                        pixeler::ILoRa::AirDataRate air_rate,
                        pixeler::ILoRa::TransmitPower tx_power) override;
  void setActive(bool active) override;
  bool sendPacket(const uint8_t* data, uint8_t len) override;
  bool packetAvailable() override;
  uint8_t readPacket(uint8_t* out_buff, uint8_t max_len) override;
  void flushRx() override;
  lora_wt::LoraHardwareType getHardwareType() const override;
  uint8_t getMaxChannel() const override;
  uint8_t getMinAirRate() const override;
  uint8_t getMaxAirRate() const override;
  int16_t getLastRssi() const override;
  int8_t getLastSnr() const override;
  bool isHardwareOk() const override;

private:
  pixeler::LRE220T _radio;
};
