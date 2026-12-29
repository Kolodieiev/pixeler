#include "SPI_Bus.h"

#include <inttypes.h>

namespace pixeler
{
  std::unordered_map<uint8_t, SPI_Bus::BusEntry> SPI_Bus::_spi_map;

  bool SPI_Bus::init(uint8_t bus_num, int8_t sclk_pin, int8_t miso_pin, int8_t mosi_pin, uint32_t freq)
  {
    if (sclk_pin < 0 || miso_pin < 0 || mosi_pin < 0 || freq == 0)
    {
      log_e("Некоректні параметри ініціалізації SPI для порту %u. SCLK: %i, MISO: %i, MOSI: %i, FREQ: %" PRIu32, bus_num, sclk_pin, miso_pin, mosi_pin, freq);
      return false;
    }

    auto it = _spi_map.find(bus_num);
    if (it != _spi_map.end())
    {
      BusEntry& entry = it->second;
      if (entry.sclk_pin != sclk_pin || entry.miso_pin != miso_pin || entry.mosi_pin != mosi_pin)
      {
        log_e("Шина SPI %u вже ініціалізована з іншими пінами (поточні: SCLK=%i, MISO=%i, MOSI=%i; запитані: SCLK=%i, MISO=%i, MOSI=%i)",
              bus_num, entry.sclk_pin, entry.miso_pin, entry.mosi_pin, sclk_pin, miso_pin, mosi_pin);
        return false;
      }

      if (entry.freq != freq)
      {
        const uint32_t min_freq = freq < entry.freq ? freq : entry.freq;
        log_i("Шина SPI %u: запитано іншу частоту (%" PRIu32 " Гц замість %" PRIu32 " Гц). Встановлено меншу: %" PRIu32 " Гц", bus_num, freq, entry.freq, min_freq);
        if (min_freq < entry.freq)
        {
          entry.freq = min_freq;
          entry.clock_div = spiFrequencyToClockDiv(entry.spi->bus(), min_freq);
          spiSetClockDiv(entry.spi->bus(), entry.clock_div);
        }
      }

      ++entry.ref_count;
      return true;
    }

    SPIClass* spi = nullptr;
    try
    {
      spi = new SPIClass(bus_num);
    }
    catch (const std::bad_alloc& e)
    {
      log_e("%s", e.what());
      esp_restart();
    }

    if (!spi->begin(sclk_pin, miso_pin, mosi_pin))
    {
      log_e("Помилка ініціалізації SPI для порту %u. SCLK: %i, MISO: %i, MOSI: %i", bus_num, sclk_pin, miso_pin, mosi_pin);
      delete spi;
      return false;
    }

    spiSSDisable(spi->bus());
    spiSSClear(spi->bus());
    const uint32_t clock_div = spiFrequencyToClockDiv(spi->bus(), freq);
    spiSetClockDiv(spi->bus(), clock_div);
    _spi_map.insert({bus_num, BusEntry{spi, 1, freq, clock_div, sclk_pin, miso_pin, mosi_pin}});
    log_i("SPI успішно ініціалізовано для порту %u. SCLK: %i, MISO: %i, MOSI: %i, FREQ: %" PRIu32 " Гц", bus_num, sclk_pin, miso_pin, mosi_pin, freq);
    return true;
  }

  void SPI_Bus::deinitBus(uint8_t bus_num)
  {
    auto it = _spi_map.find(bus_num);
    if (it == _spi_map.end())
      return;

    if (it->second.ref_count > 1)
    {
      --it->second.ref_count;
      return;
    }

    it->second.spi->end();
    delete it->second.spi;
    _spi_map.erase(it);
  }

  SPIClass* SPI_Bus::getSpi4Bus(uint8_t bus_num)
  {
    auto it = _spi_map.find(bus_num);
    if (it == _spi_map.end())
      return nullptr;

    return it->second.spi;
  }

  uint32_t SPI_Bus::getFreq4Bus(uint8_t bus_num)
  {
    auto it = _spi_map.find(bus_num);
    if (it == _spi_map.end())
      return 0;

    return it->second.freq;
  }

  const uint32_t* SPI_Bus::getClockDivPtr4Bus(uint8_t bus_num)
  {
    auto it = _spi_map.find(bus_num);
    if (it == _spi_map.end())
      return nullptr;

    return &it->second.clock_div;
  }
}  // namespace pixeler
