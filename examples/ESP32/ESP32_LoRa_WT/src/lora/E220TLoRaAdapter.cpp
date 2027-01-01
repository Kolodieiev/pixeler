#include "E220TLoRaAdapter.h"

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

E220TLoRaAdapter::E220TLoRaAdapter() : _radio{buildUartConfig()}
{
}

E220TLoRaAdapter::~E220TLoRaAdapter()
{
  _radio.end();
}

bool E220TLoRaAdapter::init()
{
  _radio.setFramingEnabled(true);
  return _radio.init();
}

void E220TLoRaAdapter::end()
{
  _radio.end();
}

bool E220TLoRaAdapter::applyRadioConfig(uint8_t channel,
                                        pixeler::ILoRa::AirDataRate air_rate,
                                        pixeler::ILoRa::TransmitPower tx_power)
{
  if (!_radio.isInited())
    return false;

  _radio.setChannel(channel);
  _radio.setAirDataRate(air_rate);
  _radio.setTransmitPower(tx_power);
  _radio.setLbtEnabled(false);
  _radio.setCryptKey(0u);

  if (!_radio.applySettings(false))
    return false;

  _radio.setMode(pixeler::ILoRa::MODE_NORMAL);
  return _radio.getMode() == pixeler::ILoRa::MODE_NORMAL;
}

void E220TLoRaAdapter::setActive(bool active)
{
  _radio.setMode(active ? pixeler::ILoRa::MODE_NORMAL : pixeler::ILoRa::MODE_SLEEP);
}

bool E220TLoRaAdapter::sendPacket(const uint8_t* data, uint8_t len)
{
  return _radio.sendPacket(data, len);
}

bool E220TLoRaAdapter::packetAvailable()
{
  return _radio.packetAvailable();
}

uint8_t E220TLoRaAdapter::readPacket(uint8_t* out_buff, uint8_t max_len)
{
  return _radio.readPacket(out_buff, max_len);
}

void E220TLoRaAdapter::flushRx()
{
  _radio.flushRx();
}

lora_wt::LoraHardwareType E220TLoRaAdapter::getHardwareType() const
{
  return lora_wt::LORA_HW_E220T;
}

uint8_t E220TLoRaAdapter::getMaxChannel() const
{
  return _radio.getMaxChannel();
}

uint8_t E220TLoRaAdapter::getMinAirRate() const
{
  return static_cast<uint8_t>(_radio.getMinAirDataRate());
}

uint8_t E220TLoRaAdapter::getMaxAirRate() const
{
  return static_cast<uint8_t>(_radio.getMaxAirDataRate());
}

int16_t E220TLoRaAdapter::getLastRssi() const
{
  return _radio.getLastRssi();
}

int8_t E220TLoRaAdapter::getLastSnr() const
{
  return _radio.getLastSnr();
}

bool E220TLoRaAdapter::isHardwareOk() const
{
  return _radio.isInited();
}
