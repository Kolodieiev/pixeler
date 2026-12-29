/*
 * start rewrite from:
 * https://github.com/espressif/arduino-esp32.git
 */
#include "Arduino_ESP32SPI.h"

#if defined(ESP32) && (CONFIG_IDF_TARGET_ESP32 || CONFIG_IDF_TARGET_ESP32S3 || CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31)

#include "bus/SPI_Bus.h"

struct spi_struct_t
{
  volatile spi_dev_t* dev;
#if !CONFIG_DISABLE_HAL_LOCKS
  SemaphoreHandle_t lock;
#endif
  uint8_t num;
  int8_t sck;
  int8_t miso;
  int8_t mosi;
  int8_t ss;
  bool ss_invert;
#if CONFIG_IDF_TARGET_ESP32P4
  uint8_t clk_src;
  uint32_t last_clock_div;
  uint8_t last_clk_src;
#endif
};

/**
 * @brief Arduino_ESP32SPI
 */
Arduino_ESP32SPI::Arduino_ESP32SPI(
    int8_t dc /* = GFX_NOT_DEFINED */,
    int8_t cs /* = GFX_NOT_DEFINED */,
    int8_t sck /* = GFX_NOT_DEFINED */,
    int8_t mosi /* = GFX_NOT_DEFINED */,
    int8_t miso /* = GFX_NOT_DEFINED */,
    uint8_t _spi_num /* = VSPI for ESP32, FSPI for S3/P4/S31 */)
    : _spi_num(_spi_num), _dc(dc)
{
#if CONFIG_IDF_TARGET_ESP32
  if (sck == GFX_NOT_DEFINED && miso == GFX_NOT_DEFINED && mosi == GFX_NOT_DEFINED && cs == GFX_NOT_DEFINED)
  {
    _sck = (_spi_num == VSPI) ? SCK : 14;
    _miso = (_spi_num == VSPI) ? MISO : 12;
    _mosi = (_spi_num == VSPI) ? MOSI : 13;
    _cs = (_spi_num == VSPI) ? SS : 15;
  }
  else
  {
    _sck = sck;
    _miso = miso;
    _mosi = mosi;
    _cs = cs;
  }
#else
  if (sck == GFX_NOT_DEFINED && miso == GFX_NOT_DEFINED && mosi == GFX_NOT_DEFINED && cs == GFX_NOT_DEFINED)
  {
    _sck = SCK;
    _miso = MISO;
    _mosi = MOSI;
    _cs = SS;
  }
  else
  {
    _sck = sck;
    _miso = miso;
    _mosi = mosi;
    _cs = cs;
  }
#endif
}

Arduino_ESP32SPI::~Arduino_ESP32SPI()
{
  if (_buffer)
  {
    heap_caps_free(_buffer);
    _buffer = nullptr;
  }

  if (_spi)
  {
    pixeler::SPI_Bus::deinitBus(_spi_num);
    _spi = nullptr;
    _clock_div = nullptr;
  }
}

/**
 * @brief begin
 *
 * @param speed
 * @param dataMode
 * @return true
 * @return false
 */
bool Arduino_ESP32SPI::begin(int32_t speed, int8_t dataMode)
{
  // set SPI parameters
  _speed = (speed == GFX_NOT_DEFINED) ? SPI_DEFAULT_FREQ : speed;
  _dataMode = (dataMode == GFX_NOT_DEFINED) ? SPI_MODE0 : dataMode;

  // set pin mode
  if (_dc != GFX_NOT_DEFINED)
  {
    pinMode(_dc, OUTPUT);
    digitalWrite(_dc, HIGH);  // Data mode
  }
  if (_cs != GFX_NOT_DEFINED)
  {
    pinMode(_cs, OUTPUT);
    digitalWrite(_cs, HIGH);  // disable chip select
  }

  // set fastIO variables
  if (_dc >= 32)
  {
    _dcPinMask = digitalPinToBitMask(_dc);
    _dcPortSet = (PORTreg_t)GPIO_OUT1_W1TS_REG;
    _dcPortClr = (PORTreg_t)GPIO_OUT1_W1TC_REG;
  }
  else if (_dc != GFX_NOT_DEFINED)
  {
    _dcPinMask = digitalPinToBitMask(_dc);
    _dcPortSet = (PORTreg_t)GPIO_OUT_W1TS_REG;
    _dcPortClr = (PORTreg_t)GPIO_OUT_W1TC_REG;
  }

  if (_cs >= 32)
  {
    _csPinMask = digitalPinToBitMask(_cs);
    _csPortSet = (PORTreg_t)GPIO_OUT1_W1TS_REG;
    _csPortClr = (PORTreg_t)GPIO_OUT1_W1TC_REG;
  }
  else if (_cs != GFX_NOT_DEFINED)
  {
    _csPinMask = digitalPinToBitMask(_cs);
    _csPortSet = (PORTreg_t)GPIO_OUT_W1TS_REG;
    _csPortClr = (PORTreg_t)GPIO_OUT_W1TC_REG;
  }

  if (!_spi)
  {
    if (!pixeler::SPI_Bus::init(_spi_num, _sck, _miso, _mosi, static_cast<uint32_t>(_speed)))
      return false;

    SPIClass* spi_bus = pixeler::SPI_Bus::getSpi4Bus(_spi_num);
    const uint32_t* clock_div = pixeler::SPI_Bus::getClockDivPtr4Bus(_spi_num);
    if (!spi_bus || !spi_bus->bus() || !clock_div)
    {
      pixeler::SPI_Bus::deinitBus(_spi_num);
      return false;
    }

    _spi = spi_bus->bus();
    _clock_div = clock_div;
  }

  if (!_buffer)
    _buffer = static_cast<uint8_t*>(heap_caps_aligned_alloc(16, ESP32SPI_MAX_PIXELS_AT_ONCE * 2, MALLOC_CAP_DMA));

  if (!_buffer)
  {
    pixeler::SPI_Bus::deinitBus(_spi_num);
    _spi = nullptr;
    _clock_div = nullptr;
    return false;
  }

  return true;
}

/**
 * @brief beginWrite
 */
void Arduino_ESP32SPI::beginWrite()
{
  _data_buf_bit_idx = 0;
  _buffer[0] = 0;

  spiTransaction(_spi, *_clock_div, _dataMode, _bitOrder);

  _spi->dev->user.usr_command = 0;
  _spi->dev->user.usr_addr = 0;
  _spi->dev->user.usr_dummy = 0;
  _spi->dev->user.usr_mosi = 1;
  const uint8_t has_miso = _miso != GFX_NOT_DEFINED ? 1 : 0;
  _spi->dev->user.usr_miso = has_miso;
  _spi->dev->user.doutdin = has_miso;

  if (_dc != GFX_NOT_DEFINED)
    DC_HIGH();

  CS_LOW();
}

/**
 * @brief endWrite
 */
void Arduino_ESP32SPI::endWrite()
{
  if (_data_buf_bit_idx > 0)
    flush_data_buf();

  CS_HIGH();
  spiEndTransaction(_spi);
}

/**
 * @brief writeCommand
 *
 * @param c
 */
void Arduino_ESP32SPI::writeCommand(uint8_t c)
{
  if (_dc == GFX_NOT_DEFINED)  // 9-bit SPI
  {
    WRITE9BIT(c);
  }
  else
  {
    if (_data_buf_bit_idx > 0)
    {
      flush_data_buf();
    }

    DC_LOW();

#if CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31
    _spi->dev->data_buf[0].val = c;
#else
    _spi->dev->data_buf[0] = c;
#endif
    POLL(7);

    DC_HIGH();
  }
}

/**
 * @brief writeCommand16
 *
 * @param c
 */
void Arduino_ESP32SPI::writeCommand16(uint16_t c)
{
  if (_dc == GFX_NOT_DEFINED)  // 9-bit SPI
  {
    WRITE9BIT(c >> 8);
    WRITE9BIT(c & 0xFF);
  }
  else
  {
    if (_data_buf_bit_idx > 0)
    {
      flush_data_buf();
    }

    DC_LOW();

#if CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31
    MSB_16_SET(_spi->dev->data_buf[0].val, c);
#else
    MSB_16_SET(_spi->dev->data_buf[0], c);
#endif
    POLL(15);

    DC_HIGH();
  }
}

/**
 * @brief writeCommandBytes
 *
 * @param data
 * @param len
 */
void Arduino_ESP32SPI::writeCommandBytes(uint8_t* data, uint32_t len)
{
  if (_dc == GFX_NOT_DEFINED)  // 9-bit SPI
  {
    while (len--)
    {
      WRITE9BIT(*data++);
    }
    return;
  }

  if (_data_buf_bit_idx > 0)
  {
    flush_data_buf();
  }

  DC_LOW();
  while (len--)
  {
    WRITE8BIT(*data++);
  }
  if (_data_buf_bit_idx > 0)
  {
    flush_data_buf();
  }
  DC_HIGH();
}

/**
 * @brief write
 *
 * @param d
 */
void Arduino_ESP32SPI::write(uint8_t d)
{
  if (_dc == GFX_NOT_DEFINED)  // 9-bit SPI
  {
    WRITE9BIT(0x100 | d);
  }
  else
  {
    WRITE8BIT(d);
  }
}

/**
 * @brief write16
 *
 * @param d
 */
void Arduino_ESP32SPI::write16(uint16_t d)
{
  if (_dc == GFX_NOT_DEFINED)  // 9-bit SPI
  {
    WRITE9BIT(0x100 | (d >> 8));
    WRITE9BIT(0x100 | (d & 0xFF));
  }
  else
  {
    WRITE8BIT(d >> 8);
    WRITE8BIT(d & 0xFF);
  }
}

/**
 * @brief writeC8D8
 *
 * @param c
 * @param d
 */
void Arduino_ESP32SPI::writeC8D8(uint8_t c, uint8_t d)
{
  if (_dc == GFX_NOT_DEFINED)  // 9-bit SPI
  {
    WRITE9BIT(c);
    WRITE9BIT(0x100 | d);
  }
  else
  {
    if (_data_buf_bit_idx > 0)
    {
      flush_data_buf();
    }

    DC_LOW();

#if CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31
    _spi->dev->data_buf[0].val = c;
#else
    _spi->dev->data_buf[0] = c;
#endif
    POLL(7);

    DC_HIGH();

#if CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31
    _spi->dev->data_buf[0].val = d;
#else
    _spi->dev->data_buf[0] = d;
#endif
    POLL(7);
  }
}

/**
 * @brief writeC8D16
 *
 * @param c
 * @param d
 */
void Arduino_ESP32SPI::writeC8D16(uint8_t c, uint16_t d)
{
  if (_dc == GFX_NOT_DEFINED)  // 9-bit SPI
  {
    WRITE9BIT(c);
    WRITE9BIT(0x100 | (d >> 8));
    WRITE9BIT(0x100 | (d & 0xFF));
  }
  else
  {
    if (_data_buf_bit_idx > 0)
    {
      flush_data_buf();
    }

    DC_LOW();

#if CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31
    _spi->dev->data_buf[0].val = c;
#else
    _spi->dev->data_buf[0] = c;
#endif
    POLL(7);

    DC_HIGH();

#if CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31
    MSB_16_SET(_spi->dev->data_buf[0].val, d);
#else
    MSB_16_SET(_spi->dev->data_buf[0], d);
#endif
    POLL(15);
  }
}

/**
 * @brief writeC8D16D16
 *
 * @param c
 * @param d1
 * @param d2
 */
void Arduino_ESP32SPI::writeC8D16D16(uint8_t c, uint16_t d1, uint16_t d2)
{
  if (_dc == GFX_NOT_DEFINED)  // 9-bit SPI
  {
    WRITE9BIT(c);
    WRITE9BIT(0x100 | (d1 >> 8));
    WRITE9BIT(0x100 | (d1 & 0xFF));
    WRITE9BIT(0x100 | (d2 >> 8));
    WRITE9BIT(0x100 | (d2 & 0xFF));
  }
  else
  {
    if (_data_buf_bit_idx > 0)
    {
      flush_data_buf();
    }

    DC_LOW();

#if CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31
    _spi->dev->data_buf[0].val = c;
#else
    _spi->dev->data_buf[0] = c;
#endif
    POLL(7);

    DC_HIGH();

#if CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31
    MSB_32_16_16_SET(_spi->dev->data_buf[0].val, d1, d2);
#else
    MSB_32_16_16_SET(_spi->dev->data_buf[0], d1, d2);
#endif
    POLL(31);
  }
}

/**
 * @brief writeRepeat
 *
 * @param p
 * @param len
 */
void Arduino_ESP32SPI::writeRepeat(uint16_t p, uint32_t len)
{
  if (_data_buf_bit_idx > 0)
  {
    flush_data_buf();
  }

  if (_dc == GFX_NOT_DEFINED)  // 9-bit SPI
  {
    uint32_t hi = 0x100 | (p >> 8);
    uint32_t lo = 0x100 | (p & 0xFF);
    uint16_t idx;
    uint8_t shift;
    uint32_t l;
    uint16_t bufLen = (len <= 28) ? len : 28;
    int16_t xferLen;
    for (uint32_t t = 0; t < bufLen; t++)
    {
      idx = _data_buf_bit_idx >> 3;
      shift = (_data_buf_bit_idx % 8);
      if (shift)
      {
        _buffer[idx++] |= hi >> (shift + 1);
        _buffer[idx] = hi << (7 - shift);
      }
      else
      {
        _buffer[idx++] = hi >> 1;
        _buffer[idx] = hi << 7;
      }
      _data_buf_bit_idx += 9;

      idx = _data_buf_bit_idx >> 3;
      shift = (_data_buf_bit_idx % 8);
      if (shift)
      {
        _buffer[idx++] |= lo >> (shift + 1);
        _buffer[idx] = lo << (7 - shift);
      }
      else
      {
        _buffer[idx++] = lo >> 1;
        _buffer[idx] = lo << 7;
      }
      _data_buf_bit_idx += 9;
    }

    if (_miso == GFX_NOT_DEFINED)
    {
      l = (_data_buf_bit_idx + 31) / 32;
      for (uint32_t i = 0; i < l; i++)
      {
#if CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31
        _spi->dev->data_buf[i].val = _buffer32[i];
#else
        _spi->dev->data_buf[i] = _buffer32[i];
#endif
      }
    }

    // Issue pixels in blocks from temp buffer
    while (len)  // While pixels remain
    {
      xferLen = (bufLen < len) ? bufLen : len;  // How many this pass?
      _data_buf_bit_idx = xferLen * 18;

      if (_miso != GFX_NOT_DEFINED)
      {
        l = (_data_buf_bit_idx + 31) / 32;
        for (uint32_t i = 0; i < l; i++)
        {
#if CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31
          _spi->dev->data_buf[i].val = _buffer32[i];
#else
          _spi->dev->data_buf[i] = _buffer32[i];
#endif
        }
      }
      POLL(_data_buf_bit_idx - 1);

      len -= xferLen;
    }
  }
  else  // 8-bit SPI
  {
    uint16_t bufLen = (len >= ESP32SPI_MAX_PIXELS_AT_ONCE) ? ESP32SPI_MAX_PIXELS_AT_ONCE : len;
    int16_t xferLen, l;
    uint32_t c32;
    MSB_32_16_16_SET(c32, p, p);

    if (_miso == GFX_NOT_DEFINED)
    {
      l = (bufLen + 1) >> 1;
      for (uint32_t i = 0; i < l; i++)
      {
#if CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31
        _spi->dev->data_buf[i].val = c32;
#else
        _spi->dev->data_buf[i] = c32;
#endif
      }
    }

    // Issue pixels in blocks from temp buffer
    while (len)  // While pixels remain
    {
      xferLen = (bufLen <= len) ? bufLen : len;  // How many this pass?

      if (_miso != GFX_NOT_DEFINED)
      {
        l = (xferLen + 1) >> 1;
        for (uint32_t i = 0; i < l; i++)
        {
#if CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31
          _spi->dev->data_buf[i].val = c32;
#else
          _spi->dev->data_buf[i] = c32;
#endif
        }
      }
      POLL((xferLen << 4) - 1);

      len -= xferLen;
    }
  }

  _data_buf_bit_idx = 0;
}

/**
 * @brief writePixels
 *
 * @param data
 * @param len
 */
void Arduino_ESP32SPI::writePixels(const uint16_t* data, uint32_t len)
{
  if (_dc == GFX_NOT_DEFINED)  // 9-bit SPI
  {
    while (len--)
    {
      write16(*data++);
    }
    return;
  }

  if (_data_buf_bit_idx > 0)
  {
    flush_data_buf();
  }

  while (len)
  {
    uint32_t l = (len > ESP32SPI_MAX_PIXELS_AT_ONCE) ? ESP32SPI_MAX_PIXELS_AT_ONCE : len;
    const uint32_t pairs = l >> 1;
#if CONFIG_IDF_TARGET_ESP32S3
    if ((reinterpret_cast<uintptr_t>(data) & 3) == 0)
    {
      for (uint32_t i = 0; i < pairs; ++i)
      {
        uint32_t pair;
        __builtin_memcpy(&pair, __builtin_assume_aligned(data, 4), sizeof(pair));
        data += 2;
        _spi->dev->data_buf[i] = ((pair & 0x00FF00FFU) << 8) | ((pair & 0xFF00FF00U) >> 8);
      }
    }
    else
#endif
    {
      for (uint32_t i = 0; i < pairs; ++i)
      {
        const uint16_t p1 = *data++;
        const uint16_t p2 = *data++;
#if CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31
        MSB_32_16_16_SET(_spi->dev->data_buf[i].val, p1, p2);
#else
        MSB_32_16_16_SET(_spi->dev->data_buf[i], p1, p2);
#endif
      }
    }
    if (l & 1)
    {
      uint16_t p1 = *data++;
#if CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31
      MSB_16_SET(_spi->dev->data_buf[pairs].val, p1);
#else
      MSB_16_SET(_spi->dev->data_buf[pairs], p1);
#endif
    }
    POLL((l << 4) - 1);

    len -= l;
  }
}

/**
 * @brief writeBytes
 *
 * @param data
 * @param len
 */
void Arduino_ESP32SPI::writeBytes(const uint8_t* data, uint32_t len)
{
  if (_dc == GFX_NOT_DEFINED)  // 9-bit SPI
  {
    while (len--)
    {
      write(*data++);
    }
    return;
  }

  if (_data_buf_bit_idx > 0)
  {
    flush_data_buf();
  }

  while (len)
  {
    uint32_t l = (len > (ESP32SPI_MAX_PIXELS_AT_ONCE << 1)) ? (ESP32SPI_MAX_PIXELS_AT_ONCE << 1) : len;
    uint32_t l4 = (l + 3) >> 2;
    memcpy(_buffer, data, l);
    for (uint32_t i = 0; i < l4; ++i)
    {
#if CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31
      _spi->dev->data_buf[i].val = _buffer32[i];
#else
      _spi->dev->data_buf[i] = _buffer32[i];
#endif
    }
    POLL((l << 3) - 1);

    len -= l;
    data += l;
  }
}

/**
 * @brief flush_data_buf
 */
void Arduino_ESP32SPI::flush_data_buf()
{
  uint32_t len = (_data_buf_bit_idx + 31) / 32;
  for (uint32_t i = 0; i < len; i++)
  {
#if CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31
    _spi->dev->data_buf[i].val = _buffer32[i];
#else
    _spi->dev->data_buf[i] = _buffer32[i];
#endif
  }
  POLL(_data_buf_bit_idx - 1);

  _data_buf_bit_idx = 0;
}

/**
 * @brief WRITE8BIT
 *
 * @param d
 * @return GFX_INLINE
 */
GFX_INLINE void Arduino_ESP32SPI::WRITE8BIT(uint8_t d)
{
  uint16_t idx = _data_buf_bit_idx >> 3;
  _buffer[idx] = d;
  _data_buf_bit_idx += 8;
  if (_data_buf_bit_idx >= (ESP32SPI_MAX_PIXELS_AT_ONCE << 4))
  {
    flush_data_buf();
  }
}

/**
 * @brief WRITE9BIT
 *
 * @param d
 * @return GFX_INLINE
 */
GFX_INLINE void Arduino_ESP32SPI::WRITE9BIT(uint32_t d)
{
  uint16_t idx = _data_buf_bit_idx >> 3;
  uint8_t shift = (_data_buf_bit_idx % 8);
  if (shift)
  {
    _buffer[idx++] |= d >> (shift + 1);
    _buffer[idx] = d << (7 - shift);
  }
  else
  {
    _buffer[idx++] = d >> 1;
    _buffer[idx] = d << 7;
  }
  _data_buf_bit_idx += 9;
  if (_data_buf_bit_idx >= 504)  // 56 bytes * 9 bits
  {
    flush_data_buf();
  }
}

/******** low level bit twiddling **********/

/**
 * @brief DC_HIGH
 *
 * @return GFX_INLINE
 */
GFX_INLINE void Arduino_ESP32SPI::DC_HIGH(void)
{
  *_dcPortSet = _dcPinMask;
}

/**
 * @brief DC_LOW
 *
 * @return GFX_INLINE
 */
GFX_INLINE void Arduino_ESP32SPI::DC_LOW(void)
{
  *_dcPortClr = _dcPinMask;
}

/**
 * @brief CS_HIGH
 *
 * @return GFX_INLINE
 */
GFX_INLINE void Arduino_ESP32SPI::CS_HIGH(void)
{
  if (_cs != GFX_NOT_DEFINED)
  {
    *_csPortSet = _csPinMask;
  }
}

/**
 * @brief CS_LOW
 *
 * @return GFX_INLINE
 */
GFX_INLINE void Arduino_ESP32SPI::CS_LOW(void)
{
  if (_cs != GFX_NOT_DEFINED)
  {
    *_csPortClr = _csPinMask;
  }
}

/**
 * @brief POLL
 *
 * @return GFX_INLINE
 */
GFX_INLINE void Arduino_ESP32SPI::POLL(uint32_t len)
{
#if CONFIG_IDF_TARGET_ESP32
  _spi->dev->mosi_dlen.usr_mosi_dbitlen = len;
  _spi->dev->miso_dlen.usr_miso_dbitlen = 0;
#else
  _spi->dev->ms_dlen.ms_data_bitlen = len;
  _spi->dev->cmd.update = 1;
  while (_spi->dev->cmd.update)
    ;
#endif
  _spi->dev->cmd.usr = 1;
  while (_spi->dev->cmd.usr)
    ;
}

#endif  // #if defined(ESP32) && (CONFIG_IDF_TARGET_ESP32 || CONFIG_IDF_TARGET_ESP32S3 || CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31)
