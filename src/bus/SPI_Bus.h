/**
 * @file SPI_Bus.h
 * @brief Менеджер ініціалізції та деініціалізації пристроїв SPI
 * @details Ініціалізує та деініціалізує пристрої SPI.
 * Слідкує, щоб не виникало повторної ініціалізації раніше ініціалізованої шини.
 */

#pragma once
#include <SPI.h>

#include <unordered_map>

#include "defines.h"

namespace pixeler
{
  class SPI_Bus
  {
  public:
    /**
     * @brief Ініціалізує шину SPI або збільшує лічильник її користувачів, якщо шину вже ініціалізовано.
     * При повторній ініціалізації з іншою частотою встановлює меншу з частот.
     *
     * @param bus_num Номер модуля SPI. HSPI/VSPI/FSPI тощо.
     * @param sclk_pin Номер піна CLK. Повинен бути >= 0.
     * @param miso_pin Номер піна MISO. Повинен бути >= 0.
     * @param mosi_pin Номер піна MOSI. Повинен бути >= 0.
     * @param freq Бажана частота шини SPI у Гц. Повинна бути > 0.
     * @return true - Якщо шину було успішно ініціалізовано або вона вже активна з тими самими пінами.
     * @return false - Якщо передано некоректні параметри, піни конфліктують з уже ініціалізованою шиною або сталася помилка ініціалізації.
     */
    static bool init(uint8_t bus_num, int8_t sclk_pin, int8_t miso_pin, int8_t mosi_pin, uint32_t freq);

    /**
     * @brief Зменшує лічильник користувачів шини SPI та деініціалізує її, коли лічильник досягає 0.
     *
     * @param bus_num Номер модуля SPI. HSPI/VSPI/FSPI тощо.
     */
    static void deinitBus(uint8_t bus_num);

    /**
     * @brief Повертає вказівник на ініціалізовану раніше шину SPI для вказаного модуля.
     *
     * @param bus_num Номер модуля SPI. HSPI/VSPI/FSPI тощо.
     * @return SPIClass* - Якщо шину для вказаного модуля було ініціалізовано раніше.
     * @return nullptr - Інакше.
     */
    static SPIClass* getSpi4Bus(uint8_t bus_num);

    /**
     * @brief Повертає поточну узгоджену частоту шини SPI у Гц.
     *
     * @param bus_num Номер модуля SPI. HSPI/VSPI/FSPI тощо.
     * @return uint32_t - Частота шини у Гц або 0, якщо шину не ініціалізовано.
     */
    static uint32_t getFreq4Bus(uint8_t bus_num);

    /**
     * @brief Повертає вказівник на актуальний дільник тактової частоти шини SPI.
     *
     * @param bus_num Номер модуля SPI. HSPI/VSPI/FSPI тощо.
     * @return const uint32_t* - Вказівник на дільник частоти або nullptr, якщо шину не ініціалізовано.
     */
    static const uint32_t* getClockDivPtr4Bus(uint8_t bus_num);

    SPI_Bus(const SPI_Bus&) = delete;
    SPI_Bus& operator=(const SPI_Bus&) = delete;
    SPI_Bus(SPI_Bus&&) = delete;
    SPI_Bus& operator=(SPI_Bus&&) = delete;

  private:
    struct BusEntry
    {
      SPIClass* spi{nullptr};
      uint32_t ref_count{0};
      uint32_t freq{0};
      uint32_t clock_div{0};
      int8_t sclk_pin{-1};
      int8_t miso_pin{-1};
      int8_t mosi_pin{-1};
    };

    SPI_Bus() {}
    static std::unordered_map<uint8_t, BusEntry> _spi_map;
  };
}  // namespace pixeler
