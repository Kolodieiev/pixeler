/**************************************************************************/
/*!
    @file     Adafruit_ADS1X15.cpp
    @author   K.Townsend (Adafruit Industries)

    @mainpage Adafruit ADS1X15 ADC Breakout Driver

    @section intro_sec Introduction

    This is a library for the Adafruit ADS1X15 ADC breakout boards.

    Adafruit invests time and resources providing this open source code,
    please support Adafruit and open-source hardware by purchasing
    products from Adafruit!

    @section author Author

    Written by Kevin "KTOWN" Townsend for Adafruit Industries.

    @section  HISTORY

    v1.0  - First release
    v1.1  - Added ADS1115 support - W. Earl
    v2.0  - Refactor - C. Nelson

    @section license License

    BSD license, all text here must be included in any redistribution
*/
/**************************************************************************/
#include "Adafruit_ADS1X15.h"

#include "bus/I2C_BusGuard.h"

static constexpr TickType_t BUS_TIMEOUT = pdMS_TO_TICKS(I2C_AWAIT_TIME_MS);
static constexpr uint32_t CONVERSION_TIMEOUT_MS = 250;  // Two periods at 8 SPS.

/**************************************************************************/
/*!
    @brief  Instantiates a new ADS1015 class w/appropriate properties
*/
/**************************************************************************/
Adafruit_ADS1015::Adafruit_ADS1015()
{
  m_bitShift = 4;
  m_gain = GAIN_TWOTHIRDS; /* +/- 6.144V range (limited to VDD +0.3V max!) */
  m_dataRate = RATE_ADS1015_1600SPS;
}

/**************************************************************************/
/*!
    @brief  Instantiates a new ADS1115 class w/appropriate properties
*/
/**************************************************************************/
Adafruit_ADS1115::Adafruit_ADS1115()
{
  m_bitShift = 0;
  m_gain = GAIN_TWOTHIRDS; /* +/- 6.144V range (limited to VDD +0.3V max!) */
  m_dataRate = RATE_ADS1115_128SPS;
}

/**************************************************************************/
/*!
    @brief  Sets up the HW (reads coefficients values, etc.)

    @param i2c_addr I2C address of device

    @return true if successful, otherwise false
*/
/**************************************************************************/
bool Adafruit_ADS1X15::begin(uint8_t i2c_addr, pixeler::I2C_Bus* bus)
{
  _i2c = bus ? bus : pixeler::I2C_Bus::getBus(0);
  if (!_i2c)
  {
    _error = Error::I2C_FAILURE;
    return false;
  }

  _i2c_addr = i2c_addr;
  const pixeler::I2C_BusGuard lock(*_i2c, BUS_TIMEOUT);
  const bool ready = lock && (_i2c->isInited() || _i2c->begin(PIN_I2C_SDA, PIN_I2C_SCL));
  const bool connected = ready && _i2c->hasConnect(_i2c_addr);
  _error = connected ? Error::NONE : Error::I2C_FAILURE;
  return connected;
}

Adafruit_ADS1X15::Error Adafruit_ADS1X15::getLastError() const
{
  return _error;
}

/**************************************************************************/
/*!
    @brief  Sets the gain and input voltage range

    @param gain gain setting to use
*/
/**************************************************************************/
void Adafruit_ADS1X15::setGain(adsGain_t gain)
{
  m_gain = gain;
}

/**************************************************************************/
/*!
    @brief  Gets a gain and input voltage range

    @return the gain setting
*/
/**************************************************************************/
adsGain_t Adafruit_ADS1X15::getGain()
{
  return m_gain;
}

/**************************************************************************/
/*!
    @brief  Sets the data rate

    @param rate the data rate to use
*/
/**************************************************************************/
void Adafruit_ADS1X15::setDataRate(uint16_t rate)
{
  m_dataRate = rate;
}

/**************************************************************************/
/*!
    @brief  Gets the current data rate

    @return the data rate
*/
/**************************************************************************/
uint16_t Adafruit_ADS1X15::getDataRate()
{
  return m_dataRate;
}

/**************************************************************************/
/*!
    @brief  Gets a single-ended ADC reading from the specified channel

    @param channel ADC channel to read

    @return the ADC reading
*/
/**************************************************************************/
int16_t Adafruit_ADS1X15::readADC_SingleEnded(uint8_t channel)
{
  if (channel > 3)
  {
    _error = Error::INVALID_CHANNEL;
    return 0;
  }

  return readSingleConversion(MUX_BY_CHANNEL[channel]);
}

int16_t Adafruit_ADS1X15::readSingleConversion(uint16_t mux)
{
  startADCReading(mux, false);
  if (_error != Error::NONE)
    return 0;

  const uint32_t start = millis();
  while (!conversionComplete())
  {
    if (_error != Error::NONE)
      return 0;

    if (millis() - start >= CONVERSION_TIMEOUT_MS)
    {
      _error = Error::CONVERSION_TIMEOUT;
      return 0;
    }
  }

  return getLastConversionResults();
}

/**************************************************************************/
/*!
    @brief  Reads the conversion results, measuring the voltage
            difference between the P (AIN0) and N (AIN1) input.  Generates
            a signed value since the difference can be either
            positive or negative.

    @return the ADC reading
*/
/**************************************************************************/
int16_t Adafruit_ADS1X15::readADC_Differential_0_1()
{
  return readSingleConversion(ADS1X15_REG_CONFIG_MUX_DIFF_0_1);
}

/**************************************************************************/
/*!
    @brief  Reads the conversion results, measuring the voltage
            difference between the P (AIN0) and N (AIN3) input.  Generates
            a signed value since the difference can be either
            positive or negative.
    @return the ADC reading
*/
/**************************************************************************/
int16_t Adafruit_ADS1X15::readADC_Differential_0_3()
{
  return readSingleConversion(ADS1X15_REG_CONFIG_MUX_DIFF_0_3);
}

/**************************************************************************/
/*!
    @brief  Reads the conversion results, measuring the voltage
            difference between the P (AIN1) and N (AIN3) input.  Generates
            a signed value since the difference can be either
            positive or negative.
    @return the ADC reading
*/
/**************************************************************************/
int16_t Adafruit_ADS1X15::readADC_Differential_1_3()
{
  return readSingleConversion(ADS1X15_REG_CONFIG_MUX_DIFF_1_3);
}

/**************************************************************************/
/*!
    @brief  Reads the conversion results, measuring the voltage
            difference between the P (AIN2) and N (AIN3) input.  Generates
            a signed value since the difference can be either
            positive or negative.

    @return the ADC reading
*/
/**************************************************************************/
int16_t Adafruit_ADS1X15::readADC_Differential_2_3()
{
  return readSingleConversion(ADS1X15_REG_CONFIG_MUX_DIFF_2_3);
}

/**************************************************************************/
/*!
    @brief  Sets up the comparator to operate in basic mode, causing the
            ALERT/RDY pin to assert (go from high to low) when the ADC
            value exceeds the specified threshold.

            This will also set the ADC in continuous conversion mode.

    @param channel ADC channel to use
    @param threshold comparator threshold
*/
/**************************************************************************/
void Adafruit_ADS1X15::startComparator_SingleEnded(uint8_t channel,
                                                   int16_t threshold)
{
  if (channel > 3)
  {
    _error = Error::INVALID_CHANNEL;
    return;
  }

  // Start with default values
  uint16_t config =
      ADS1X15_REG_CONFIG_CQUE_1CONV |    // Comparator enabled and asserts on 1
                                         // match
      ADS1X15_REG_CONFIG_CLAT_LATCH |    // Latching mode
      ADS1X15_REG_CONFIG_CPOL_ACTVLOW |  // Alert/Rdy active low   (default val)
      ADS1X15_REG_CONFIG_CMODE_TRAD |    // Traditional comparator (default val)
      ADS1X15_REG_CONFIG_MODE_CONTIN;    // Continuous conversion mode

  // Set PGA/voltage range
  config |= m_gain;

  // Set data rate
  config |= m_dataRate;

  config |= MUX_BY_CHANNEL[channel];

  // Set the high threshold register
  // Shift 12-bit results left 4 bits for the ADS1015
  writeRegister(ADS1X15_REG_POINTER_HITHRESH, static_cast<uint16_t>(threshold) << m_bitShift);
  if (_error != Error::NONE)
    return;

  // Write config register to the ADC
  writeRegister(ADS1X15_REG_POINTER_CONFIG, config);
}

/**************************************************************************/
/*!
    @brief  In order to clear the comparator, we need to read the
            conversion results.  This function reads the last conversion
            results without changing the config value.

    @return the last ADC reading
*/
/**************************************************************************/
int16_t Adafruit_ADS1X15::getLastConversionResults()
{
  // Read the conversion results
  uint16_t res = readRegister(ADS1X15_REG_POINTER_CONVERT) >> m_bitShift;
  if (m_bitShift == 0)
  {
    return (int16_t)res;
  }
  else
  {
    // Shift 12-bit results right 4 bits for the ADS1015,
    // making sure we keep the sign bit intact
    if (res > 0x07FF)
    {
      // negative number - extend the sign to 16th bit
      res |= 0xF000;
    }
    return (int16_t)res;
  }
}

/**************************************************************************/
/*!
    @brief  Return the current fs range for the configured gain

    @return the fsRange for the configured gain, or zero.
            Zero should not be possible thereby indicating error
*/
/**************************************************************************/
float Adafruit_ADS1X15::getFsRange()
{
  // see data sheet Table 3
  switch (m_gain)
  {
    case GAIN_TWOTHIRDS:
      return 6.144f;
      break;
    case GAIN_ONE:
      return 4.096f;
      break;
    case GAIN_TWO:
      return 2.048f;
      break;
    case GAIN_FOUR:
      return 1.024f;
      break;
    case GAIN_EIGHT:
      return 0.512f;
      break;
    case GAIN_SIXTEEN:
      return 0.256f;
      break;
    default:
      return 0.0f;
  }
}

/**************************************************************************/
/*!
    @brief  Compute volts for the given raw counts.

    @param counts the ADC reading in raw counts

    @return the ADC reading in volts
*/
/**************************************************************************/
float Adafruit_ADS1X15::computeVolts(int16_t counts)
{
  return counts * (getFsRange() / (32768 >> m_bitShift));
}

/**************************************************************************/
/*!
    @brief  Non-blocking start conversion function

    Call getLastConversionResults() once conversionComplete() returns true.
    In continuous mode, getLastConversionResults() will always return the
    latest result.
    ALERT/RDY pin is set to RDY mode, and a 8us pulse is generated every
    time new data is ready.

    @param mux mux field value
    @param continuous continuous if set, otherwise single shot
*/
/**************************************************************************/
void Adafruit_ADS1X15::startADCReading(uint16_t mux, bool continuous)
{
  // Start with default values
  uint16_t config =
      ADS1X15_REG_CONFIG_CQUE_1CONV |    // Set CQUE to any value other than
                                         // None so we can use it in RDY mode
      ADS1X15_REG_CONFIG_CLAT_NONLAT |   // Non-latching (default val)
      ADS1X15_REG_CONFIG_CPOL_ACTVLOW |  // Alert/Rdy active low   (default val)
      ADS1X15_REG_CONFIG_CMODE_TRAD;     // Traditional comparator (default val)

  if (continuous)
  {
    config |= ADS1X15_REG_CONFIG_MODE_CONTIN;
  }
  else
  {
    config |= ADS1X15_REG_CONFIG_MODE_SINGLE;
  }

  // Set PGA/voltage range
  config |= m_gain;

  // Set data rate
  config |= m_dataRate;

  // Set channels
  config |= mux;

  // Set 'start single-conversion' bit
  config |= ADS1X15_REG_CONFIG_OS_SINGLE;

  // Write config register to the ADC
  writeRegister(ADS1X15_REG_POINTER_CONFIG, config);
  if (_error != Error::NONE)
    return;

  // Set ALERT/RDY to RDY mode.
  writeRegister(ADS1X15_REG_POINTER_HITHRESH, 0x8000);
  if (_error != Error::NONE)
    return;

  writeRegister(ADS1X15_REG_POINTER_LOWTHRESH, 0x0000);
}

/**************************************************************************/
/*!
    @brief  Returns true if conversion is complete, false otherwise.

    @return True if conversion is complete, false otherwise.
*/
/**************************************************************************/
bool Adafruit_ADS1X15::conversionComplete()
{
  return (readRegister(ADS1X15_REG_POINTER_CONFIG) & 0x8000) != 0;
}

/**************************************************************************/
/*!
    @brief  Writes 16-bits to the specified destination register

    @param reg register address to write to
    @param value value to write to register
*/
/**************************************************************************/
void Adafruit_ADS1X15::writeRegister(uint8_t reg, uint16_t value)
{
  const uint8_t data[] = {static_cast<uint8_t>(value >> 8), static_cast<uint8_t>(value)};
  const pixeler::I2C_BusGuard lock(*_i2c, BUS_TIMEOUT);
  const bool written = lock && _i2c->writeRegister8(_i2c_addr, reg, data, sizeof(data));
  _error = written ? Error::NONE : Error::I2C_FAILURE;
}

/**************************************************************************/
/*!
    @brief  Read 16-bits from the specified destination register

    @param reg register address to read from

    @return 16 bit register value read
*/
/**************************************************************************/
uint16_t Adafruit_ADS1X15::readRegister(uint8_t reg)
{
  uint8_t data[2];
  const pixeler::I2C_BusGuard lock(*_i2c, BUS_TIMEOUT);
  if (!lock || !_i2c->readRegister8(_i2c_addr, reg, data, sizeof(data)))
  {
    _error = Error::I2C_FAILURE;
    return 0;
  }

  _error = Error::NONE;
  return (data[0] << 8) | data[1];
}
