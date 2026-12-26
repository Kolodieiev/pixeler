#include "Arduino_Canvas.h"

#include <hal/cache_hal.h>
#include <hal/cache_ll.h>

#include "../Arduino_DataBus.h"
#include "../Arduino_GFX.h"
#include "graphics_config.h"

#if defined(DOUBLE_BUFFERRING) && (CONFIG_IDF_TARGET_ESP32S3 || CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31)
static constexpr uint32_t COPY_BURST_SIZE{64};
#endif

static constexpr int32_t MIN_PAIR_FILL_WIDTH{8};

Arduino_Canvas::Arduino_Canvas(
    int16_t w,
    int16_t h,
    Arduino_GFX* output,
    int16_t output_x,
    int16_t output_y,
    uint8_t r)
    : Arduino_GFX(w, h),
      _output(output),
      _output_x(output_x),
      _output_y(output_y),
      MAX_X{static_cast<uint16_t>(w - 1)},
      MAX_Y{static_cast<uint16_t>(h - 1)}
{
  setRotation(r);
}

Arduino_Canvas::~Arduino_Canvas()
{
#if defined(DOUBLE_BUFFERRING) && (CONFIG_IDF_TARGET_ESP32S3 || CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31)
  releaseCopyDma();
#endif
  free(_framebuffer2);
}

#if defined(DOUBLE_BUFFERRING) && (CONFIG_IDF_TARGET_ESP32S3 || CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31)
/**
 * @brief Звільняє канали GDMA та семафор копіювання кадру.
 */
void Arduino_Canvas::releaseCopyDma()
{
  if (_copy_driver)
  {
    const esp_err_t err = esp_async_memcpy_uninstall(_copy_driver);
    if (err != ESP_OK)
      log_e("GDMA: %s", esp_err_to_name(err));
    else
      _copy_driver = nullptr;
  }

  if (_copy_done)
  {
    vSemaphoreDelete(_copy_done);
    _copy_done = nullptr;
  }
}
#endif

bool Arduino_Canvas::begin(int32_t speed)
{
  if (!_output->begin(speed))
  {
    log_e("Помилка ініціалізації драйвера дисплея");
    esp_restart();
  }

  free(_framebuffer);
  _framebuffer = nullptr;

  uint32_t buf_align = cache_hal_get_cache_line_size(CACHE_LL_LEVEL_EXT_MEM, CACHE_TYPE_DATA);
  if (buf_align < 4)
    buf_align = 4;

#if defined(DOUBLE_BUFFERRING) && (CONFIG_IDF_TARGET_ESP32S3 || CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31)
  if (buf_align < COPY_BURST_SIZE)
    buf_align = COPY_BURST_SIZE;
#endif

  const bool has_psram = psramInit();
  if (has_psram)
    _framebuffer = static_cast<uint16_t*>(heap_caps_aligned_alloc(buf_align, FRAMEBUFF_SIZE, MALLOC_CAP_SPIRAM));
  else
    _framebuffer = static_cast<uint16_t*>(heap_caps_aligned_alloc(buf_align, FRAMEBUFF_SIZE, MALLOC_CAP_8BIT));

  if (!_framebuffer)
  {
    log_e("Memory allocation failed");
    esp_restart();
  }

#ifdef DOUBLE_BUFFERRING
  if (!has_psram)
  {
    log_e("Подвійна буферизація може працювати тільки на чіпах з PSRAM");
    esp_restart();
  }

  free(_framebuffer2);
  _framebuffer2 = static_cast<uint16_t*>(heap_caps_aligned_alloc(buf_align, FRAMEBUFF_SIZE, MALLOC_CAP_SPIRAM));

  if (!_framebuffer2)
  {
    log_e("Memory allocation failed");
    esp_restart();
  }

#if CONFIG_IDF_TARGET_ESP32S3 || CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31
  if (!_copy_driver)
  {
    _copy_done = xSemaphoreCreateBinary();
    async_memcpy_config_t config = ASYNC_MEMCPY_DEFAULT_CONFIG();
    config.backlog = 1;
    config.dma_burst_size = COPY_BURST_SIZE;
    const esp_err_t err = _copy_done ? esp_async_memcpy_install_gdma_ahb(&config, &_copy_driver) : ESP_ERR_NO_MEM;
    if (err != ESP_OK)
    {
      log_w("GDMA: %s, використовую memcpy", esp_err_to_name(err));
      releaseCopyDma();
    }
  }
#endif
#endif  // DOUBLE_BUFFERRING

#if defined(DOUBLE_BUFFERRING) && (CONFIG_IDF_TARGET_ESP32S3 || CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31)
  log_i("Canvas ініціалізовано: %s", _copy_done ? "GDMA 64" : "memcpy");
#else
  log_i("Canvas ініціалізовано");
#endif
  return true;
}

void Arduino_Canvas::writePixelPreclipped(int16_t x, int16_t y, uint16_t color)
{
  uint16_t* fb = _framebuffer;
  switch (_rotation)
  {
    case 1:
      fb += (int32_t)x * _height;
      fb += _max_y - y;
      *fb = color;
      break;
    case 2:
      fb += (int32_t)(_max_y - y) * _width;
      fb += _max_x - x;
      *fb = color;
      break;
    case 3:
      fb += (int32_t)(_max_x - x) * _height;
      fb += y;
      *fb = color;
      break;
    default:  // case 0:
      fb += (int32_t)y * _width;
      fb += x;
      *fb = color;
  }
}

/**
 * @brief Малює похилу лінію за алгоритмом Брезенгема.
 *
 * @param x0 Початкова координата X.
 * @param y0 Початкова координата Y.
 * @param x1 Кінцева координата X.
 * @param y1 Кінцева координата Y.
 * @param color Колір у форматі RGB565.
 */
void Arduino_Canvas::writeSlashLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color)
{
  if (_rotation || !_ordered_in_range(x0, 0, MAX_X) || !_ordered_in_range(x1, 0, MAX_X) ||
      !_ordered_in_range(y0, 0, MAX_Y) || !_ordered_in_range(y1, 0, MAX_Y))
  {
    Arduino_GFX::writeSlashLine(x0, y0, x1, y1, color);
    return;
  }

  const int32_t dx = _diff(x1, x0);
  const int32_t dy = _diff(y1, y0);
  const bool steep = dy > dx;
  if (steep ? y0 > y1 : x0 > x1)
  {
    _swap_int16_t(x0, x1);
    _swap_int16_t(y0, y1);
  }

  const int32_t major = steep ? dy : dx;
  const int32_t minor = steep ? dx : dy;
  const int32_t major_step = steep ? WIDTH : 1;
  int32_t minor_step = steep ? 1 : WIDTH;
  if (steep ? x0 > x1 : y0 > y1)
    minor_step = -minor_step;

  int32_t offset = y0 * WIDTH + x0;
  int32_t error = major >> 1;
  for (int32_t i = 0; i <= major; ++i)
  {
    _framebuffer[offset] = color;
    offset += major_step;
    error -= minor;
    if (error < 0)
    {
      error += major;
      offset += minor_step;
    }
  }
}

void Arduino_Canvas::writeFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color)
{
  if (h < 0)
  {
    y += h + 1;
    h = -h;
  }

  switch (_rotation)
  {
    case 1:
      writeFastHLineCore(_height - y - h, x, h, color);
      break;
    case 2:
      writeFastVLineCore(_max_x - x, _height - y - h, h, color);
      break;
    case 3:
      writeFastHLineCore(y, _max_x - x, h, color);
      break;
    default:  // case 0:
      writeFastVLineCore(x, y, h, color);
  }
}

void Arduino_Canvas::writeFastVLineCore(int16_t x, int16_t y, int16_t h, uint16_t color)
{
  // log_i("writeFastVLineCore(x: %d, y: %d, h: %d)", x, y, h);
  if (_ordered_in_range(x, 0, MAX_X) && h)
  {  // X on screen, nonzero height
    if (h < 0)
    {              // If negative height...
      y += h + 1;  //   Move Y to top edge
      h = -h;      //   Use positive height
    }
    if (y <= MAX_Y)
    {  // Not off bottom
      int16_t y2 = y + h - 1;
      if (y2 >= 0)
      {  // Not off top
        // Line partly or fully overlaps screen
        if (y < 0)
        {
          y = 0;
          h = y2 + 1;
        }  // Clip top
        if (y2 > MAX_Y)
        {
          h = MAX_Y - y + 1;
        }  // Clip bottom

        uint16_t* fb = _framebuffer + ((int32_t)y * WIDTH) + x;
        while (h--)
        {
          *fb = color;
          fb += WIDTH;
        }
      }
    }
  }
}

void Arduino_Canvas::writeFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color)
{
  if (w < 0)
  {
    x += w + 1;
    w = -w;
  }

  switch (_rotation)
  {
    case 1:
      writeFastVLineCore(_max_y - y, x, w, color);
      break;
    case 2:
      writeFastHLineCore(_width - x - w, _max_y - y, w, color);
      break;
    case 3:
      writeFastVLineCore(y, _width - x - w, w, color);
      break;
    default:  // case 0:
      writeFastHLineCore(x, y, w, color);
  }
}

/**
 * @brief Заповнює рядок парами RGB565 з вирівнюванням записів на 4 байти.
 *
 * @param[out] row Початок відрізка в буфері.
 * @param width Кількість пікселів після обрізання.
 * @param color Колір заливки.
 */
static inline void fillRowPairs(uint16_t* row, int32_t width, uint16_t color)
{
  const uint32_t pair = color | (uint32_t(color) << 16);
  int32_t i = 0;
  if (reinterpret_cast<uintptr_t>(row) & 2)
    row[i++] = color;

  for (; i + 7 < width; i += 8)
  {
    auto* dst = static_cast<uint16_t*>(__builtin_assume_aligned(row + i, 4));
    __builtin_memcpy(dst, &pair, sizeof(pair));
    __builtin_memcpy(dst + 2, &pair, sizeof(pair));
    __builtin_memcpy(dst + 4, &pair, sizeof(pair));
    __builtin_memcpy(dst + 6, &pair, sizeof(pair));
  }

  for (; i + 1 < width; i += 2)
    __builtin_memcpy(__builtin_assume_aligned(row + i, 4), &pair, sizeof(pair));

  if (i < width)
    row[i] = color;
}

void Arduino_Canvas::writeFastHLineCore(int16_t x, int16_t y, int16_t w, uint16_t color)
{
  // log_i("writeFastHLineCore(x: %d, y: %d, w: %d)", x, y, w);
  if (_ordered_in_range(y, 0, MAX_Y) && w)
  {  // Y on screen, nonzero width
    if (w < 0)
    {              // If negative width...
      x += w + 1;  //   Move X to left edge
      w = -w;      //   Use positive width
    }
    if (x <= MAX_X)
    {  // Not off right
      int16_t x2 = x + w - 1;
      if (x2 >= 0)
      {  // Not off left
        // Line partly or fully overlaps screen
        if (x < 0)
        {
          x = 0;
          w = x2 + 1;
        }  // Clip left
        if (x2 > MAX_X)
        {
          w = MAX_X - x + 1;
        }  // Clip right

        uint16_t* fb = _framebuffer + ((int32_t)y * WIDTH) + x;
        if (w >= MIN_PAIR_FILL_WIDTH)
        {
          fillRowPairs(fb, w, color);
          return;
        }

        for (int32_t i = 0; i < w; ++i)
          fb[i] = color;
      }
    }
  }
}

void Arduino_Canvas::writeFillRectPreclipped(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color)
{
  // log_i("writeFillRectPreclipped(x: %d, y: %d, w: %d, h: %d)", x, y, w, h);
  if (_rotation > 0)
  {
    int16_t t = x;
    switch (_rotation)
    {
      case 1:
        x = WIDTH - y - h;
        y = t;
        t = w;
        w = h;
        h = t;
        break;
      case 2:
        x = WIDTH - x - w;
        y = HEIGHT - y - h;
        break;
      case 3:
        x = y;
        y = HEIGHT - t - w;
        t = w;
        w = h;
        h = t;
        break;
    }
  }

#if CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31
  if (_ppa_enabled)
  {
    ppaFill(x, y, w, h, color);
  }
  else
#endif  // #if CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31
  {
    uint16_t* start = _framebuffer + y * WIDTH + x;
    if (w < MIN_PAIR_FILL_WIDTH)
    {
      if (h == 1)
      {
        for (int32_t i = 0; i < w; ++i)
          start[i] = color;

        return;
      }

      if (h == 2)
      {
        uint16_t* second_row = start + WIDTH;
        for (int32_t i = 0; i < w; ++i)
        {
          start[i] = color;
          second_row[i] = color;
        }

        return;
      }

      for (int32_t j = 0; j < h; ++j)
      {
        uint16_t* row = start + j * WIDTH;
        for (int32_t i = 0; i < w; ++i)
          row[i] = color;
      }

      return;
    }

    for (int32_t j = 0; j < h; ++j)
      fillRowPairs(start + j * WIDTH, w, color);
  }
}

void Arduino_Canvas::draw16bitRGBBitmap(int16_t x, int16_t y, const uint16_t* bitmap, int16_t w, int16_t h)
{
  if (
      ((x + w - 1) < 0) ||  // Outside left
      ((y + h - 1) < 0) ||  // Outside top
      (x > _max_x) ||       // Outside right
      (y > _max_y)          // Outside bottom
  )
    return;

  switch (_rotation)
  {
    case 1:
      drawBitmapToFramebufferRotate1(bitmap, w, h, _framebuffer, x, y, _width, _height);
      break;
    case 2:
      drawBitmapToFramebufferRotate2(bitmap, w, h, _framebuffer, x, y, _width, _height);
      break;
    case 3:
      drawBitmapToFramebufferRotate3(bitmap, w, h, _framebuffer, x, y, _width, _height);
      break;
    default:  // case 0:
      drawBitmapToFramebuffer(bitmap, w, h, _framebuffer, x, y, _width, _height);
  }
}

void Arduino_Canvas::draw16bitRGBBitmapWithTranColor(int16_t x, int16_t y, const uint16_t* bitmap, uint16_t transparent_color, int16_t w, int16_t h)
{
  if (_rotation > 0)
  {
    Arduino_GFX::draw16bitRGBBitmapWithTranColor(x, y, bitmap, transparent_color, w, h);
  }
  else
  {
    if (
        ((x + w - 1) < 0) ||  // Outside left
        ((y + h - 1) < 0) ||  // Outside top
        (x > _max_x) ||       // Outside right
        (y > _max_y)          // Outside bottom
    )
    {
      return;
    }
    else
    {
      int16_t x_skip = 0;
      if ((y + h - 1) > _max_y)
      {
        h -= (y + h - 1) - _max_y;
      }
      if (y < 0)
      {
        bitmap -= y * w;
        h += y;
        y = 0;
      }
      if ((x + w - 1) > _max_x)
      {
        x_skip = (x + w - 1) - _max_x;
        w -= x_skip;
      }
      if (x < 0)
      {
        bitmap -= x;
        x_skip -= x;
        w += x;
        x = 0;
      }

      uint16_t* row = _framebuffer + y * _width + x;
      while (h > 0)
      {
        int32_t i = 0;
        for (; i + 3 < w; i += 4, bitmap += 4)
        {
          const uint16_t p0 = bitmap[0];
          const uint16_t p1 = bitmap[1];
          const uint16_t p2 = bitmap[2];
          const uint16_t p3 = bitmap[3];

          if (p0 != transparent_color)
            row[i] = p0;
          if (p1 != transparent_color)
            row[i + 1] = p1;
          if (p2 != transparent_color)
            row[i + 2] = p2;
          if (p3 != transparent_color)
            row[i + 3] = p3;
        }

        for (; i < w; ++i)
        {
          const uint16_t pixel = *bitmap++;
          if (pixel != transparent_color)
            row[i] = pixel;
        }

        if (--h == 0)
          break;

        bitmap += x_skip;
        row += _width;
      }
    }
  }
}

void Arduino_Canvas::flushMainBuff()
{
  _output->draw16bitRGBBitmap(_output_x, _output_y, _framebuffer, WIDTH, HEIGHT);
}

#if defined(DOUBLE_BUFFERRING) && (CONFIG_IDF_TARGET_ESP32S3 || CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31)
/**
 * @brief Сигналізує про завершення копіювання GDMA.
 *
 * @param driver Драйвер копіювання.
 * @param event Подія завершення.
 * @param context Семафор очікування.
 * @return true, якщо потрібно перемкнути задачу, інакше false.
 */
static bool IRAM_ATTR copyDone(async_memcpy_handle_t driver, async_memcpy_event_t* event, void* context)
{
  BaseType_t wake = pdFALSE;
  xSemaphoreGiveFromISR(static_cast<SemaphoreHandle_t>(context), &wake);
  return wake == pdTRUE;
}
#endif

void Arduino_Canvas::duplicateMainBuff()
{
#ifdef DOUBLE_BUFFERRING
#if CONFIG_IDF_TARGET_ESP32S3 || CONFIG_IDF_TARGET_ESP32P4 || CONFIG_IDF_TARGET_ESP32S31
  if (_copy_done)
  {
    const esp_err_t err = esp_async_memcpy(_copy_driver, _framebuffer2, _framebuffer, FRAMEBUFF_SIZE, copyDone, _copy_done);
    if (err == ESP_OK)
    {
      if (xSemaphoreTake(_copy_done, pdMS_TO_TICKS(1000)) == pdTRUE)
        return;

      // DMA may still be writing the destination, so memcpy is unsafe here.
      log_e("GDMA: тайм-аут копіювання кадру");
      esp_restart();
    }

    log_w("GDMA: %s, використовую memcpy", esp_err_to_name(err));
    releaseCopyDma();
  }
#endif
  memcpy(_framebuffer2, _framebuffer, FRAMEBUFF_SIZE);
#else
  log_e("Подвійну буферизацію не було увімкнуто в налаштуваннях прошивки");
  esp_restart();
#endif  // DOUBLE_BUFFERRING
}

void Arduino_Canvas::flushSecondBuff()
{
#ifdef DOUBLE_BUFFERRING
  _output->draw16bitRGBBitmap(_output_x, _output_y, _framebuffer2, WIDTH, HEIGHT);
#else
  log_e("Подвійну буферизацію не було увімкнуто в налаштуваннях прошивки");
  esp_restart();
#endif  // DOUBLE_BUFFERRING
}

uint16_t* Arduino_Canvas::getFramebuffer()
{
  return _framebuffer;
}
