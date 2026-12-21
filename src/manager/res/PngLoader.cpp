#include "PngLoader.h"

#include <memory>

#include "ImageFile.h"
#include "PNGdec/PNGdec.h"
#include "driver/graphics/Arduino_GFX/Arduino_GFX.h"

namespace pixeler
{
  struct PngImageContext
  {
    PNG* decoder;
    uint16_t* pixels;
    int32_t rows_written{0};
  };

  /**
   * @brief Перетворює RGBA у RGB565 з ключем прозорості дисплея.
   *
   * @param red Червона складова.
   * @param green Зелена складова.
   * @param blue Синя складова.
   * @param alpha Непрозорість від 0 до 255.
   * @return Колір RGB565 або COLOR_TRANSPARENT.
   */
  static uint16_t rgbaToRgb565(uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha)
  {
    if (!alpha)
      return COLOR_TRANSPARENT;

    if (alpha != 255)
    {
      red = red * alpha / 255;
      green = green * alpha / 255;
      blue = blue * alpha / 255;
    }
    return ((red & 0xf8) << 8) | ((green & 0xfc) << 3) | (blue >> 3);
  }

  ImageResource* PngLoader::load(const char* path, const char* name)
  {
    return ImageFile::load(path, name, decode);
  }

  int PngLoader::drawRow(png_draw_tag* row)
  {
    PngImageContext* context = static_cast<PngImageContext*>(row->pUser);
    PNG* decoder = context->decoder;
    if (row->y != context->rows_written || row->y >= decoder->getHeight() || row->iWidth != decoder->getWidth())
      return 0;

    uint16_t* destination = context->pixels + row->y * row->iWidth;
    const uint8_t* source = row->pPixels;
    const uint32_t key = decoder->getTransparentColor();
    if (!row->iHasAlpha)
    {
      decoder->getLineAsRGB565(row, destination, PNG_RGB565_LITTLE_ENDIAN, 0);
    }
    else if (row->iPixelType == PNG_PIXEL_TRUECOLOR_ALPHA)
    {
      for (int32_t x = 0; x < row->iWidth; ++x, source += 4)
        destination[x] = rgbaToRgb565(source[0], source[1], source[2], source[3]);
    }
    else if (row->iPixelType == PNG_PIXEL_GRAY_ALPHA)
    {
      for (int32_t x = 0; x < row->iWidth; ++x, source += 2)
        destination[x] = rgbaToRgb565(source[0], source[0], source[0], source[1]);
    }
    else if (row->iPixelType == PNG_PIXEL_TRUECOLOR)
    {
      for (int32_t x = 0; x < row->iWidth; ++x, source += 3)
      {
        const uint32_t rgb = (source[0] << 16) | (source[1] << 8) | source[2];
        destination[x] = rgbaToRgb565(source[0], source[1], source[2], rgb == key ? 0 : 255);
      }
    }
    else
    {
      const uint32_t bits = row->iBpp;
      const uint32_t mask = (1u << bits) - 1;
      for (int32_t x = 0; x < row->iWidth; ++x)
      {
        const uint32_t bit = x * bits;
        const uint8_t sample = (source[bit / 8] >> (8 - bits - bit % 8)) & mask;
        if (row->iPixelType == PNG_PIXEL_INDEXED)
        {
          const uint8_t* color = row->pPalette + sample * 3;
          destination[x] = rgbaToRgb565(color[0], color[1], color[2], row->pPalette[768 + sample]);
        }
        else
        {
          const uint8_t gray = sample * 255 / mask;
          destination[x] = rgbaToRgb565(gray, gray, gray, sample == key ? 0 : 255);
        }
      }
    }

    ++context->rows_written;
    return 1;
  }

  bool PngLoader::decodeMemory(uint8_t* data, size_t length, uint16_t* pixels, uint16_t width, uint16_t height)
  {
    if (!data || length < 33 || length > INT32_MAX || !pixels || !width || !height ||
        width > INT32_MAX / sizeof(uint16_t) / height)
      return false;

    const std::unique_ptr<PNG> decoder(new (std::nothrow) PNG);
    if (!decoder || decoder->openRAM(data, length, drawRow) != PNG_SUCCESS ||
        decoder->getWidth() != width || decoder->getHeight() != height)
      return false;

    PngImageContext context{decoder.get(), pixels};
    return decoder->decode(&context, PNG_CHECK_CRC | PNG_FAST_PALETTE) == PNG_SUCCESS &&
        context.rows_written == height;
  }

  uint16_t* PngLoader::decode(FILE* file, size_t offset, size_t length, uint16_t& width, uint16_t& height, bool psram_only)
  {
    width = 0;
    height = 0;
    if (length < 33 || offset > INT32_MAX || length > INT32_MAX - offset)
      return nullptr;

    const bool use_psram = psramInit();
    if ((psram_only && !use_psram) || !_fs.seekPos(file, offset))
      return nullptr;

    ImageFile source{file, static_cast<int32_t>(offset)};
    const std::unique_ptr<PNG> decoder(new (std::nothrow) PNG);
    if (!decoder || decoder->open(&source, static_cast<int32_t>(length), ImageFile::read<PNGFILE>, ImageFile::seek<PNGFILE>, drawRow) != PNG_SUCCESS || source.failed)
      return nullptr;

    const uint32_t w = decoder->getWidth();
    const uint32_t h = decoder->getHeight();
    if (!w || !h || w > UINT16_MAX || h > UINT16_MAX || w > SIZE_MAX / sizeof(uint16_t) / h)
      return nullptr;

    const size_t size = w * h * sizeof(uint16_t);
    uint16_t* pixels = static_cast<uint16_t*>(use_psram ? ps_malloc(size) : malloc(size));
    if (!pixels)
      return nullptr;

    PngImageContext context{decoder.get(), pixels};
    if (decoder->decode(&context, PNG_CHECK_CRC | PNG_FAST_PALETTE) != PNG_SUCCESS ||
        source.failed || context.rows_written != decoder->getHeight())
    {
      free(pixels);
      return nullptr;
    }

    width = static_cast<uint16_t>(w);
    height = static_cast<uint16_t>(h);
    return pixels;
  }
}  // namespace pixeler
