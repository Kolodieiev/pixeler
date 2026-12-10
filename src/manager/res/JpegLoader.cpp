#include "JpegLoader.h"

#include <climits>
#include <cstring>

#include "lib/jpeg/JPEGDEC/JPEGDEC.h"
#include "manager/FileManager.h"

namespace pixeler
{
  struct JpegFileContext
  {
    FILE* file;
    bool failed;
  };

  struct JpegImageContext
  {
    uint16_t* pixels;
    uint32_t width;
    uint32_t height;
    uint32_t pixels_written;
    bool failed;
  };

  int32_t JpegLoader::readFile(jpeg_file_tag* file, uint8_t* buffer, int32_t length)
  {
    JpegFileContext* context = static_cast<JpegFileContext*>(file->fHandle);
    const int32_t remaining = file->iSize - file->iPos;
    if (remaining <= 0 || length <= 0)
      return 0;

    if (length > remaining)
      length = remaining;

    const size_t read = _fs.readFromFile(context->file, buffer, static_cast<size_t>(length));
    if (read != static_cast<size_t>(length))
      context->failed = true;

    file->iPos += static_cast<int32_t>(read);
    return static_cast<int32_t>(read);
  }

  int32_t JpegLoader::seekFile(jpeg_file_tag* file, int32_t position)
  {
    JpegFileContext* context = static_cast<JpegFileContext*>(file->fHandle);
    if (position < 0 || position > file->iSize || !_fs.seekPos(context->file, position))
    {
      context->failed = true;
      return -1;
    }

    file->iPos = position;
    return position;
  }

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
    struct stat file_stat;
    if (!_fs.readStat(file_stat, path) || file_stat.st_size <= 0 || file_stat.st_size > INT32_MAX)
      return nullptr;

    FILE* file = _fs.openFile(path, "rb");
    if (!file)
      return nullptr;

    JpegFileContext file_context{file, false};
    JPEGDEC* decoder = new JPEGDEC;
    const bool opened = decoder->open(&file_context, static_cast<int32_t>(file_stat.st_size), nullptr, readFile, seekFile, drawBlock);
    if (!opened || file_context.failed || decoder->getJPEGType() != JPEG_MODE_BASELINE)
    {
      if (!file_context.failed && opened && decoder->getJPEGType() == JPEG_MODE_PROGRESSIVE)
        log_e("Прогресивний JPEG не підтримується: %s", path);
      else if (!file_context.failed && decoder->getLastError() == JPEG_UNSUPPORTED_FEATURE)
        log_e("Непідтримуваний формат JPEG: %s", path);

      delete decoder;
      _fs.closeFile(file);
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
        log_e("Непідтримувана субдискретизація JPEG (0x%02x): %s", static_cast<unsigned int>(subsampling), path);

      delete decoder;
      _fs.closeFile(file);
      return nullptr;
    }

    const size_t data_size = static_cast<size_t>(width) * static_cast<size_t>(height) * sizeof(uint16_t);
    uint16_t* pixels = psramInit() ? static_cast<uint16_t*>(ps_malloc(data_size)) : static_cast<uint16_t*>(malloc(data_size));
    if (!pixels)
    {
      delete decoder;
      _fs.closeFile(file);
      return nullptr;
    }

    JpegImageContext image_context{pixels, static_cast<uint32_t>(width), static_cast<uint32_t>(height), 0, false};
    decoder->setPixelType(RGB565_LITTLE_ENDIAN);
    decoder->setUserPointer(&image_context);
    const bool decoded = decoder->decode(0, 0, 0);
    delete decoder;
    _fs.closeFile(file);

    if (!decoded || file_context.failed || image_context.failed ||
        image_context.pixels_written != static_cast<uint32_t>(width) * static_cast<uint32_t>(height))
    {
      free(pixels);
      return nullptr;
    }

    return new ImageResource(name ? name : path, pixels, data_size, static_cast<uint16_t>(width), static_cast<uint16_t>(height));
  }
}  // namespace pixeler
