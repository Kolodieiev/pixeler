#include "E22MLoRaAdapter.h"

#include "config/lora_wt_config.h"

namespace
{
  pixeler::SpiPinConfig buildSpiConfig()
  {
    pixeler::SpiPinConfig cfg{};
    cfg.spi = &SPI;
    cfg.spi_freq_hz = 8000000u;
    cfg.pin_sck = PIN_LORA_SPI_SCK;
    cfg.pin_miso = PIN_LORA_SPI_MISO;
    cfg.pin_mosi = PIN_LORA_SPI_MOSI;
    cfg.pin_cs = PIN_LORA_SPI_CS;
    cfg.pin_rst = PIN_LORA_SPI_RST;
    cfg.pin_busy = PIN_LORA_SPI_BUSY;
    cfg.pin_dio1 = PIN_LORA_SPI_DIO1;
    cfg.pin_rxen = PIN_LORA_SPI_RXEN;
    cfg.pin_txen = PIN_LORA_SPI_TXEN;
    cfg.init_spi_bus = true;
    cfg.use_dio2_rf_switch = (PIN_LORA_SPI_TXEN < 0);
    return cfg;
  }
}  // namespace

E22MLoRaAdapter::E22MLoRaAdapter() : _radio{buildSpiConfig()}
{
}

E22MLoRaAdapter::~E22MLoRaAdapter()
{
  _radio.end();
}

bool E22MLoRaAdapter::init()
{
  return _radio.init();
}

void E22MLoRaAdapter::end()
{
  _radio.end();
}

bool E22MLoRaAdapter::applyRadioConfig(uint8_t channel,
                                       pixeler::ILoRa::AirDataRate air_rate,
                                       pixeler::ILoRa::TransmitPower tx_power)
{
  if (!_radio.isInited())
    return false;

  _radio.setChannel(channel);
  _radio.setAirDataRate(air_rate);
  _radio.setTransmitPower(tx_power);
  _radio.setCrcEnabled(true);

  if (!_radio.applySettings(false))
    return false;

  _radio.setMode(pixeler::ILoRa::MODE_NORMAL);
  return _radio.getMode() == pixeler::ILoRa::MODE_NORMAL;
}

void E22MLoRaAdapter::setActive(bool active)
{
  _radio.setMode(active ? pixeler::ILoRa::MODE_NORMAL : pixeler::ILoRa::MODE_SLEEP);
}

bool E22MLoRaAdapter::sendPacket(const uint8_t* data, uint8_t len)
{
  return _radio.sendPacket(data, len);
}

bool E22MLoRaAdapter::packetAvailable()
{
  return _radio.packetAvailable();
}

uint8_t E22MLoRaAdapter::readPacket(uint8_t* out_buff, uint8_t max_len)
{
  return _radio.readPacket(out_buff, max_len);
}

void E22MLoRaAdapter::flushRx()
{
  _radio.flushRx();
}

lora_wt::LoraHardwareType E22MLoRaAdapter::getHardwareType() const
{
  return lora_wt::LORA_HW_E22M;
}

uint8_t E22MLoRaAdapter::getMaxChannel() const
{
  return _radio.getMaxChannel();
}

uint8_t E22MLoRaAdapter::getMinAirRate() const
{
  return static_cast<uint8_t>(_radio.getMinAirDataRate());
}

uint8_t E22MLoRaAdapter::getMaxAirRate() const
{
  return static_cast<uint8_t>(_radio.getMaxAirDataRate());
}

int16_t E22MLoRaAdapter::getLastRssi() const
{
  return _radio.getLastRssi();
}

int8_t E22MLoRaAdapter::getLastSnr() const
{
  return _radio.getLastSnr();
}

bool E22MLoRaAdapter::isHardwareOk() const
{
  return _radio.isInited();
}
