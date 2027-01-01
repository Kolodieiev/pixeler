#include "E32LoRaAdapter.h"

#include "config/lora_wt_config.h"

namespace
{
  pixeler::UartPinConfig buildUartConfig()
  {
    pixeler::UartPinConfig cfg{};
    cfg.serial = &Serial2;
    cfg.pin_rx = PIN_LORA_UART_RX;
    cfg.pin_tx = PIN_LORA_UART_TX;
    cfg.pin_m0 = PIN_LORA_UART_M0;
    cfg.pin_m1 = PIN_LORA_UART_M1;
    cfg.pin_aux = PIN_LORA_UART_AUX;
    return cfg;
  }
}  // namespace

E32LoRaAdapter::E32LoRaAdapter() : _radio{buildUartConfig()}
{
}

E32LoRaAdapter::~E32LoRaAdapter()
{
  _radio.end();
}

bool E32LoRaAdapter::init()
{
  _radio.setFramingEnabled(true);
  return _radio.init();
}

void E32LoRaAdapter::end()
{
  _radio.end();
}

bool E32LoRaAdapter::applyRadioConfig(uint8_t channel,
                                      pixeler::ILoRa::AirDataRate air_rate,
                                      pixeler::ILoRa::TransmitPower tx_power)
{
  if (!_radio.isInited())
    return false;

  _radio.setChannel(channel);
  _radio.setAirDataRate(air_rate);
  _radio.setTransmitPower(tx_power);
  _radio.setFecEnabled(true);

  if (!_radio.applySettings(false))
    return false;

  _radio.setMode(pixeler::ILoRa::MODE_NORMAL);
  return _radio.getMode() == pixeler::ILoRa::MODE_NORMAL;
}

void E32LoRaAdapter::setActive(bool active)
{
  _radio.setMode(active ? pixeler::ILoRa::MODE_NORMAL : pixeler::ILoRa::MODE_SLEEP);
}

bool E32LoRaAdapter::sendPacket(const uint8_t* data, uint8_t len)
{
  return _radio.sendPacket(data, len);
}

bool E32LoRaAdapter::packetAvailable()
{
  return _radio.packetAvailable();
}

uint8_t E32LoRaAdapter::readPacket(uint8_t* out_buff, uint8_t max_len)
{
  return _radio.readPacket(out_buff, max_len);
}

void E32LoRaAdapter::flushRx()
{
  _radio.flushRx();
}

lora_wt::LoraHardwareType E32LoRaAdapter::getHardwareType() const
{
  return lora_wt::LORA_HW_E32;
}

uint8_t E32LoRaAdapter::getMaxChannel() const
{
  return _radio.getMaxChannel();
}

uint8_t E32LoRaAdapter::getMinAirRate() const
{
  return static_cast<uint8_t>(_radio.getMinAirDataRate());
}

uint8_t E32LoRaAdapter::getMaxAirRate() const
{
  return static_cast<uint8_t>(_radio.getMaxAirDataRate());
}

int16_t E32LoRaAdapter::getLastRssi() const
{
  return _radio.getLastRssi();
}

int8_t E32LoRaAdapter::getLastSnr() const
{
  return _radio.getLastSnr();
}

bool E32LoRaAdapter::isHardwareOk() const
{
  return _radio.isInited();
}
