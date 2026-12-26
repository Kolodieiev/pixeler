#include "config/config.hpp"

#if JME_ENABLED

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>

#include "Machine.h"
#include "Diagnostics.h"
#include "config/config.hpp"
#include "defines.h"
#include "driver/graphics/DisplayWrapper.h"

namespace pixeler::jme
{
  static constexpr uint32_t ANCHOR_HCENTER = 1;
  static constexpr uint32_t ANCHOR_VCENTER = 2;
  static constexpr uint32_t ANCHOR_LEFT = 4;
  static constexpr uint32_t ANCHOR_RIGHT = 8;
  static constexpr uint32_t ANCHOR_TOP = 16;
  static constexpr uint32_t ANCHOR_BOTTOM = 32;
  static constexpr uint32_t ANCHOR_BASELINE = 64;
  static constexpr uint8_t STYLE_BOLD = 1;
  static constexpr uint8_t STYLE_ITALIC = 2;
  static constexpr uint8_t STYLE_UNDERLINED = 4;
  static constexpr uint8_t STROKE_SOLID = 0;
  static constexpr uint8_t STROKE_DOTTED = 1;
  static constexpr uint8_t SIZE_SMALL = 8;
  static constexpr uint8_t SIZE_LARGE = 16;
  static constexpr uint8_t FACE_MONOSPACE = 32;
  static constexpr uint8_t FACE_PROPORTIONAL = 64;
  static constexpr uint16_t REGION_ROW_PIXELS = 64;
  static constexpr float RADIANS_PER_DEGREE = 0.017453292519943295f;
  static constexpr uint8_t NOKIA_TRANSFORMS[] = {0, 6, 3, 5, 1, 7, 2, 4, 2, 4, 1, 7, 3, 5, 0, 6};

  /**
   * @brief Заповнює відрізок RGB565 вирівняними записами пар пікселів.
   *
   * @param[out] pixels Початок відрізка.
   * @param count Кількість пікселів.
   * @param color Колір заливки.
   */
  static inline void fillPixels(uint16_t* pixels, uint32_t count, uint16_t color)
  {
    if (count < 8)
    {
      for (uint32_t i = 0; i < count; ++i)
        pixels[i] = color;
      return;
    }

    if (count && (reinterpret_cast<uintptr_t>(pixels) & 2))
    {
      *pixels++ = color;
      --count;
    }
    const uint32_t pair = color | (static_cast<uint32_t>(color) << 16);
    while (count >= 8)
    {
      std::memcpy(pixels, &pair, sizeof(pair));
      std::memcpy(pixels + 2, &pair, sizeof(pair));
      std::memcpy(pixels + 4, &pair, sizeof(pair));
      std::memcpy(pixels + 6, &pair, sizeof(pair));
      pixels += 8;
      count -= 8;
    }
    while (count >= 2)
    {
      std::memcpy(pixels, &pair, sizeof(pair));
      pixels += 2;
      count -= 2;
    }
    if (count)
      *pixels = color;
  }

  static uint16_t rgb565(uint32_t rgb)
  {
    return ((rgb >> 8) & 0xf800) | ((rgb >> 5) & 0x07e0) | ((rgb >> 3) & 0x001f);
  }

  static const uint8_t* glyphData(const uint8_t* font, char16_t ch)
  {
    const auto read_word = [](const uint8_t* p)
    { return (p[0] << 8) | p[1]; };
    const uint8_t* glyph = font + 23;
    if (ch < 256)
    {
      if (ch >= 'A')
        glyph += read_word(font + (ch >= 'a' ? 19 : 17));

      for (; glyph[1] && glyph[0] <= ch; glyph += glyph[1])
        if (glyph[0] == ch)
          return glyph + 2;
    }
    else
    {
      glyph += read_word(font + 21);
      for (const uint8_t* index = glyph;; index += 4)
      {
        glyph += read_word(index);
        if (read_word(index + 2) >= ch)
          break;
      }

      for (; read_word(glyph) && read_word(glyph) <= ch; glyph += glyph[2])
        if (read_word(glyph) == ch)
          return glyph + 3;
    }
    return nullptr;
  }

  // Дані вбудованих шрифтів Pixeler у форматі U8g2, молодші біти першими.
  static uint32_t glyphBits(const uint8_t* data, unsigned& bit, unsigned count)
  {
    const uint8_t* p = data + bit / 8;
    const unsigned value = (p[0] | (p[1] << 8)) >> (bit % 8);
    bit += count;
    return value & ((1u << count) - 1);
  }

  static int32_t lastPixel(int32_t start, int32_t extent)
  {
    return start > INT32_MAX - extent ? INT32_MAX : start + extent;
  }

  static ClipRect intersect(ClipRect bounds, int32_t x, int32_t y, int32_t w, int32_t h)
  {
    if (w <= 0 || h <= 0)
      return {};

    const int32_t left = std::max<int32_t>(bounds.left, x);
    const int32_t top = std::max<int32_t>(bounds.top, y);
    const int32_t right = std::min<int32_t>(bounds.right, lastPixel(x, w));
    const int32_t bottom = std::min<int32_t>(bounds.bottom, lastPixel(y, h));
    if (left >= right || top >= bottom)
      return {};

    return {static_cast<uint16_t>(left), static_cast<uint16_t>(top),
            static_cast<uint16_t>(right), static_cast<uint16_t>(bottom)};
  }

  ClipRect Machine::canvasRegion(const Slot* region)
  {
    const ClipRect bounds{0, 0, _width, canvasHeight(_current)};
    return region ? intersect(bounds, region[0].bits, region[1].bits, region[2].bits, region[3].bits) : bounds;
  }

  bool Machine::drawCommands()
  {
    const uint16_t top = canvasHeight(_current);
    if (top == _height)
      return true;

    _display.fillRect((UI_WIDTH - _width) / 2, (UI_HEIGHT - _height) / 2 + top, _width, _height - top, 0);
    const bool game = instanceOf(_current, "javax/microedition/lcdui/game/GameCanvas");
    const Slot list = *_heap.field(_current, game ? 3 : 1);
    const uint16_t mid = _width / 2;
    for (unsigned side = 0; side < 2; ++side)
    {
      const Slot* label = _heap.field(selectCommand(list, side), 0);
      if (!label)
        continue;

      const uint16_t left = side ? mid : 0;
      const uint16_t right = side ? _width : mid;
      const Slot args[] = {{UINT32_MAX, Kind::PEN}, *label, {side ? _width - 2u : 2u, Kind::INT}, {top + 2u, Kind::INT}, {ANCHOR_TOP | (side ? ANCHOR_RIGHT : ANCHOR_LEFT), Kind::INT}};
      Slot result{};
      const GraphicsState saved = _screen;
      _screen = {{}, 0xffffff, 0, 0, {left, top, right, _height}, SIZE_SMALL};
      const bool drawn = fontOp({"javax/microedition/lcdui/Graphics", "drawString", "(Ljava/lang/String;III)V"}, args, result);
      _screen = saved;
      if (!drawn)
        return false;
    }
    return true;
  }

  bool Machine::flushCanvas(Slot canvas, ClipRect region)
  {
    const Slot* buffer = _heap.field(canvas, 1);
    if (!buffer)
      return false;

    const ImageData image = _heap.image(*buffer);
    const uint16_t* pixels = image.pixels;
    if (!pixels || image.width != _width || image.height != _height)
      return false;

    const auto [left, top, right, bottom] = region;
    const int32_t dx = (UI_WIDTH - _width) / 2 + left;
    const int32_t dy = (UI_HEIGHT - _height) / 2;
#if JME_DIAGNOSTICS_ENABLED
    const uint32_t copy_started = diagnosticMicros();
#endif
    if (right - left == _width)
    {
      _display.drawBitmap(dx, dy + top, pixels + top * _width, _width, bottom - top);
    }
    else
    {
      for (int32_t y = top; y < bottom; ++y)
        _display.drawBitmap(dx, dy + y, pixels + y * _width + left, right - left, 1);
    }

#if JME_DIAGNOSTICS_ENABLED
    _diagnostics.copy_us += static_cast<uint32_t>(diagnosticMicros()) - copy_started;
    _diagnostics.copy_pixels += (right - left) * (bottom - top);
    ++_diagnostics.copy_calls;
#endif
    if (!drawCommands())
      return false;

    _status = Status::FRAME_READY;
    return true;
  }

  bool Machine::fontOp(MemberRef method, const Slot* args, Slot& result)
  {
    const auto [owner, name, signature] = method;
    const bool graphics = owner == "javax/microedition/lcdui/Graphics";
    if (!graphics && name == "getDefaultFont")
    {
      if (signature != "()Ljavax/microedition/lcdui/Font;")
        return false;

      result = {0, Kind::FONT};
      return true;
    }
    if (!graphics && name == "getFont")
    {
      if (signature != "(III)Ljavax/microedition/lcdui/Font;")
        return false;

      const uint32_t face = args[0].bits;
      const uint32_t style = args[1].bits;
      const uint32_t size = args[2].bits;
      if ((face && face != FACE_MONOSPACE && face != FACE_PROPORTIONAL) || style > 7 ||
          (size && size != SIZE_SMALL && size != SIZE_LARGE))
        return false;

      result = {face | style | size, Kind::FONT};
      return true;
    }
    GraphicsState* state = nullptr;
    if (graphics)
    {
      if (args[0].kind != Kind::PEN)
        return false;

      state = args[0].bits == UINT32_MAX ? &_screen : _heap.graphics(args[0]);
      if (!state)
        return false;

      if (name == "setFont" && signature == "(Ljavax/microedition/lcdui/Font;)V")
      {
        state->font = args[1].kind == Kind::NIL ? 0 : args[1].bits;
        return true;
      }
      if (name == "getFont" && signature == "()Ljavax/microedition/lcdui/Font;")
      {
        result = {state->font, Kind::FONT};
        return true;
      }
    }
    else if (args[0].kind != Kind::FONT)
    {
      return false;
    }

    const uint32_t id = graphics ? state->font : args[0].bits;
    const uint32_t size = id & (SIZE_SMALL | SIZE_LARGE);
    const uint32_t face = id & (FACE_MONOSPACE | FACE_PROPORTIONAL);
    const uint8_t* font = size == SIZE_SMALL ? font_6x12 : (size == SIZE_LARGE ? font_10x20 : font_8x13);
    const uint32_t height = font[10];
    const uint32_t baseline = height + static_cast<int8_t>(font[12]);
    if (!graphics && (signature == "()I" || signature == "()Z"))
    {
      result.kind = Kind::INT;
      if (signature == "()I")
      {
        if (name == "getHeight")
          result.bits = height;
        else if (name == "getBaselinePosition")
          result.bits = baseline;
        else if (name == "getStyle")
          result.bits = id & 7;
        else if (name == "getFace")
          result.bits = face;
        else if (name == "getSize")
          result.bits = size;
        else
          return false;
      }
      else if (name == "isPlain")
        result.bits = !(id & 7);
      else if (name == "isBold")
        result.bits = (id & STYLE_BOLD) != 0;
      else if (name == "isItalic")
        result.bits = (id & STYLE_ITALIC) != 0;
      else if (name == "isUnderlined")
        result.bits = (id & STYLE_UNDERLINED) != 0;
      else
        return false;

      return true;
    }

    const bool single = graphics ? name == "drawChar" && signature == "(CIII)V" :
                                   name == "charWidth" && signature == "(C)I";
    const bool array = graphics ? name == "drawChars" && signature == "([CIIIII)V" :
                                  name == "charsWidth" && signature == "([CII)I";
    const bool substring = graphics ? name == "drawSubstring" && signature == "(Ljava/lang/String;IIIII)V" :
                                      name == "substringWidth" && signature == "(Ljava/lang/String;II)I";
    const bool string = graphics ? name == "drawString" && signature == "(Ljava/lang/String;III)V" :
                                   name == "stringWidth" && signature == "(Ljava/lang/String;)I";
    if (!single && !array && !substring && !string)
      return false;

    const char16_t unit = args[1].bits;
    std::u16string_view text{&unit, 1};
    if (!single)
    {
      uint32_t length = 0;
      const char16_t* data = _heap.chars(args[1], length);
      if (!data)
        return false;

      const uint32_t offset = string ? 0 : args[2].bits;
      uint32_t count = string ? length : args[3].bits;
      if (offset > length || count > INT32_MAX)
        return false;

      if (count > length - offset) [[unlikely]]
      {
        if (!graphics || !substring)
          return false;

        log_e("JME: Graphics.drawSubstring: offset=%u length=%u string length=%u; truncated", offset, count, length);
        count = length - offset;
      }

      text = {data + offset, count};
    }

    const int32_t bold = (id & STYLE_BOLD) != 0;
    const bool italic = id & STYLE_ITALIC;
    const int32_t cell = font[9];
    const auto advance = [&](int32_t width)
    {
      return (face == FACE_PROPORTIONAL ? (width ? width + 1 : cell / 2) : cell) + bold;
    };
    const uint8_t* fallback = glyphData(font, '?');
    struct GlyphCacheEntry
    {
      const uint8_t* data;
      char16_t character;
    };
    GlyphCacheEntry glyph_cache[16]{};
    const auto glyph = [&](char16_t ch)
    {
      GlyphCacheEntry& cached = glyph_cache[ch % 16];
      if (cached.data && cached.character == ch)
        return cached.data;

      const uint8_t* data = glyphData(font, ch);
      cached = {data ? data : fallback, ch};
      return cached.data;
    };
    const Slot* position = graphics ? args + (single || string ? 2 : 4) : nullptr;
    const uint32_t anchor = graphics && position[2].bits ? position[2].bits : ANCHOR_LEFT | ANCHOR_TOP;
    const uint32_t horizontal = anchor & (ANCHOR_LEFT | ANCHOR_RIGHT | ANCHOR_HCENTER);
    const uint32_t vertical = anchor & (ANCHOR_TOP | ANCHOR_BOTTOM | ANCHOR_BASELINE);
    if ((horizontal | vertical) != anchor || !horizontal || (horizontal & (horizontal - 1)) ||
        !vertical || (vertical & (vertical - 1)))
      return false;

    uint32_t width = 0;
    if (!graphics || horizontal != ANCHOR_LEFT)
    {
      if (face == FACE_PROPORTIONAL)
      {
        for (char16_t ch : text)
        {
          unsigned bit = 0;
          width += advance(glyphBits(glyph(ch), bit, font[4]));
        }
      }
      else
      {
        width = text.size() * (cell + bold);
      }
    }
    if (!graphics)
    {
      result = {width, Kind::INT};
      return true;
    }

    if (!state->alpha)
      return true;

    const uint32_t dy = vertical == ANCHOR_TOP ? 0 : (vertical == ANCHOR_BOTTOM ? height : baseline);
    const int32_t y = position[1].bits + state->translate_y - dy;
    const ClipRect clip = state->clip;
    if (clip.empty() || y >= clip.bottom || y <= static_cast<int32_t>(clip.top) - static_cast<int32_t>(height))
      return true;

    int32_t x = position[0].bits + state->translate_x - (horizontal == ANCHOR_HCENTER ? width / 2 : width);
    const ImageData target = _heap.image(state->buffer);
    if (state != &_screen && !target.writable)
      return false;

    const uint16_t color = rgb565(state->rgb);
    const auto span = [&](int32_t left, int32_t row, int32_t count)
    {
      if (row < clip.top || row >= clip.bottom)
        return;

      const int32_t right = std::min<int32_t>(left + count, clip.right);
      left = std::max<int32_t>(left, clip.left);
      if (right <= left)
        return;

      if (target.pixels)
        fillPixels(target.pixels + row * target.width + left, right - left, color);
      else
      {
        if (!_paint_depth)
          _outside_screen_drawn = true;
        _display.fillRect((UI_WIDTH - _width) / 2 + left, (UI_HEIGHT - _height) / 2 + row, right - left, 1, color);
      }
    };

    for (char16_t ch : text)
    {
      if (x >= clip.right)
        break;

      const uint8_t* data = glyph(ch);
      unsigned bit = 0;
      const int32_t w = glyphBits(data, bit, font[4]);
      const int32_t step = advance(w);
      if (x + step + 4 > clip.left)
      {
        const int32_t h = glyphBits(data, bit, font[5]);
        const auto signedBits = [&](unsigned bits)
        {
          return static_cast<int32_t>(glyphBits(data, bit, bits)) - (1 << (bits - 1));
        };
        const int32_t bearing = signedBits(font[6]);
        const int32_t left = x + (face == FACE_PROPORTIONAL ? 0 : bearing);
        const int32_t top = y + static_cast<int32_t>(baseline) - h - signedBits(font[7]);
        bit += font[8];
        int32_t pos = 0;
        while (pos < w * h)
        {
          const int32_t skip = glyphBits(data, bit, font[2]);
          const int32_t ink = glyphBits(data, bit, font[3]);
          do
          {
            pos += skip;
            const int32_t end = std::min(pos + ink, w * h);
            if (pos < end)
            {
              int32_t row = pos / w;
              int32_t col = pos % w;
              while (pos < end)
              {
                const int32_t run = std::min(w - col, end - pos);
                span(left + col + (italic ? (h - row - 1) / 5 : 0), top + row, run + bold);
                pos += run;
                ++row;
                col = 0;
              }
            }
          } while (glyphBits(data, bit, 1));
        }
        if (id & STYLE_UNDERLINED)
          span(x, y + static_cast<int32_t>(baseline) + 1, step);
      }
      x += step;
    }
    return true;
  }

  bool Machine::directGraphicsOp(MemberRef method, uint16_t count)
  {
    const auto name = method.name;
    const auto signature = method.descriptor;
    Slot* args = _slots.get() + _top - count;
    if (args[0].kind != Kind::PEN) [[unlikely]]
      return false;

    GraphicsState* state = args[0].bits == UINT32_MAX ? &_screen : _heap.graphics(args[0]);
    if (!state) [[unlikely]]
      return false;

    if (name == "setARGBColor" && signature == "(I)V")
    {
      state->rgb = args[1].bits & 0xffffffu;
      state->alpha = args[1].bits >> 24;
      _top -= count;
      return true;
    }
    if (name == "getAlphaComponent" && signature == "()I")
    {
      args[0] = {state->alpha, Kind::INT};
      _top -= count - 1;
      return true;
    }

    if (name == "drawImage" && signature == "(Ljavax/microedition/lcdui/Image;IIII)V")
    {
      if (args[1].kind == Kind::NIL)
        return raiseException("java/lang/NullPointerException");

      const ImageData image = _heap.image(args[1]);
      const uint32_t manipulation = args[5].bits;
      const uint32_t rotation = manipulation & ~0x6000u;
      if (!image.pixels || rotation > 270 || rotation % 90)
        return raiseException("java/lang/IllegalArgumentException");
      if (_top > MAX_SLOTS - 4) [[unlikely]]
      {
        log_e("JME: недостатньо місця на стеку для DirectGraphics.drawImage");
        return false;
      }

      const uint32_t index = ((manipulation & 0x2000u) ? 8 : 0) + ((manipulation & 0x4000u) ? 4 : 0) + rotation / 90;
      const Slot region[] = {args[0], args[1], {0, Kind::INT}, {0, Kind::INT}, {image.width, Kind::INT}, {image.height, Kind::INT}, {NOKIA_TRANSFORMS[index], Kind::INT}, args[2], args[3], args[4]};
      std::copy(std::begin(region), std::end(region), args);
      _top += 4;
      return draw({"javax/microedition/lcdui/Graphics", "drawRegion", "(Ljavax/microedition/lcdui/Image;IIIIIIII)V"}, 10);
    }

    if (name != "fillPolygon" || signature != "([II[IIII)V")
      return false;

    if (args[1].kind == Kind::NIL || args[3].kind == Kind::NIL)
      return raiseException("java/lang/NullPointerException");

    uint32_t x_length = 0;
    uint32_t y_length = 0;
    const uint32_t* xs = _heap.integers(args[1], x_length);
    const uint32_t* ys = _heap.integers(args[3], y_length);
    if (!xs || !ys) [[unlikely]]
      return false;

    const uint32_t x_offset = args[2].bits;
    const uint32_t y_offset = args[4].bits;
    const uint32_t points = args[5].bits;
    if (x_offset > x_length || y_offset > y_length || points > x_length - x_offset || points > y_length - y_offset)
      return raiseException("java/lang/ArrayIndexOutOfBoundsException");

    const ImageData target = _heap.image(state->buffer);
    if (state != &_screen && !target.writable) [[unlikely]]
      return false;

    const uint32_t argb = args[6].bits;
    const uint32_t alpha = argb >> 24;
    if (points < 3 || !alpha || state->clip.empty())
    {
      _top -= count;
      return true;
    }
    if (points > UINT32_MAX / sizeof(float))
      return raiseException("java/lang/OutOfMemoryError");

    std::unique_ptr<float[], ReleaseBuffer> crossings(static_cast<float*>(ps_malloc(points * sizeof(float))));
    if (!crossings) [[unlikely]]
    {
      log_e("JME: не вдалося виділити пам'ять для багатокутника: вершин=%u", points);
      return raiseException("java/lang/OutOfMemoryError");
    }

    const int32_t translate_x = state->translate_x;
    const int32_t translate_y = state->translate_y;
    const uint16_t color = rgb565(argb);
    for (int32_t y = state->clip.top; y < state->clip.bottom; ++y)
    {
      const float scan_y = static_cast<float>(y) - static_cast<float>(translate_y);
      uint32_t used = 0;
      for (uint32_t i = 0, j = points - 1; i < points; j = i++)
      {
        const float y0 = static_cast<float>(static_cast<int32_t>(ys[y_offset + j]));
        const float y1 = static_cast<float>(static_cast<int32_t>(ys[y_offset + i]));
        if ((y0 <= scan_y && y1 > scan_y) || (y1 <= scan_y && y0 > scan_y))
        {
          const float x0 = static_cast<float>(static_cast<int32_t>(xs[x_offset + j]));
          const float x1 = static_cast<float>(static_cast<int32_t>(xs[x_offset + i]));
          crossings[used++] = x0 + (scan_y - y0) * (x1 - x0) / (y1 - y0) + static_cast<float>(translate_x);
        }
      }
      std::sort(crossings.get(), crossings.get() + used);
      for (uint32_t i = 0; i + 1 < used; i += 2)
      {
        const float left = std::max<float>(state->clip.left, crossings[i]);
        const float right = std::min<float>(state->clip.right, crossings[i + 1]);
        if (left >= right)
          continue;

        const int32_t first = static_cast<int32_t>(ceilf(left));
        const int32_t last = static_cast<int32_t>(ceilf(right));
        if (first >= last)
          continue;
        if (!target.pixels)
        {
          if (!_paint_depth)
            _outside_screen_drawn = true;
          _display.fillRect((UI_WIDTH - _width) / 2 + first, (UI_HEIGHT - _height) / 2 + y, last - first, 1, color);
        }
        else if (alpha == 255)
          std::fill_n(target.pixels + y * target.width + first, last - first, color);
        else
          for (int32_t x = first; x < last; ++x)
          {
            uint16_t& pixel = target.pixels[y * target.width + x];
            const uint32_t red = (((color >> 11) & 31) * alpha + ((pixel >> 11) & 31) * (255 - alpha)) / 255;
            const uint32_t green = (((color >> 5) & 63) * alpha + ((pixel >> 5) & 63) * (255 - alpha)) / 255;
            const uint32_t blue = ((color & 31) * alpha + (pixel & 31) * (255 - alpha)) / 255;
            pixel = (red << 11) | (green << 5) | blue;
          }
      }
    }
    _top -= count;
    return true;
  }

  Machine::GraphicsOp Machine::classifyGraphicsOp(MemberRef method)
  {
    const auto name = method.name;
    const auto signature = method.descriptor;
    if (signature == "()I")
    {
      if (name == "getColor")
        return GraphicsOp::GET_COLOR;
      if (name == "getStrokeStyle")
        return GraphicsOp::GET_STROKE_STYLE;
      if (name == "getRedComponent")
        return GraphicsOp::GET_RED;
      if (name == "getGreenComponent")
        return GraphicsOp::GET_GREEN;
      if (name == "getBlueComponent")
        return GraphicsOp::GET_BLUE;
      if (name == "getTranslateX")
        return GraphicsOp::GET_TRANSLATE_X;
      if (name == "getTranslateY")
        return GraphicsOp::GET_TRANSLATE_Y;
      if (name == "getClipX")
        return GraphicsOp::GET_CLIP_X;
      if (name == "getClipY")
        return GraphicsOp::GET_CLIP_Y;
      if (name == "getClipWidth")
        return GraphicsOp::GET_CLIP_W;
      if (name == "getClipHeight")
        return GraphicsOp::GET_CLIP_H;
      return GraphicsOp::NONE;
    }
    if (signature == "(IIII)V")
    {
      if (name == "drawLine")
        return GraphicsOp::DRAW_LINE;
      if (name == "fillRect")
        return GraphicsOp::FILL_RECT;
      if (name == "drawRect")
        return GraphicsOp::DRAW_RECT;
      if (name == "setClip")
        return GraphicsOp::SET_CLIP;
      if (name == "clipRect")
        return GraphicsOp::CLIP_RECT;
      return GraphicsOp::NONE;
    }
    if (name == "getDisplayColor" && signature == "(I)I")
      return GraphicsOp::GET_DISPLAY_COLOR;
    if (signature == "(I)V")
    {
      if (name == "setColor")
        return GraphicsOp::SET_COLOR_1;
      if (name == "setStrokeStyle")
        return GraphicsOp::SET_STROKE_STYLE;
      return GraphicsOp::NONE;
    }
    if (name == "translate" && signature == "(II)V")
      return GraphicsOp::TRANSLATE;
    if (name == "setColor" && signature == "(III)V")
      return GraphicsOp::SET_COLOR_3;
    if (name == "drawImage" && signature == "(Ljavax/microedition/lcdui/Image;III)V")
      return GraphicsOp::DRAW_IMAGE;
    if (name == "drawRegion" && signature == "(Ljavax/microedition/lcdui/Image;IIIIIIII)V")
      return GraphicsOp::DRAW_REGION;
    if (name == "drawRGB" && signature == "([IIIIIIIZ)V")
      return GraphicsOp::DRAW_RGB;
    if (signature == "(IIIIII)V")
    {
      if (name == "drawArc")
        return GraphicsOp::DRAW_ARC;
      if (name == "fillArc")
        return GraphicsOp::FILL_ARC;
      if (name == "fillTriangle")
        return GraphicsOp::FILL_TRIANGLE;
    }
    return GraphicsOp::NONE;
  }

  bool Machine::draw(MemberRef method, uint16_t available)
  {
    return drawOp(classifyGraphicsOp(method), available);
  }

  bool Machine::drawOp(GraphicsOp op, uint16_t available)
  {
    if (op == GraphicsOp::NONE) [[unlikely]]
      return false;

    static constexpr uint8_t OP_COUNTS[] = {
        0,                                   // NONE
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,     // GET_*
        1,                                   // GET_DISPLAY_COLOR
        1, 1, 2, 3,                          // SET_COLOR_1, SET_STROKE_STYLE, TRANSLATE, SET_COLOR_3
        4, 9, 8,                             // DRAW_IMAGE, DRAW_REGION, DRAW_RGB
        6, 6, 6,                             // DRAW_ARC, FILL_ARC, FILL_TRIANGLE
        4, 4, 4, 4, 4                        // FILL_RECT, DRAW_RECT, DRAW_LINE, CLIP_RECT, SET_CLIP
    };
    const uint16_t count = OP_COUNTS[static_cast<uint8_t>(op)];
    if (available <= count) [[unlikely]]
      return false;

    Slot* args = _slots.get() + _top - count;
    const Slot pen = args[-1];
    if ((op == GraphicsOp::DRAW_REGION || op == GraphicsOp::DRAW_IMAGE ||
         op == GraphicsOp::SET_COLOR_1 || op == GraphicsOp::SET_COLOR_3) &&
        pen.kind == Kind::NIL) [[unlikely]]
      return raiseException("java/lang/NullPointerException");
    if (pen.kind != Kind::PEN) [[unlikely]]
    {
      log_e("JME: Graphics op=%u: pen.kind=%u bits=0x%x", static_cast<unsigned>(op), static_cast<unsigned>(pen.kind), pen.bits);
      return false;
    }

    GraphicsState* state = pen.bits == UINT32_MAX ? &_screen : _heap.graphics(pen);
    if (!state) [[unlikely]]
    {
      log_e("JME: Graphics op=%u: state=null bits=0x%x", static_cast<unsigned>(op), pen.bits);
      return false;
    }

    if (!count)
    {
      uint32_t value = 0;
      switch (op)
      {
        case GraphicsOp::GET_COLOR:
          value = state->rgb;
          break;
        case GraphicsOp::GET_STROKE_STYLE:
          value = state->stroke_style;
          break;
        case GraphicsOp::GET_RED:
          value = state->rgb >> 16;
          break;
        case GraphicsOp::GET_GREEN:
          value = (state->rgb >> 8) & 255;
          break;
        case GraphicsOp::GET_BLUE:
          value = state->rgb & 255;
          break;
        case GraphicsOp::GET_TRANSLATE_X:
          value = state->translate_x;
          break;
        case GraphicsOp::GET_TRANSLATE_Y:
          value = state->translate_y;
          break;
        case GraphicsOp::GET_CLIP_X:
          value = state->clip.left - state->translate_x;
          break;
        case GraphicsOp::GET_CLIP_Y:
          value = state->clip.top - state->translate_y;
          break;
        case GraphicsOp::GET_CLIP_W:
          value = state->clip.right - state->clip.left;
          break;
        case GraphicsOp::GET_CLIP_H:
          value = state->clip.bottom - state->clip.top;
          break;
        default:
          return false;
      }

      args[-1] = {value, Kind::INT};
      return true;
    }

    const bool region_image = op == GraphicsOp::DRAW_REGION;
    const bool bitmap = op == GraphicsOp::DRAW_IMAGE || region_image || op == GraphicsOp::DRAW_RGB;
    for (uint16_t i = bitmap; i < count; ++i)
      if (args[i].kind != Kind::INT) [[unlikely]]
      {
        log_e("JME: Graphics op=%u: arg[%u].kind=%u", static_cast<unsigned>(op), static_cast<unsigned>(i), static_cast<unsigned>(args[i].kind));
        return false;
      }

    if (op == GraphicsOp::GET_DISPLAY_COLOR)
    {
      args[-1] = {args[0].bits & 0xffffffu, Kind::INT};
      --_top;
      return true;
    }

    if (op == GraphicsOp::SET_STROKE_STYLE)
    {
      if (args[0].bits != STROKE_SOLID && args[0].bits != STROKE_DOTTED) [[unlikely]]
        return raiseException("java/lang/IllegalArgumentException");

      state->stroke_style = args[0].bits;
      _top -= 2;
      return true;
    }

    const ImageData target = state == &_screen ? ImageData{} : _heap.image(state->buffer);
    if (state != &_screen && !target.writable) [[unlikely]]
    {
      log_e("JME: Graphics op=%u: buffer.kind=%u bits=0x%x writable=%u", static_cast<unsigned>(op),
            static_cast<unsigned>(state->buffer.kind), state->buffer.bits, static_cast<unsigned>(target.writable));
      return false;
    }

    if (state == &_screen && !_paint_depth && !state->clip.empty() &&
        op >= GraphicsOp::DRAW_IMAGE && op <= GraphicsOp::DRAW_LINE)
      _outside_screen_drawn = true;

    if (op == GraphicsOp::DRAW_RGB)
    {
      if (args[0].kind == Kind::NIL) [[unlikely]]
        return raiseException("java/lang/NullPointerException");

      uint32_t length = 0;
      const uint32_t* pixels = _heap.integers(args[0], length);
      if (!pixels) [[unlikely]]
        return false;

      const int32_t offset = static_cast<int32_t>(args[1].bits);
      const int32_t scan = static_cast<int32_t>(args[2].bits);
      const int32_t x = static_cast<int32_t>(args[3].bits + state->translate_x);
      const int32_t y = static_cast<int32_t>(args[4].bits + state->translate_y);
      const int32_t width = static_cast<int32_t>(args[5].bits);
      const int32_t height = static_cast<int32_t>(args[6].bits);
      if (width <= 0 || height <= 0)
      {
        _top -= count + 1;
        return true;
      }

      const int64_t last = static_cast<int64_t>(offset) + static_cast<int64_t>(height - 1) * scan;
      if (std::min<int64_t>(offset, last) < 0 || std::max<int64_t>(offset, last) + width - 1 >= length) [[unlikely]]
        return raiseException("java/lang/ArrayIndexOutOfBoundsException");

      const ClipRect region = intersect(state->clip, x, y, width, height);
      const bool alpha = args[7].bits != 0;
      uint16_t row_buffer[REGION_ROW_PIXELS];
      uint32_t source = static_cast<uint32_t>(static_cast<int64_t>(offset) +
                        (static_cast<int64_t>(region.top) - y) * scan + static_cast<int64_t>(region.left) - x);
      for (uint32_t row = region.top; row < region.bottom; ++row, source += static_cast<uint32_t>(scan))
      {
        if (!alpha)
        {
          const uint32_t width = region.right - region.left;
          if (target.pixels)
          {
            uint16_t* destination = target.pixels + row * target.width + region.left;
            for (uint32_t col = 0; col < width; ++col)
              destination[col] = rgb565(pixels[source + col]);
          }
          else
          {
            for (uint32_t start = 0; start < width; start += REGION_ROW_PIXELS)
            {
              const uint32_t length = std::min<uint32_t>(REGION_ROW_PIXELS, width - start);
              for (uint32_t col = 0; col < length; ++col)
                row_buffer[col] = rgb565(pixels[source + start + col]);
              _display.drawBitmap((UI_WIDTH - _width) / 2 + region.left + start, (UI_HEIGHT - _height) / 2 + row,
                                  row_buffer, length, 1);
            }
          }
          continue;
        }

        if (target.pixels)
        {
          uint16_t* destination = target.pixels + row * target.width + region.left;
          for (uint32_t col = 0; col < region.right - region.left; ++col)
          {
            const uint32_t argb = pixels[source + col];
            if ((argb >> 24) == 255)
              destination[col] = rgb565(argb);
          }
        }
        else
        {
          uint32_t used = 0;
          uint32_t start = region.left;
          for (uint32_t col = region.left; col < region.right; ++col)
          {
            const uint32_t argb = pixels[source + col - region.left];
            if ((argb >> 24) == 255)
            {
              if (!used)
                start = col;
              row_buffer[used++] = rgb565(argb);
            }
            if (used && (used == REGION_ROW_PIXELS || (argb >> 24) != 255 || col + 1 == region.right))
            {
              _display.drawBitmap((UI_WIDTH - _width) / 2 + start, (UI_HEIGHT - _height) / 2 + row, row_buffer, used, 1);
              used = 0;
            }
          }
        }
      }
      _top -= count + 1;
      return true;
    }

    if (region_image)
    {
      if (args[0].kind == Kind::NIL)
        return raiseException("java/lang/NullPointerException");

      const ImageData image = _heap.image(args[0]);
      if (!image.pixels)
        return false;

      const uint32_t sx = args[1].bits;
      const uint32_t sy = args[2].bits;
      const uint32_t sw = args[3].bits;
      const uint32_t sh = args[4].bits;
      const uint32_t transform = args[5].bits;
      const uint32_t anchor = args[8].bits ? args[8].bits : (ANCHOR_LEFT | ANCHOR_TOP);
      const uint32_t horizontal = anchor & (ANCHOR_LEFT | ANCHOR_RIGHT | ANCHOR_HCENTER);
      const uint32_t vertical = anchor & (ANCHOR_TOP | ANCHOR_BOTTOM | ANCHOR_VCENTER);
      if (sx > image.width || sy > image.height || sw > image.width - sx || sh > image.height - sy ||
          transform > 7 || (target.pixels && target.pixels == image.pixels) || (horizontal | vertical) != anchor ||
          !horizontal || (horizontal & (horizontal - 1)) || !vertical || (vertical & (vertical - 1)))
        return raiseException("java/lang/IllegalArgumentException");

      _top -= count + 1;
      if (!sw || !sh)
        return true;

      const uint32_t width = transform & 4 ? sh : sw;
      const uint32_t height = transform & 4 ? sw : sh;
      const uint32_t dx = horizontal == ANCHOR_LEFT ? 0 : (horizontal == ANCHOR_RIGHT ? width : width / 2);
      const uint32_t dy = vertical == ANCHOR_TOP ? 0 : (vertical == ANCHOR_BOTTOM ? height : height / 2);
      const int32_t x = args[6].bits + state->translate_x - dx;
      const int32_t y = args[7].bits + state->translate_y - dy;
      const ClipRect region = intersect(state->clip, x, y, width, height);
      if (region.empty())
        return true;

      const uint32_t row_width = region.right - region.left;
      if (!transform && row_width == image.width)
      {
        const uint16_t* source = image.pixels + (sy + static_cast<uint32_t>(region.top - y)) * image.width;
        const uint32_t rows = region.bottom - region.top;
        if (!target.pixels)
        {
          const int32_t screen_x = (UI_WIDTH - _width) / 2 + region.left;
          const int32_t screen_y = (UI_HEIGHT - _height) / 2 + region.top;
          if (image.opaque)
            _display.drawBitmap(screen_x, screen_y, source, row_width, rows);
          else
            _display.drawBitmapTransp(screen_x, screen_y, source, row_width, rows);
          return true;
        }
        if (image.opaque && row_width == target.width)
        {
          memcpy(target.pixels + region.top * target.width, source, row_width * rows * sizeof(uint16_t));
          return true;
        }
      }
      const int32_t step = transform & 4 ? (transform & 1 ? -image.width : image.width) : (transform & 2 ? -1 : 1);
      uint16_t row_buffer[REGION_ROW_PIXELS];
      for (int32_t row = region.top; row < region.bottom; ++row)
      {
        const uint32_t px = static_cast<uint32_t>(region.left - x);
        const uint32_t py = static_cast<uint32_t>(row - y);
        uint32_t u = px;
        uint32_t v = py;
        switch (transform)
        {
          case 1:
            v = sh - 1 - py;
            break;
          case 2:
            u = sw - 1 - px;
            break;
          case 3:
            u = sw - 1 - px;
            v = sh - 1 - py;
            break;
          case 4:
            u = py;
            v = px;
            break;
          case 5:
            u = py;
            v = sh - 1 - px;
            break;
          case 6:
            u = sw - 1 - py;
            v = px;
            break;
          case 7:
            u = sw - 1 - py;
            v = sh - 1 - px;
            break;
        }
        uint32_t source = (sy + v) * image.width + sx + u;
        if (transform <= 1)
        {
          const uint16_t* pixels = image.pixels + source;
          if (target.pixels && image.opaque)
            memcpy(target.pixels + row * target.width + region.left, pixels, row_width * sizeof(uint16_t));
          else if (!target.pixels && image.opaque)
            _display.drawBitmap((UI_WIDTH - _width) / 2 + region.left, (UI_HEIGHT - _height) / 2 + row, pixels, row_width, 1);
          else if (!target.pixels)
            _display.drawBitmapTransp((UI_WIDTH - _width) / 2 + region.left, (UI_HEIGHT - _height) / 2 + row, pixels, row_width, 1);
          else
            for (uint32_t col = 0; col < row_width; ++col)
              if (pixels[col] != COLOR_TRANSPARENT)
                target.pixels[row * target.width + region.left + col] = pixels[col];
          continue;
        }

        for (uint32_t offset = 0; offset < row_width; offset += REGION_ROW_PIXELS)
        {
          const uint32_t length = std::min<uint32_t>(REGION_ROW_PIXELS, row_width - offset);
          if (target.pixels)
          {
            uint16_t* destination = target.pixels + row * target.width + region.left + offset;
            if (image.opaque)
            {
              for (uint32_t col = 0; col < length; ++col, source += step)
                destination[col] = image.pixels[source];
            }
            else
            {
              for (uint32_t col = 0; col < length; ++col, source += step)
              {
                const uint16_t pixel = image.pixels[source];
                if (pixel != COLOR_TRANSPARENT)
                  destination[col] = pixel;
              }
            }
            continue;
          }

          for (uint32_t col = 0; col < length; ++col, source += step)
            row_buffer[col] = image.pixels[source];
          if (image.opaque)
            _display.drawBitmap((UI_WIDTH - _width) / 2 + region.left + offset, (UI_HEIGHT - _height) / 2 + row,
                                row_buffer, length, 1);
          else
            _display.drawBitmapTransp((UI_WIDTH - _width) / 2 + region.left + offset, (UI_HEIGHT - _height) / 2 + row,
                                      row_buffer, length, 1);
        }
      }
      return true;
    }

    if (bitmap)
    {
      if (args[0].kind == Kind::NIL) [[unlikely]]
      {
        log_e("JME: Graphics.drawImage: зображення дорівнює null");
        return raiseException("java/lang/NullPointerException");
      }
      const ImageData image = _heap.image(args[0]);
      const uint32_t anchor = args[3].bits ? args[3].bits : (ANCHOR_LEFT | ANCHOR_TOP);
      const uint32_t horizontal = anchor & (ANCHOR_LEFT | ANCHOR_RIGHT | ANCHOR_HCENTER);
      const uint32_t vertical = anchor & (ANCHOR_TOP | ANCHOR_BOTTOM | ANCHOR_VCENTER);
      if (!image.pixels) [[unlikely]]
      {
        log_e("JME: Graphics.drawImage: недоступне зображення, kind=%u", static_cast<unsigned>(args[0].kind));
        return false;
      }
      if ((horizontal | vertical) != anchor || !horizontal || (horizontal & (horizontal - 1)) ||
          !vertical || (vertical & (vertical - 1))) [[unlikely]]
      {
        log_e("JME: Graphics.drawImage: некоректна прив'язка %u", anchor);
        return raiseException("java/lang/IllegalArgumentException");
      }

      _top -= count + 1;

      const uint32_t dx = horizontal == ANCHOR_LEFT ? 0 : (horizontal == ANCHOR_RIGHT ? image.width : image.width / 2);
      const uint32_t dy = vertical == ANCHOR_TOP ? 0 : (vertical == ANCHOR_BOTTOM ? image.height : image.height / 2);
      const int32_t x = args[1].bits + state->translate_x - dx;
      const int32_t y = args[2].bits + state->translate_y - dy;
      const auto region = intersect(state->clip, x, y, image.width, image.height);
      if (region.empty())
        return true;

      const int32_t width = region.right - region.left;
      if (!target.pixels && width == image.width)
      {
        const uint16_t* source = image.pixels + (region.top - y) * image.width;
        const int32_t screen_x = (UI_WIDTH - _width) / 2 + region.left;
        const int32_t screen_y = (UI_HEIGHT - _height) / 2 + region.top;
        const int32_t height = region.bottom - region.top;
        if (image.opaque)
          _display.drawBitmap(screen_x, screen_y, source, width, height);
        else
          _display.drawBitmapTransp(screen_x, screen_y, source, width, height);

        return true;
      }

      const bool reverse = target.pixels == image.pixels && y > 0;
      for (int32_t i = 0; i < region.bottom - region.top; ++i)
      {
        const int32_t row = reverse ? region.bottom - 1 - i : region.top + i;
        const uint16_t* source = image.pixels + (row - y) * image.width + (region.left - x);
        if (target.pixels)
        {
          uint16_t* dest = target.pixels + row * target.width + region.left;
          if (image.opaque)
          {
            memmove(dest, source, width * sizeof(uint16_t));
          }
          else
          {
            for (int32_t col = 0; col < width; ++col)
              if (source[col] != COLOR_TRANSPARENT)
                dest[col] = source[col];
          }
        }
        else if (image.opaque)
        {
          _display.drawBitmap((UI_WIDTH - _width) / 2 + region.left, (UI_HEIGHT - _height) / 2 + row, source, width, 1);
        }
        else
        {
          _display.drawBitmapTransp((UI_WIDTH - _width) / 2 + region.left, (UI_HEIGHT - _height) / 2 + row,
                                    source, width, 1);
        }
      }
      return true;
    }

    _top -= count + 1;

    if (count == 1)
    {
      state->rgb = args[0].bits & 0xffffff;
      state->alpha = 255;
      return true;
    }
    if (count == 2)
    {
      state->translate_x += args[0].bits;
      state->translate_y += args[1].bits;
      return true;
    }
    if (count == 3)
    {
      if ((args[0].bits | args[1].bits | args[2].bits) > 255)
        return false;

      state->rgb = (args[0].bits << 16) | (args[1].bits << 8) | args[2].bits;
      state->alpha = 255;
      return true;
    }

    const int32_t x = args[0].bits + state->translate_x;
    const int32_t y = args[1].bits + state->translate_y;
    const int32_t w = args[2].bits;
    const int32_t h = args[3].bits;
    if (op == GraphicsOp::SET_CLIP || op == GraphicsOp::CLIP_RECT)
    {
      const ClipRect bounds = state == &_screen ? (_paint_depth ? _paint_clip : ClipRect{0, 0, _width, canvasHeight(_current)}) :
                                                  ClipRect{0, 0, target.width, target.height};
      state->clip = intersect(op == GraphicsOp::SET_CLIP ? bounds : state->clip, x, y, w, h);
      return true;
    }

    const bool fill = op == GraphicsOp::FILL_RECT || op == GraphicsOp::FILL_ARC;
    if (!state->alpha || state->clip.empty() || (op != GraphicsOp::DRAW_LINE && op != GraphicsOp::FILL_TRIANGLE &&
                                (w < 0 || h < 0 || (fill && (!w || !h)))))
      return true;

    const uint16_t color = rgb565(state->rgb);
    const auto rect = [&](int32_t left, int32_t top, int32_t right, int32_t bottom)
    {
      left = std::max<int32_t>(state->clip.left, left);
      top = std::max<int32_t>(state->clip.top, top);
      right = std::min<int32_t>(state->clip.right - 1, right);
      bottom = std::min<int32_t>(state->clip.bottom - 1, bottom);
      if (left > right || top > bottom)
        return;

      if (target.pixels)
      {
        for (int32_t row = top; row <= bottom; ++row)
          fillPixels(target.pixels + row * target.width + left, right - left + 1, color);
      }
      else
      {
        _display.fillRect((UI_WIDTH - _width) / 2 + left, (UI_HEIGHT - _height) / 2 + top,
                          right - left + 1, bottom - top + 1, color);
      }
    };

    const auto outline = [&](int32_t left, int32_t top, int32_t right, int32_t bottom)
    {
      if (state->stroke_style == STROKE_SOLID)
      {
        rect(left, top, right, bottom);
        return;
      }

      if (top == bottom)
      {
        left = std::max<int32_t>(left, state->clip.left);
        right = std::min<int32_t>(right, state->clip.right - 1);
        for (int32_t col = left; col <= right; ++col)
          if (!(static_cast<uint32_t>(col) & 1))
            rect(col, top, col, top);
      }
      else
      {
        top = std::max<int32_t>(top, state->clip.top);
        bottom = std::min<int32_t>(bottom, state->clip.bottom - 1);
        for (int32_t row = top; row <= bottom; ++row)
          if (!(static_cast<uint32_t>(row) & 1))
            rect(left, row, right, row);
      }
    };

    if (op == GraphicsOp::FILL_TRIANGLE)
    {
      const int32_t xs[] = {x, static_cast<int32_t>(args[2].bits + state->translate_x),
                            static_cast<int32_t>(args[4].bits + state->translate_x)};
      const int32_t ys[] = {y, static_cast<int32_t>(args[3].bits + state->translate_y),
                            static_cast<int32_t>(args[5].bits + state->translate_y)};
      const int32_t screen_x = (UI_WIDTH - _width) / 2;
      const int32_t screen_y = (UI_HEIGHT - _height) / 2;
      bool driver_triangle = !target.pixels;
      for (uint8_t i = 0; i < 3 && driver_triangle; ++i)
      {
        if (xs[i] < state->clip.left || xs[i] >= state->clip.right ||
            ys[i] < state->clip.top || ys[i] >= state->clip.bottom ||
            screen_x + xs[i] < 0 || screen_x + xs[i] >= UI_WIDTH || screen_x + xs[i] > 16383 ||
            screen_y + ys[i] < 0 || screen_y + ys[i] >= UI_HEIGHT || screen_y + ys[i] > 16383)
          driver_triangle = false;
      }
      if (driver_triangle)
      {
        _display.fillTriangle(screen_x + xs[0], screen_y + ys[0], screen_x + xs[1], screen_y + ys[1],
                              screen_x + xs[2], screen_y + ys[2], color);
        return true;
      }

      const int32_t first = std::max<int32_t>(state->clip.top, std::min({ys[0], ys[1], ys[2]}));
      const int32_t last = std::min<int32_t>(state->clip.bottom - 1, std::max({ys[0], ys[1], ys[2]}));

      bool small_coordinates = true;
      for (uint8_t i = 0; i < 3; ++i)
        if (xs[i] < INT16_MIN || xs[i] > INT16_MAX || ys[i] < INT16_MIN || ys[i] > INT16_MAX)
          small_coordinates = false;

      if (small_coordinates && first <= last)
      {
        struct Edge
        {
          int32_t first;
          int32_t last;
          int32_t x;
          int32_t horizontal_end;
          int32_t step;
          uint32_t denominator;
          uint32_t whole;
          uint32_t remainder;
          uint32_t error;
        };
        Edge edges[3]{};
        for (uint8_t i = 0; i < 3; ++i)
        {
          uint8_t a = i;
          uint8_t b = (i + 1) % 3;
          if (ys[a] > ys[b])
            std::swap(a, b);

          Edge& edge = edges[i];
          edge.first = std::max(first, ys[a]);
          edge.last = ys[b];
          edge.x = xs[a];
          edge.horizontal_end = xs[b];
          edge.denominator = ys[b] - ys[a];
          if (!edge.denominator || edge.first > edge.last)
            continue;

          edge.step = xs[b] >= xs[a] ? 1 : -1;
          const uint32_t dx = xs[b] >= xs[a] ? xs[b] - xs[a] : xs[a] - xs[b];
          const uint32_t offset = edge.first - ys[a];
          const uint32_t product = dx * offset;
          edge.x += edge.step * static_cast<int32_t>(product / edge.denominator);
          edge.error = product % edge.denominator;
          edge.whole = dx / edge.denominator;
          edge.remainder = dx % edge.denominator;
        }

        for (int32_t row = first; row <= last; ++row)
        {
          int32_t left = INT32_MAX;
          int32_t right = INT32_MIN;
          for (Edge& edge : edges)
          {
            if (row < edge.first || row > edge.last)
              continue;

            left = std::min(left, edge.denominator ? edge.x : std::min(edge.x, edge.horizontal_end));
            right = std::max(right, edge.denominator ? edge.x : std::max(edge.x, edge.horizontal_end));
            if (edge.denominator && row < edge.last)
            {
              edge.x += edge.step * static_cast<int32_t>(edge.whole);
              edge.error += edge.remainder;
              if (edge.error >= edge.denominator)
              {
                edge.error -= edge.denominator;
                edge.x += edge.step;
              }
            }
          }
          if (left <= right)
            rect(left, row, right, row);
        }
        return true;
      }

      for (int32_t row = first; row <= last; ++row)
      {
        int32_t left = INT32_MAX;
        int32_t right = INT32_MIN;
        for (uint8_t edge = 0; edge < 3; ++edge)
        {
          uint8_t a = edge;
          uint8_t b = (edge + 1) % 3;
          if (ys[a] > ys[b])
            std::swap(a, b);
          if (row < ys[a] || row > ys[b])
            continue;

          if (ys[a] == ys[b])
          {
            left = std::min(left, std::min(xs[a], xs[b]));
            right = std::max(right, std::max(xs[a], xs[b]));
            continue;
          }

          const uint32_t dy = static_cast<uint32_t>(ys[b]) - static_cast<uint32_t>(ys[a]);
          const uint32_t offset_y = static_cast<uint32_t>(row) - static_cast<uint32_t>(ys[a]);
          const bool increasing = xs[b] >= xs[a];
          const uint32_t dx = increasing ? static_cast<uint32_t>(xs[b]) - static_cast<uint32_t>(xs[a]) :
                                           static_cast<uint32_t>(xs[a]) - static_cast<uint32_t>(xs[b]);
          const uint32_t offset_x = dx <= UINT16_MAX && offset_y <= UINT16_MAX ? dx * offset_y / dy :
              static_cast<uint64_t>(dx) * offset_y / dy;
          const int32_t intersection = static_cast<int32_t>(increasing ? static_cast<uint32_t>(xs[a]) + offset_x :
                                                                         static_cast<uint32_t>(xs[a]) - offset_x);
          left = std::min(left, intersection);
          right = std::max(right, intersection);
        }
        if (left <= right)
          rect(left, row, right, row);
      }
      return true;
    }

    if (op == GraphicsOp::DRAW_ARC || op == GraphicsOp::FILL_ARC)
    {
      int32_t start = static_cast<int32_t>(args[4].bits) % 360;
      int32_t extent = static_cast<int32_t>(args[5].bits);
      if (!extent)
        return true;

      extent = std::max<int32_t>(-360, std::min<int32_t>(extent, 360));
      if (extent < 0)
      {
        start += extent;
        extent = -extent;
      }
      start = (start % 360 + 360) % 360;
      const int32_t screen_x = (UI_WIDTH - _width) / 2;
      const int32_t screen_y = (UI_HEIGHT - _height) / 2;
      const bool fits_screen = !target.pixels && w > 0 && h > 0 &&
          x >= state->clip.left && x + w < state->clip.right &&
          y >= state->clip.top && y + h < state->clip.bottom &&
          screen_x + x >= 0 && screen_x + x + w < UI_WIDTH &&
          screen_y + y >= 0 && screen_y + y + h < UI_HEIGHT;
      if (fits_screen && (op == GraphicsOp::FILL_ARC || state->stroke_style == STROKE_SOLID))
      {
        const int16_t dcx = static_cast<int16_t>(screen_x + x + w / 2);
        const int16_t dcy = static_cast<int16_t>(screen_y + y + h / 2);
        const int16_t drx = static_cast<int16_t>(w / 2);
        const int16_t dry = static_cast<int16_t>(h / 2);
        if (extent == 360)
        {
          if (op == GraphicsOp::FILL_ARC)
          {
            if (w == h)
              _display.fillCircle(dcx, dcy, drx, color);
            else
              _display.fillEllipse(dcx, dcy, drx, dry, color);
          }
          else
          {
            if (w == h)
              _display.drawCircle(dcx, dcy, drx, color);
            else
              _display.drawEllipse(dcx, dcy, drx, dry, color);
          }
          return true;
        }
        if (w == h && drx > 0)
        {
          const float gfx_start = fmodf(720.0f - static_cast<float>(start + extent), 360.0f);
          const float gfx_end = fmodf(360.0f - static_cast<float>(start), 360.0f);
          if (op == GraphicsOp::FILL_ARC)
            _display.fillArc(dcx, dcy, drx, 0, gfx_start, gfx_end, color);
          else
            _display.drawArc(dcx, dcy, drx, drx, gfx_start, gfx_end, color);
          return true;
        }
      }

      const float rx = static_cast<float>(w) * 0.5f;
      const float ry = static_cast<float>(h) * 0.5f;
      const float cx = static_cast<float>(x) + rx;
      const float cy = static_cast<float>(y) + ry;
      if (op == GraphicsOp::FILL_ARC && extent == 360)
      {
        const ClipRect region = intersect(state->clip, x, y, w, h);
        for (int32_t row = region.top; row < region.bottom; ++row)
        {
          const float ny = (cy - (static_cast<float>(row) + 0.5f)) / ry;
          const auto inside = [&](int32_t col)
          {
            const float nx = (static_cast<float>(col) + 0.5f - cx) / rx;
            return nx * nx + ny * ny <= 1.0f;
          };
          int32_t left = region.left;
          int32_t right = region.right - 1;
          while (left <= right && !inside(left))
            ++left;
          while (right > left && !inside(right))
            --right;
          if (left <= right)
            rect(left, row, right, row);
        }
        return true;
      }
      const float start_angle = start * RADIANS_PER_DEGREE;
      const float end_angle = ((start + extent) % 360) * RADIANS_PER_DEGREE;
      const float start_x = cosf(start_angle);
      const float start_y = sinf(start_angle);
      const float end_x = cosf(end_angle);
      const float end_y = sinf(end_angle);
      if (op == GraphicsOp::FILL_ARC)
      {
        const ClipRect region = intersect(state->clip, x, y, w, h);
        for (int32_t row = region.top; row < region.bottom; ++row)
        {
          const float ny = (cy - (static_cast<float>(row) + 0.5f)) / ry;
          const auto inside_ellipse = [&](int32_t col)
          {
            const float nx = (static_cast<float>(col) + 0.5f - cx) / rx;
            return nx * nx + ny * ny <= 1.0f;
          };
          int32_t left = region.left;
          int32_t right = region.right - 1;
          while (left <= right && !inside_ellipse(left))
            ++left;
          while (right > left && !inside_ellipse(right))
            --right;

          int32_t first = -1;
          for (int32_t col = left; col <= right; ++col)
          {
            const float nx = (static_cast<float>(col) + 0.5f - cx) / rx;
            const bool after_start = start_x * ny - start_y * nx >= -0.000001f;
            const bool before_end = nx * end_y - ny * end_x >= -0.000001f;
            const bool inside = extent <= 180 ? after_start && before_end : after_start || before_end;
            if (inside && first < 0)
              first = col;
            else if (!inside && first >= 0)
            {
              rect(first, row, col - 1, row);
              first = -1;
            }
          }
          if (first >= 0)
            rect(first, row, right, row);
        }
        return true;
      }
      const auto pixel = [&](float px, float py, float nx, float ny)
      {
        if (extent < 360)
        {
          const bool after_start = start_x * ny - start_y * nx >= -0.000001f;
          const bool before_end = nx * end_y - ny * end_x >= -0.000001f;
          if (extent <= 180 ? !(after_start && before_end) : !(after_start || before_end))
            return;
        }
        if (px < state->clip.left - 0.5f || px >= state->clip.right - 0.5f ||
            py < state->clip.top - 0.5f || py >= state->clip.bottom - 0.5f)
          return;

        const int32_t col = static_cast<int32_t>(floorf(px + 0.5f));
        const int32_t row = static_cast<int32_t>(floorf(py + 0.5f));
        const int32_t phase = fabsf(nx) * ry > fabsf(ny) * rx ? row : col;
        if (state->stroke_style == STROKE_DOTTED && (static_cast<uint32_t>(phase) & 1))
          return;

        rect(col, row, col, row);
      };

      if (!w && !h)
      {
        rect(x, y, x, y);
        return true;
      }
      pixel(cx + rx * start_x, cy - ry * start_y, start_x, start_y);
      pixel(cx + rx * end_x, cy - ry * end_y, end_x, end_y);

      if (h)
      {
        const int32_t row_start = std::max<int32_t>(state->clip.top, y);
        const int32_t row_end = std::min<int32_t>(state->clip.bottom - 1, y + h);
        for (int32_t row = row_start; row <= row_end; ++row)
        {
          const float ny = (cy - row) / ry;
          if (ny < -1.0f || ny > 1.0f)
            continue;

          const float nx = sqrtf(std::max(0.0f, 1.0f - ny * ny));
          pixel(cx + rx * nx, row, nx, ny);
          pixel(cx - rx * nx, row, -nx, ny);
        }
      }
      if (w)
      {
        const int32_t col_start = std::max<int32_t>(state->clip.left, x);
        const int32_t col_end = std::min<int32_t>(state->clip.right - 1, x + w);
        for (int32_t col = col_start; col <= col_end; ++col)
        {
          const float nx = (col - cx) / rx;
          if (nx < -1.0f || nx > 1.0f)
            continue;

          const float ny = sqrtf(std::max(0.0f, 1.0f - nx * nx));
          pixel(col, cy - ry * ny, nx, ny);
          pixel(col, cy + ry * ny, nx, -ny);
        }
      }
      return true;
    }

    if (op == GraphicsOp::DRAW_LINE)
    {
      const int32_t x2 = args[2].bits + state->translate_x;
      const int32_t y2 = args[3].bits + state->translate_y;
      if (x == x2 || y == y2)
      {
        outline(std::min(x, x2), std::min(y, y2), std::max(x, x2), std::max(y, y2));
        return true;
      }

      const auto distance = [](int32_t a, int32_t b)
      {
        return static_cast<uint32_t>(std::max(a, b)) - static_cast<uint32_t>(std::min(a, b));
      };
      const uint32_t dx = distance(x, x2);
      const uint32_t dy = distance(y, y2);
      const int32_t screen_x = (UI_WIDTH - _width) / 2;
      const int32_t screen_y = (UI_HEIGHT - _height) / 2;
      if (!target.pixels && state->stroke_style == STROKE_SOLID &&
          std::min(x, x2) >= state->clip.left && std::max(x, x2) < state->clip.right &&
          std::min(y, y2) >= state->clip.top && std::max(y, y2) < state->clip.bottom &&
          screen_x + std::min(x, x2) >= 0 && screen_x + std::max(x, x2) < UI_WIDTH &&
          screen_y + std::min(y, y2) >= 0 && screen_y + std::max(y, y2) < UI_HEIGHT &&
          screen_x + std::max(x, x2) <= INT16_MAX && screen_y + std::max(y, y2) <= INT16_MAX)
      {
        _display.drawLine(screen_x + x, screen_y + y, screen_x + x2, screen_y + y2, color);
        return true;
      }

      const bool steep = dx < dy;
      int32_t a = steep ? y : x;
      int32_t b = steep ? x : y;
      int32_t end_a = steep ? y2 : x2;
      int32_t end_b = steep ? x2 : y2;
      if (a > end_a)
      {
        std::swap(a, end_a);
        std::swap(b, end_b);
      }

      const int32_t first = std::max<int32_t>(a, steep ? state->clip.top : state->clip.left);
      const int32_t last = std::min<int32_t>(end_a, (steep ? state->clip.bottom : state->clip.right) - 1);
      if (first > last)
        return true;

      // Пропускаємо невидимі кроки одразу. Добуток двох різниць Java int може займати 64 біти.
      const uint32_t major = distance(a, end_a);
      const uint32_t minor = distance(b, end_b);
      const int32_t step = b < end_b ? 1 : -1;
      uint32_t error = major / 2;
      if (first != a)
      {
        const uint64_t skipped = static_cast<uint64_t>(distance(first, a)) * minor + error;
        const uint32_t offset = skipped / major;
        b = step > 0 ? b + offset : b - offset;
        error = skipped % major;
      }

      int32_t run_start = first;
      int32_t run_b = b;
      for (int32_t i = first; i <= last; ++i)
      {
        const int32_t px = steep ? b : i;
        const int32_t py = steep ? i : b;
        if (state->stroke_style != STROKE_SOLID && !(static_cast<uint32_t>(i) & 1))
          rect(px, py, px, py);
        if (i == last)
          break;

        if (error >= major - minor)
        {
          error -= major - minor;
          b += step;
        }
        else
        {
          error += minor;
        }
        if (state->stroke_style == STROKE_SOLID && b != run_b)
        {
          if (steep)
            rect(run_b, run_start, run_b, i);
          else
            rect(run_start, run_b, i, run_b);
          run_start = i + 1;
          run_b = b;
        }
      }
      if (state->stroke_style == STROKE_SOLID)
      {
        if (steep)
          rect(run_b, run_start, run_b, last);
        else
          rect(run_start, run_b, last, run_b);
      }
      return true;
    }

    const int32_t right = lastPixel(x, w - fill);
    const int32_t bottom = lastPixel(y, h - fill);
    if (fill)
    {
      rect(x, y, right, bottom);
    }
    else
    {
      const int32_t screen_x = (UI_WIDTH - _width) / 2;
      const int32_t screen_y = (UI_HEIGHT - _height) / 2;
      if (!target.pixels && state->stroke_style == STROKE_SOLID &&
          x >= state->clip.left && right < state->clip.right &&
          y >= state->clip.top && bottom < state->clip.bottom &&
          screen_x + x >= 0 && screen_x + right < UI_WIDTH &&
          screen_y + y >= 0 && screen_y + bottom < UI_HEIGHT)
      {
        _display.drawRect(screen_x + x, screen_y + y, right - x + 1, bottom - y + 1, color);
      }
      else
      {
        outline(x, y, right, y);
        outline(x, bottom, right, bottom);
        outline(x, y, x, bottom);
        outline(right, y, right, bottom);
      }
    }
    return true;
  }
}  // namespace pixeler::jme

#endif  // JME_ENABLED
