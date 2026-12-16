namespace
{
  /**
   * @brief Transfers a complete coefficient block to the existing IDCT workspace.
   *
   * @param[in,out] image Decoder workspace.
   * @param[in,out] block Next block in MCU order.
   * @param offset Destination within the MCU.
   * @return DC coefficient for the thumbnail path.
   */
  int32_t loadProgressiveBlock(JPEGIMAGE& image, const int16_t*& block, int32_t offset)
  {
    const int32_t dc = block[0];
    memcpy(image.sMCUs + offset, block, DCTSIZE * sizeof(int16_t));
    image.u16MCUFlags = 0xffff;
    block += DCTSIZE;
    return dc;
  }

  class ProgressiveJpeg
  {
  public:
    /**
     * @brief Continues at the first unfiltered SOS marker.
     *
     * @param[in,out] image JPEG header, input buffer and decoder workspace.
     */
    explicit ProgressiveJpeg(JPEGIMAGE& image) : _image(image)
    {
    }

    /**
     * @brief Accumulates all scans in MCU order for the regular IDCT and pixel pipeline.
     *
     * @return Coefficients owned by the caller, or nullptr on failure.
     */
    int16_t* decode()
    {
      _image.iError = JPEG_DECODE_ERROR;
      const uint8_t sampling = _image.ucSubSample;
      if (_image.iCropY < 0 || _image.iCropCY <= 0 || _image.iCropCY > _image.iHeight - _image.iCropY)
        return nullptr;

      _horizontal = sampling ? sampling >> 4 : 1;
      _vertical = sampling ? sampling & 15 : 1;
      _columns = (_image.iWidth + 8 * _horizontal - 1) / (8 * _horizontal);
      _rows = (_image.iHeight + 8 * _vertical - 1) / (8 * _vertical);
      _blocks = _horizontal * _vertical + _image.ucNumComponents - 1;
      const uint32_t count = _rows * _columns * _blocks;
      if (count > SIZE_MAX / (DCTSIZE * sizeof(int16_t)))
        return nullptr;

      const size_t bytes = count * DCTSIZE * sizeof(int16_t);
#if defined(ARDUINO_ARCH_ESP32)
      _coefficients = static_cast<int16_t*>(psramInit() ? ps_calloc(1, bytes) : calloc(1, bytes));
#else
      _coefficients = static_cast<int16_t*>(calloc(1, bytes));
#endif
      if (!_coefficients)
      {
        _image.iError = JPEG_ERROR_MEMORY;
        return nullptr;
      }

      memset(_approximation, 0xff, sizeof(_approximation));
      if (!readScans())
      {
        free(_coefficients);
        return nullptr;
      }

      _image.iError = JPEG_SUCCESS;
      _image.iResInterval = 0;
      _image.iVLCOff = 0;
      return _coefficients;
    }

  private:
    /**
     * @brief Reads one unfiltered byte, retaining any input error until the scan ends.
     *
     * @return Next byte, or zero on failure.
     */
    uint8_t readByte()
    {
      if (_image.iVLCOff >= _image.iVLCSize)
      {
        if (_failed)
          return 0;

        _image.iVLCOff = 0;
        _image.iVLCSize = _image.pfnRead(&_image.JPEGFile, _image.ucFileBuf, JPEG_FILE_BUF_SIZE);
        if (_image.iVLCSize <= 0 || _image.iVLCSize > JPEG_FILE_BUF_SIZE)
        {
          _failed = true;
          _image.iVLCSize = 0;
          return 0;
        }
      }
      return _image.ucFileBuf[_image.iVLCOff++];
    }

    /**
     * @brief Reads a byte-aligned JPEG marker, skipping fill bytes.
     *
     * @return Marker code or zero on failure.
     */
    uint8_t marker()
    {
      _bits_left = 0;
      if (readByte() != 0xff)
        return 0;

      uint8_t code;
      do
        code = readByte();
      while (code == 0xff);
      return code;
    }

    /**
     * @brief Reads entropy bits, removing the zero after each literal FF.
     *
     * @param count Number of bits to consume.
     * @return Unsigned value, or zero on input error.
     */
    int32_t bits(uint8_t count)
    {
      while (_bits_left < count)
      {
        const uint8_t value = readByte();
        if (value == 0xff && readByte() != 0)
        {
          _failed = true;
          return 0;
        }
        _bits = (_bits << 8) | value;
        _bits_left += 8;
      }
      _bits_left -= count;
      return (_bits >> _bits_left) & ((1u << count) - 1);
    }

    /**
     * @brief Decodes a canonical Huffman symbol from the original DHT counts.
     *
     * @param table DC or AC table index.
     * @return Symbol or -1 for an invalid code.
     */
    int32_t symbol(uint8_t table)
    {
      const uint8_t* counts = reinterpret_cast<const uint8_t*>(_image.usPixels) + table * HUFF_TABLEN;
      int32_t code = 0;
      uint32_t index = 0;
      for (uint8_t i = 0; i < 16; ++i)
      {
        code = code * 2 + bits(1);
        if (code < counts[i])
          return counts[16 + index + code];

        code -= counts[i];
        index += counts[i];
      }
      return -1;
    }

    /**
     * @brief Extends a JPEG magnitude to a signed difference.
     *
     * @param size Encoded magnitude length in bits.
     * @return Signed coefficient or predictor difference.
     */
    int32_t difference(uint8_t size)
    {
      if (!size)
        return 0;

      const int32_t value = bits(size);
      return value < (1 << (size - 1)) ? value + 1 - (1 << size) : value;
    }

    /**
     * @brief Decodes an initial or refinement scan for a single block.
     *
     * @param[in,out] block Natural-order coefficients.
     * @param component Frame component index.
     * @return true on success, false on invalid entropy data.
     */
    bool readBlock(int16_t* block, uint8_t component)
    {
      const int32_t step = 1 << _low;
      if (!_first)
      {
        if (_high)
        {
          block[0] |= bits(1) * step;
        }
        else
        {
          const int32_t size = symbol(_table[component]);
          if (size < 0 || size > 11)
            return false;

          _predictor[component] += difference(size);
          const int32_t dc = _predictor[component] * step;
          if (dc < -1024 || dc > 1023)
            return false;

          block[0] = dc;
        }
        return !_failed;
      }

      uint8_t k = _first;
      while (k <= _last)
      {
        int32_t run = 0;
        int32_t value = 0;
        if (!_eob)
        {
          const int32_t code = symbol(_table[component]);
          if (code < 0)
            return false;

          run = code >> 4;
          const uint8_t size = code & 15;
          if (size)
          {
            if (size > (_high ? 1 : 10))
              return false;

            value = difference(size) * step;
            if (value < -1023 || value > 1023)
              return false;
          }
          else if (run < 15)
          {
            _eob = (1 << run) + bits(run);
          }
          else
          {
            run = 16;
          }
        }

        if (_eob && !_high)
        {
          --_eob;
          return !_failed;
        }

        // Refinement bits for existing nonzeros are interleaved with runs of zeros.
        while (k <= _last)
        {
          int16_t& coefficient = block[cZigZag2[k++]];
          if (coefficient)
          {
            if (_high && bits(1))
              coefficient += coefficient < 0 ? -step : step;
          }
          else if (!_eob)
          {
            if (run)
            {
              --run;
              if (!run && !value)
                break;
            }
            else
            {
              coefficient = value;
              value = 0;
              break;
            }
          }
        }
        if (_eob)
        {
          --_eob;
          break;
        }
        if (run || value || _failed)
          return false;
      }
      return !_failed;
    }

    /**
     * @brief Reads one SOS and maps its component grid to padded frame MCUs.
     *
     * @param length SOS payload size.
     * @return true for a complete scan, false on invalid parameters or data.
     */
    bool readScan(uint32_t length)
    {
      const uint8_t count = readByte();
      if (!count || count > _image.ucNumComponents || length != 4u + 2u * count)
        return false;

      uint8_t components[3];
      uint8_t used = 0;
      for (uint8_t i = 0; i < count; ++i)
      {
        const uint8_t id = readByte();
        uint8_t c = 0;
        while (c < _image.ucNumComponents && _image.JPCI[c].component_id != id)
          ++c;

        if (c == _image.ucNumComponents || (used & (1 << c)))
          return false;

        used |= 1 << c;
        components[i] = c;
        _table[c] = readByte();
        if (_table[c] & 0xcc)
          return false;
      }
      _first = readByte();
      _last = readByte();
      const uint8_t approximation = readByte();
      _high = approximation >> 4;
      _low = approximation & 15;
      if (_failed || _first > _last || _last > 63 || (_first ? count != 1 : _last != 0) ||
          _low > 10 || (_high && _high != _low + 1))
        return false;

      for (uint8_t i = 0; i < count; ++i)
      {
        const uint8_t c = components[i];
        _table[c] = _first ? 4 + (_table[c] & 3) : _table[c] >> 4;
        if ((_first || !_high) && !(_image.ucHuffTableUsed & (1 << _table[c])))
          return false;

        if (_first && _approximation[c][0] == 0xff)
          return false;

        for (uint8_t k = _first; k <= _last; ++k)
        {
          if (_approximation[c][k] != (_high ? _high : 0xff))
            return false;

          _approximation[c][k] = _low;
        }
      }

      const bool single_y = count == 1 && components[0] == 0;
      const uint32_t columns = single_y ? (_image.iWidth + 7) / 8 : _columns;
      const uint32_t rows = single_y ? (_image.iHeight + 7) / 8 : _rows;
      uint32_t restart = 0;
      uint8_t sequence = 0;
      memset(_predictor, 0, sizeof(_predictor));
      for (uint32_t y = 0; y < rows; ++y)
        for (uint32_t x = 0; x < columns; ++x)
        {
          if (_image.iResInterval && restart == _image.iResInterval)
          {
            if (_eob || marker() != 0xd0 + (sequence++ & 7))
              return false;

            memset(_predictor, 0, sizeof(_predictor));
            restart = 0;
          }
          ++restart;
          const uint32_t mcu = single_y ? y / _vertical * _columns + x / _horizontal : y * _columns + x;
          for (uint8_t i = 0; i < count; ++i)
          {
            const uint8_t c = components[i];
            const uint32_t offset = single_y ? y % _vertical * _horizontal + x % _horizontal :
                (c ? _horizontal * _vertical + c - 1 : 0);
            const uint32_t blocks = count > 1 && !c ? _horizontal * _vertical : 1;
            for (uint32_t b = 0; b < blocks; ++b)
              if (!readBlock(_coefficients + (mcu * _blocks + offset + b) * DCTSIZE, c))
                return false;
          }
        }
      return !_eob && !_failed;
    }

    /**
     * @brief Processes scans and table changes through the end-of-image marker.
     *
     * @return true for a complete image, false for malformed or unsupported input.
     */
    bool readScans()
    {
      while (!_failed)
      {
        const uint8_t code = marker();
        if (code == 0xd9)
        {
          for (uint8_t c = 0; c < _image.ucNumComponents; ++c)
            if (_approximation[c][0] == 0xff || !_image.sQuantTable[_image.JPCI[c].quant_tbl_no * DCTSIZE])
              return false;

          return true;
        }
        if (!code)
          return false;

        uint32_t length = readByte() << 8;
        length |= readByte();
        if (length < 2)
          return false;

        length -= 2;
        if (code == 0xda)
        {
          if (!readScan(length))
            return false;
        }
        else if (code == 0xc4)
        {
          if (length < 18 || length > sizeof(_image.usHuffAC))
            return false;

          uint8_t* data = reinterpret_cast<uint8_t*>(_image.usHuffAC);
          for (uint32_t i = 0; i < length; ++i)
            data[i] = readByte();

          if (JPEGGetHuffTables(data, length, &_image))
            return false;
        }
        else if (code == 0xdd && length == 2)
        {
          _image.iResInterval = readByte() << 8;
          _image.iResInterval |= readByte();
        }
        else if (code == 0xfe || (code >= 0xe0 && code <= 0xef))
        {
          for (uint32_t i = 0; i < length && !_failed; ++i)
            readByte();
        }
        else
        {
          return false;
        }
      }
      return false;
    }

    JPEGIMAGE& _image;
    int16_t* _coefficients{nullptr};
    uint32_t _columns, _rows, _horizontal, _vertical, _blocks;
    int32_t _predictor[3];
    uint32_t _bits{0};
    uint32_t _eob{0};
    uint8_t _approximation[3][64];
    uint8_t _table[3];
    uint8_t _first, _last, _high, _low;
    uint8_t _bits_left{0};
    bool _failed{false};
  };
}
