#include "JpegLoader.h"

#include <climits>
#include <cstring>
#include <memory>

#include "ImageFile.h"
#include "lib/jpeg/JPEGDEC/JPEGDEC.h"

namespace pixeler
{
  struct JpegImageContext
  {
    uint16_t* pixels;
    uint32_t width;
    uint32_t height;
    uint32_t pixels_written;
    bool failed;
  };

  int JpegLoader::drawBlock(jpeg_draw_tag* block)
  {
    JpegImageContext* context = static_cast<JpegImageContext*>(block->pUser);
    if (block->x < 0 || block->y < 0 || block->iWidth <= 0 || block->iWidthUsed <= 0 ||
        block->iHeight <= 0 || block->iWidthUsed > block->iWidth ||
        static_cast<uint32_t>(block->x) >= context->width ||
        static_cast<uint32_t>(block->y) >= context->height ||
        static_cast<uint32_t>(block->iWidthUsed) > context->width - static_cast<uint32_t>(block->x) ||
        static_cast<uint32_t>(block->iHeight) > context->height - static_cast<uint32_t>(block->y))
    {
      context->failed = true;
      return 0;
    }

    const uint32_t width = static_cast<uint32_t>(block->iWidthUsed);
    const uint32_t block_size = width * static_cast<uint32_t>(block->iHeight);
    if (block_size > context->width * context->height - context->pixels_written)
    {
      context->failed = true;
      return 0;
    }

    for (int32_t row = 0; row < block->iHeight; ++row)
    {
      uint16_t* destination = context->pixels + (static_cast<uint32_t>(block->y + row) * context->width) + block->x;
      const uint16_t* source = block->pPixels + row * block->iWidth;
      std::memcpy(destination, source, width * sizeof(uint16_t));
    }

    context->pixels_written += block_size;
    return 1;
  }

  ImageResource* JpegLoader::load(const char* path, const char* name)
  {
    return ImageFile::load(path, name, decode);
  }

  uint16_t* JpegLoader::decode(FILE* file, size_t offset, size_t length, uint16_t& out_width, uint16_t& out_height, bool psram_only)
  {
    out_width = 0;
    out_height = 0;
    if (!length || offset > INT32_MAX || length > INT32_MAX - offset)
      return nullptr;

    const bool use_psram = psramInit();
    if ((psram_only && !use_psram) || !_fs.seekPos(file, offset))
      return nullptr;

    ImageFile file_context{file, static_cast<int32_t>(offset)};
    const std::unique_ptr<JPEGDEC> decoder(new (std::nothrow) JPEGDEC);
    if (!decoder)
      return nullptr;

    const bool opened = decoder->open(&file_context, static_cast<int32_t>(length), nullptr,
                                      ImageFile::read<JPEGFILE>, ImageFile::seek<JPEGFILE>, drawBlock);
    if (!opened || file_context.failed)
    {
      if (!file_context.failed && decoder->getLastError() == JPEG_UNSUPPORTED_FEATURE)
        log_e("Непідтримуваний формат JPEG");

      return nullptr;
    }

    const int32_t width = decoder->getWidth();
    const int32_t height = decoder->getHeight();
    const int32_t subsampling = decoder->getSubSample();
    const bool supported_subsampling = subsampling == 0x00 || subsampling == 0x01 || subsampling == 0x11 ||
        subsampling == 0x12 || subsampling == 0x21 || subsampling == 0x22;
    if (width <= 0 || height <= 0 || width > INT16_MAX || height > INT16_MAX ||
        !supported_subsampling ||
        static_cast<uint32_t>(width) > SIZE_MAX / sizeof(uint16_t) / static_cast<uint32_t>(height))
    {
      if (!supported_subsampling)
        log_e("Непідтримувана субдискретизація JPEG (0x%02x)", static_cast<unsigned int>(subsampling));

      return nullptr;
    }

    const size_t data_size = static_cast<size_t>(width) * static_cast<size_t>(height) * sizeof(uint16_t);
    uint16_t* pixels = use_psram ? static_cast<uint16_t*>(ps_malloc(data_size)) : static_cast<uint16_t*>(malloc(data_size));
    if (!pixels)
      return nullptr;

    JpegImageContext image_context{pixels, static_cast<uint32_t>(width), static_cast<uint32_t>(height), 0, false};
    decoder->setPixelType(RGB565_LITTLE_ENDIAN);
    decoder->setUserPointer(&image_context);
    const bool decoded = decoder->decode(0, 0, 0);

    if (!decoded || file_context.failed || image_context.failed ||
        image_context.pixels_written != static_cast<uint32_t>(width) * static_cast<uint32_t>(height))
    {
      free(pixels);
      return nullptr;
    }

    out_width = static_cast<uint16_t>(width);
    out_height = static_cast<uint16_t>(height);
    return pixels;
  }
}  // namespace pixeler
