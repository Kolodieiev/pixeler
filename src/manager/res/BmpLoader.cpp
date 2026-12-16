#include "BmpLoader.h"

#include <algorithm>

#include "manager/FileManager.h"

static const uint16_t BMP_FILE_TYPE{0x4D42};
static const uint8_t FILE_HEADER_SIZE{14};
static const uint8_t COMPRESS_BI_RGB{0};
static const uint8_t COMPRESS_BI_RLE8{1};
static const uint8_t COMPRESS_BI_RLE4{2};
static const uint8_t COMPRESS_BI_BITFIELDS{3};
static constexpr uint32_t RLE_BUFFER_SIZE{512};
static const uint8_t DEFAULT_INFO_SIZE{40};
static const uint8_t BMP_HEADER_SIZE{FILE_HEADER_SIZE + DEFAULT_INFO_SIZE};

namespace pixeler
{
  static bool hasValidDimensions(const BmpLoader::BmpHeader& header)
  {
    return header.width > 0 && header.width <= UINT16_MAX && header.height != 0 &&
        header.height >= -static_cast<int32_t>(UINT16_MAX) && header.height <= UINT16_MAX;
  }

  static uint32_t getPaletteSize(const BmpLoader::BmpHeader& header)
  {
    if (header.bit_pp > 8)
      return 0;

    return (header.colors_used ? header.colors_used : 1U << header.bit_pp) * 4;
  }

  static uint32_t getRowSize(const BmpLoader::BmpHeader& header)
  {
    const uint32_t row_bits = header.width * header.bit_pp;

    // saveBmp зберігає RGB565 без вирівнювання рядків до 4 байтів.
    if (header.bit_pp == 16 && header.green_mask == 0x07E0 &&
        header.height < 0 && header.data_offset == sizeof(BmpLoader::BmpHeader) &&
        header.image_size == row_bits / 8 * -header.height &&
        header.file_size - header.data_offset == header.image_size)
      return row_bits / 8;

    return (row_bits + 31) / 32 * 4;
  }

  static uint16_t bgrToRgb565(const uint8_t* pixel)
  {
    return ((pixel[2] & 0xF8) << 8) | ((pixel[1] & 0xFC) << 3) | (pixel[0] >> 3);
  }

  static bool isRle(const BmpLoader::BmpHeader& header)
  {
    return header.compression == COMPRESS_BI_RLE4 || header.compression == COMPRESS_BI_RLE8;
  }

  static bool readRlePixels(FILE* file, const BmpLoader::BmpHeader& header, uint16_t* pixels, uint8_t* palette)
  {
    const uint32_t width = header.width;
    const uint32_t height = header.height;
    const uint32_t palette_size = getPaletteSize(header);
    const bool rle4 = header.compression == COMPRESS_BI_RLE4;
    uint8_t* buffer = palette + palette_size;
    uint32_t remaining = header.image_size;
    uint32_t pos = 0;
    uint32_t size = 0;
    const auto read_byte = [&]() -> int32_t
    {
      if (pos == size)
      {
        const uint32_t count = remaining < RLE_BUFFER_SIZE ? remaining : RLE_BUFFER_SIZE;
        if (!count || !_fs.readFromFileExact(file, buffer, count))
          return -1;

        remaining -= count;
        size = count;
        pos = 0;
      }

      return buffer[pos++];
    };

    std::fill_n(pixels, width * height, bgrToRgb565(palette));
    uint32_t x = 0;
    uint32_t y = 0;
    while (true)
    {
      const int32_t count = read_byte();
      const int32_t value = read_byte();
      if (count < 0 || value < 0)
        return false;

      if (!count && value == 1)
        return true;

      if (y >= height)
        return false;

      if (!count && value == 0)
      {
        x = 0;
        ++y;
        continue;
      }

      if (!count && value == 2)
      {
        const int32_t dx = read_byte();
        const int32_t dy = read_byte();
        if (dx < 0 || dy < 0 || x + dx >= width || y + dy >= height)
          return false;

        x += dx;
        y += dy;
        continue;
      }

      const uint32_t length = count ? count : value;
      if (length > width - x)
        return false;

      uint16_t* dst = pixels + (height - 1 - y) * width + x;
      int32_t packed = value;
      for (uint32_t i = 0; i < length; ++i)
      {
        if (!count && (!rle4 || !(i & 1)))
        {
          packed = read_byte();
          if (packed < 0)
            return false;
        }

        const uint32_t index = rle4 ? ((i & 1) ? packed & 0x0F : packed >> 4) : packed;
        if (index >= palette_size / 4)
          return false;

        dst[i] = bgrToRgb565(palette + index * 4);
      }

      x += length;
      const uint32_t literal_bytes = rle4 ? (length + 1) / 2 : length;
      if (!count && (literal_bytes & 1) && read_byte() < 0)
        return false;
    }
  }

  static bool readPixels(FILE* file, const BmpLoader::BmpHeader& header, uint16_t* pixels, uint8_t* buffer)
  {
    const uint32_t width = header.width;
    const uint32_t height = abs(header.height);
    const uint32_t row_size = getRowSize(header);
    const uint32_t palette_size = getPaletteSize(header);
    if (header.bit_pp == 16 && header.green_mask == 0x07E0 && header.height < 0 &&
        row_size == width * sizeof(uint16_t))
      return _fs.readFromFileExact(file, pixels, row_size * height, header.data_offset);

    if (palette_size && !_fs.readFromFileExact(file, buffer, palette_size, FILE_HEADER_SIZE + header.info_size))
      return false;

    if (!_fs.seekPos(file, header.data_offset))
      return false;

    if (isRle(header))
      return readRlePixels(file, header, pixels, buffer);

    for (uint32_t y = 0; y < height; ++y)
    {
      const uint32_t dst_y = header.height > 0 ? height - y - 1 : y;
      uint16_t* dst = pixels + dst_y * width;
      if (header.bit_pp == 16)
      {
        const uint32_t pixel_bytes = width * sizeof(uint16_t);
        if (!_fs.readFromFileExact(file, dst, pixel_bytes) ||
            (row_size != pixel_bytes && !_fs.seekPos(file, row_size - pixel_bytes, SEEK_CUR)))
          return false;

        if (header.green_mask == 0x03E0)
          for (uint32_t x = 0; x < width; ++x)
          {
            const uint16_t rgb = dst[x];
            dst[x] = ((rgb & 0x7FE0) << 1) | ((rgb & 0x0200) >> 4) | (rgb & 0x001F);
          }

        continue;
      }

      uint8_t* row = buffer + palette_size;
      if (!_fs.readFromFileExact(file, row, row_size))
        return false;

      if (palette_size)
      {
        const uint32_t mask = (1U << header.bit_pp) - 1;
        for (uint32_t x = 0; x < width; ++x)
        {
          const uint32_t bit = x * header.bit_pp;
          const uint32_t index = (row[bit / 8] >> (8 - header.bit_pp - bit % 8)) & mask;
          if (index >= palette_size / 4)
            return false;

          dst[x] = bgrToRgb565(buffer + index * 4);
        }
      }
      else
      {
        const uint32_t step = header.bit_pp / 8;
        for (uint32_t x = 0; x < width; ++x)
          dst[x] = bgrToRgb565(row + x * step);
      }
    }

    return true;
  }

  ImageResource* BmpLoader::load(const char* path, const char* name)
  {
    struct stat file_stat;
    if (!_fs.readStat(file_stat, path) || file_stat.st_size <= 0 || file_stat.st_size > INT32_MAX)
      return nullptr;

    FILE* bmp_file = _fs.openFile(path, "rb");
    if (!bmp_file)
      return nullptr;

    BmpHeader header;
    if (!checkBmpFile(bmp_file, header) || header.file_size > file_stat.st_size)
    {
      _fs.closeFile(bmp_file);
      log_e("Некоректний або непідтримуваний BMP: %s", path);
      return nullptr;
    }

    const uint32_t width = header.width;
    const uint32_t height = abs(header.height);
    const size_t data_size = width * height * sizeof(uint16_t);
    const uint32_t input_size = isRle(header) ? RLE_BUFFER_SIZE : getRowSize(header);
    const size_t buffer_size = header.bit_pp == 16 ? 0 : getPaletteSize(header) + input_size;
    const bool use_psram = psramInit();
    uint16_t* pixels = static_cast<uint16_t*>(use_psram ? ps_malloc(data_size) : malloc(data_size));
    uint8_t* buffer = nullptr;
    if (pixels && buffer_size)
      buffer = static_cast<uint8_t*>(use_psram ? ps_malloc(buffer_size) : malloc(buffer_size));

    const bool allocated = pixels && (!buffer_size || buffer);
    const bool loaded = allocated && readPixels(bmp_file, header, pixels, buffer);
    free(buffer);
    _fs.closeFile(bmp_file);
    if (!loaded)
    {
      if (allocated)
        log_e("Помилка читання BMP: %s", path);
      else
        log_e("Недостатньо пам'яті для BMP: %s", path);

      free(pixels);
      return nullptr;
    }

    return new ImageResource(name ? name : path, pixels, data_size, width, height);
  }

  bool BmpLoader::saveBmp(BmpHeader& header, const uint16_t* buff, const char* path_to_bmp, bool swap_data_bytes)
  {
    if (!buff || !hasValidDimensions(header))
      return false;

    const uint32_t height = abs(header.height);
    const uint32_t buf_size = header.width * height;
    if (buf_size > (INT32_MAX - sizeof(BmpHeader)) / sizeof(uint16_t))
      return false;

    if (!psramInit())
    {
      log_e("Помилка ініціалізації PSRAM");
      return false;
    }

    BmpHeader output = getDefaultHeader();
    output.width = header.width;
    output.height = -static_cast<int32_t>(height);
    output.x_pixels_per_meter = header.x_pixels_per_meter;
    output.y_pixels_per_meter = header.y_pixels_per_meter;
    header = output;
    header.image_size = buf_size * sizeof(uint16_t);
    header.file_size = header.data_offset + header.image_size;

    uint8_t* data = static_cast<uint8_t*>(ps_malloc(header.file_size));
    if (!data)
    {
      log_e("Помилка виділення %u байт PSRAM", header.file_size);
      return false;
    }

    memcpy(data, &header, header.data_offset);

    if (!swap_data_bytes)
    {
      memcpy(data + header.data_offset, buff, buf_size * sizeof(uint16_t));
    }
    else
    {
      uint16_t* data_p16 = reinterpret_cast<uint16_t*>(data + header.data_offset);
      for (uint32_t i = 0; i < buf_size; ++i)
        data_p16[i] = __builtin_bswap16(buff[i]);
    }

    const size_t written_bytes = _fs.writeFile(path_to_bmp, data, header.file_size);

    free(data);

    return written_bytes == header.file_size;
  }

  BmpLoader::BmpHeader BmpLoader::getDefaultHeader()
  {
    return BmpHeader{
        .file_type = BMP_FILE_TYPE,
        .data_offset = sizeof(BmpHeader),
        .info_size = DEFAULT_INFO_SIZE,
        .bit_pp = 16,
        .compression = COMPRESS_BI_BITFIELDS};
  }

  bool BmpLoader::checkBmpFile(FILE* bmp_file, BmpHeader& header)
  {
    if (!_fs.readFromFileExact(bmp_file, &header, BMP_HEADER_SIZE))
      return false;

    if (header.file_type != BMP_FILE_TYPE || header.planes != 1 || !hasValidDimensions(header) ||
        header.data_offset < BMP_HEADER_SIZE || header.data_offset >= header.file_size ||
        header.file_size > INT32_MAX || header.info_size > header.data_offset - FILE_HEADER_SIZE)
      return false;

    if (header.info_size != DEFAULT_INFO_SIZE && header.info_size != 52 && header.info_size != 56 &&
        header.info_size != 108 && header.info_size != 124)
      return false;

    const uint32_t height = abs(header.height);
    if (static_cast<uint32_t>(header.width) > SIZE_MAX / sizeof(uint16_t) / height)
      return false;

    header.red_mask = 0;
    header.green_mask = 0;
    header.blue_mask = 0;
    if (header.bit_pp == 1 || header.bit_pp == 4 || header.bit_pp == 8)
    {
      if (header.colors_used > (1U << header.bit_pp) ||
          getPaletteSize(header) > header.data_offset - FILE_HEADER_SIZE - header.info_size)
        return false;

      if (isRle(header))
        return header.height > 0 && header.bit_pp == (header.compression == COMPRESS_BI_RLE4 ? 4 : 8) &&
            header.image_size >= 2 && header.image_size <= header.file_size - header.data_offset;

      if (header.compression != COMPRESS_BI_RGB)
        return false;
    }
    else if (header.compression == COMPRESS_BI_RGB)
    {
      if (header.bit_pp == 16)
      {
        header.red_mask = 0x7C00;
        header.green_mask = 0x03E0;
        header.blue_mask = 0x001F;
      }
      else if (header.bit_pp != 24 && header.bit_pp != 32)
      {
        return false;
      }
    }
    else if (header.compression == COMPRESS_BI_BITFIELDS)
    {
      uint32_t masks[3];
      if (header.data_offset < sizeof(BmpHeader) || !_fs.readFromFileExact(bmp_file, masks, sizeof(masks)))
        return false;

      header.red_mask = masks[0];
      header.green_mask = masks[1];
      header.blue_mask = masks[2];
      const bool rgb565 = masks[0] == 0xF800 && masks[1] == 0x07E0 && masks[2] == 0x001F;
      const bool rgb555 = masks[0] == 0x7C00 && masks[1] == 0x03E0 && masks[2] == 0x001F;
      const bool rgb888 = masks[0] == 0xFF0000 && masks[1] == 0x00FF00 && masks[2] == 0x0000FF;
      if (!(header.bit_pp == 16 && (rgb565 || rgb555)) && !(header.bit_pp == 32 && rgb888))
        return false;
    }
    else
    {
      return false;
    }

    return getRowSize(header) <= (header.file_size - header.data_offset) / height;
  }
}  // namespace pixeler
