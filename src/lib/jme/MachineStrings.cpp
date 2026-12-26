#include "config/config.hpp"

#if JME_ENABLED

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "Machine.h"
#include "defines.h"

namespace pixeler::jme
{
  static constexpr char16_t WINDOWS_1251_HIGH[]{
      0x0402, 0x0403, 0x201a, 0x0453, 0x201e, 0x2026, 0x2020, 0x2021,
      0x20ac, 0x2030, 0x0409, 0x2039, 0x040a, 0x040c, 0x040b, 0x040f,
      0x0452, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014,
      0xfffd, 0x2122, 0x0459, 0x203a, 0x045a, 0x045c, 0x045b, 0x045f,
      0x00a0, 0x040e, 0x045e, 0x0408, 0x00a4, 0x0490, 0x00a6, 0x00a7,
      0x0401, 0x00a9, 0x0404, 0x00ab, 0x00ac, 0x00ad, 0x00ae, 0x0407,
      0x00b0, 0x00b1, 0x0406, 0x0456, 0x0491, 0x00b5, 0x00b6, 0x00b7,
      0x0451, 0x2116, 0x0454, 0x00bb, 0x0458, 0x0405, 0x0455, 0x0457};

  static char16_t upperChar(char16_t ch)
  {
    if ((ch >= u'a' && ch <= u'z') || (ch >= u'а' && ch <= u'я'))
      return ch - 32;
    if (ch >= 0x450 && ch <= 0x45f)
      return ch - 80;
    return ch == u'ґ' ? u'Ґ' : ch;
  }

  static char16_t lowerChar(char16_t ch)
  {
    if ((ch >= u'A' && ch <= u'Z') || (ch >= u'А' && ch <= u'Я'))
      return ch + 32;
    if (ch >= 0x400 && ch <= 0x40f)
      return ch + 80;
    return ch == u'Ґ' ? u'ґ' : ch;
  }

  /**
   * @brief Читає один символ UTF-8, замінюючи некоректну послідовність.
   *
   * @param bytes Байти вхідного рядка.
   * @param length Кількість байтів.
   * @param[in,out] position Поточна позиція, яка переходить до наступного символа.
   * @return Кодова точка Unicode або символ заміни.
   */
  static uint32_t readUtf8(const uint8_t* bytes, uint32_t length, uint32_t& position)
  {
    const uint8_t first = bytes[position++];
    if (first < 0x80)
      return first;
    const uint8_t extra = first >= 0xc2 && first <= 0xdf ? 1 : first >= 0xe0 && first <= 0xef ? 2 :
                          first >= 0xf0 && first <= 0xf4 ? 3 : 0;
    if (!extra)
      return 0xfffd;

    uint32_t value = first & (0x3fu >> extra);
    for (uint8_t i = 0; i < extra; ++i)
    {
      if (position == length)
        return 0xfffd;
      const uint8_t next = bytes[position];
      if ((next & 0xc0) != 0x80 || (!i && ((first == 0xe0 && next < 0xa0) ||
          (first == 0xed && next >= 0xa0) || (first == 0xf0 && next < 0x90) || (first == 0xf4 && next >= 0x90))))
        return 0xfffd;
      ++position;
      value = (value << 6) | (next & 0x3f);
    }
    return value;
  }

  Machine::TextEncoding Machine::textEncoding(std::u16string_view name)
  {
    const auto matches = [&](std::u16string_view expected)
    {
      if (name.size() != expected.size())
        return false;
      for (size_t i = 0; i < name.size(); ++i)
      {
        char16_t ch = name[i];
        if (ch >= u'a' && ch <= u'z')
          ch -= u'a' - u'A';
        if (ch != expected[i])
          return false;
      }
      return true;
    };
    if (matches(u"UTF-8") || matches(u"UTF8"))
      return TextEncoding::UTF8;
    if (matches(u"ISO-8859-1"))
      return TextEncoding::LATIN1;
    if (matches(u"US-ASCII"))
      return TextEncoding::ASCII;
    if (matches(u"WINDOWS-1251") || matches(u"CP1251"))
      return TextEncoding::WINDOWS_1251;
    return TextEncoding::UNSUPPORTED;
  }

  Slot Machine::decode(std::string_view text, bool modified)
  {
    Slot ref = _heap.decodeString(text, modified);
    if (ref.kind == Kind::EMPTY)
    {
      collect();
      ref = _heap.decodeString(text, modified);
    }
    return ref;
  }

  bool Machine::stringOp(MemberRef method, const Slot* args, Slot& result)
  {
    const auto [owner, name, signature] = method;
    uint32_t length = 0;
    if (owner == "java/lang/StringBuffer")
    {
      Slot* fields = _heap.field(args[0], 0);
      if (!fields)
        return false;

      Slot& buffer = fields[0];
      if (name == "<init>")
      {
        if (buffer.kind != Kind::EMPTY || (signature != "()V" && signature != "(I)V" && signature != "(Ljava/lang/String;)V"))
          return false;

        const auto initial = signature == "(Ljava/lang/String;)V" ? _heap.stringValue(args[1]) : std::u16string_view{};
        if (signature == "(Ljava/lang/String;)V" && args[1].kind != Kind::STRING)
          return false;

        const uint32_t capacity = signature == "(I)V" ? args[1].bits : initial.size() + 16;
        if (capacity > INT32_MAX)
          return false;
        buffer = allocate(capacity, 5);
        fields[1] = {static_cast<uint32_t>(initial.size()), Kind::INT};
        if (buffer.kind == Kind::ARRAY && !initial.empty())
          std::copy(initial.begin(), initial.end(), _heap.chars(buffer, length));
        return buffer.kind == Kind::ARRAY;
      }

      uint32_t& size = fields[1].bits;
      char16_t* data = _heap.chars(buffer, length);
      if (!data || size > length)
        return false;

      if (name == "length" && signature == "()I")
      {
        result = {size, Kind::INT};
        return true;
      }
      if (name == "setLength" && signature == "(I)V")
      {
        const uint32_t next_size = args[1].bits;
        if (next_size > INT32_MAX) [[unlikely]]
          return false;

        if (next_size > length)
        {
          const uint32_t grown = length <= (INT32_MAX - 2u) / 2u ? length * 2u + 2u : INT32_MAX;
          const Slot next = allocate(std::max(next_size, grown), 5);
          if (next.kind != Kind::ARRAY) [[unlikely]]
            return false;

          char16_t* target = _heap.chars(next, length);
          std::copy_n(data, size, target);
          buffer = next;
          data = target;
        }
        if (next_size > size)
          std::fill(data + size, data + next_size, char16_t{0});
        size = next_size;
        return true;
      }
      if (name == "charAt" && signature == "(I)C")
      {
        if (args[1].bits >= size) [[unlikely]]
          return false;

        result = {data[args[1].bits], Kind::INT};
        return true;
      }
      if (name == "getChars" && signature == "(II[CI)V")
      {
        uint32_t capacity = 0;
        char16_t* target = _heap.chars(args[3], capacity);
        const uint32_t start = args[1].bits;
        const uint32_t end = args[2].bits;
        const uint32_t offset = args[4].bits;
        if (!target || start > end || end > size || offset > capacity || end - start > capacity - offset) [[unlikely]]
          return false;

        std::memmove(target + offset, data + start, (end - start) * sizeof(char16_t));
        return true;
      }
      if (name == "toString" && signature == "()Ljava/lang/String;")
      {
        result = allocate(size);
        if (result.kind == Kind::EMPTY)
          return false;

        std::copy_n(data, size, _heap.chars(result, length));
        return true;
      }

      result = args[0];
      if (name == "deleteCharAt" && signature == "(I)Ljava/lang/StringBuffer;")
      {
        const uint32_t index = args[1].bits;
        if (index >= size) [[unlikely]]
          return false;

        std::move(data + index + 1, data + size, data + index);
        --size;
        return true;
      }
      if (name == "delete" && signature == "(II)Ljava/lang/StringBuffer;")
      {
        const uint32_t start = args[1].bits;
        const uint32_t end = std::min(size, args[2].bits);
        if (start > end || args[2].bits > INT32_MAX)
          return false;

        if (start != end)
          std::move(data + end, data + size, data + start);

        size -= end - start;
        return true;
      }
      const bool is_insert = name == "insert";
      if (name != "append" && !is_insert)
        return false;

      if (is_insert && (signature.size() < 3 || signature[1] != 'I' || args[1].bits > size)) [[unlikely]]
        return false;

      const uint32_t insert_pos = is_insert ? args[1].bits : size;
      const Slot* val = args + (is_insert ? 2 : 1);
      const std::string_view val_sig = is_insert ? signature.substr(2) : signature.substr(1);

      std::u16string_view suffix;
      char16_t digits[21];
      if (val_sig == "Ljava/lang/String;)Ljava/lang/StringBuffer;")
      {
        suffix = val[0].kind == Kind::NIL ? u"null" : _heap.stringValue(val[0]);
      }
      else if (val_sig == "C)Ljava/lang/StringBuffer;")
      {
        digits[0] = val[0].bits;
        suffix = {digits, 1};
      }
      else if (val_sig == "Z)Ljava/lang/StringBuffer;")
      {
        suffix = val[0].bits ? u"true" : u"false";
      }
      else if (val_sig == "I)Ljava/lang/StringBuffer;" || val_sig == "J)Ljava/lang/StringBuffer;")
      {
        char decimal[21];
        const int count = val_sig[0] == 'I' ?
            snprintf(decimal, sizeof(decimal), "%d", static_cast<int>(val[0].bits)) :
            snprintf(decimal, sizeof(decimal), "%lld", static_cast<long long>((static_cast<uint64_t>(val[0].bits) << 32) | val[1].bits));
        if (count <= 0 || count >= static_cast<int>(sizeof(decimal))) [[unlikely]]
          return false;

        std::copy_n(decimal, count, digits);
        suffix = {digits, static_cast<size_t>(count)};
      }
      else if (val_sig == "[C)Ljava/lang/StringBuffer;" || val_sig == "[CII)Ljava/lang/StringBuffer;")
      {
        uint32_t array_length = 0;
        const char16_t* chars = _heap.chars(val[0], array_length);
        if (!chars) [[unlikely]]
          return false;

        const bool range = val_sig == "[CII)Ljava/lang/StringBuffer;";
        const uint32_t offset = range ? val[1].bits : 0;
        const uint32_t count = range ? val[2].bits : array_length;
        if (offset > array_length || count > array_length - offset) [[unlikely]]
          return false;

        suffix = {chars + offset, count};
      }
      else
      {
        return false;
      }

      const uint32_t needed = size + suffix.size();
      if (needed > length)
      {
        const Slot next = allocate(std::max(needed, length * 2 + 2), 5);
        if (next.kind == Kind::EMPTY)
          return false;

        char16_t* target = _heap.chars(next, length);
        std::copy_n(data, size, target);
        buffer = next;
        data = target;
      }
      if (insert_pos < size && !suffix.empty())
        std::memmove(data + insert_pos + suffix.size(), data + insert_pos, (size - insert_pos) * sizeof(char16_t));
      std::copy(suffix.begin(), suffix.end(), data + insert_pos);
      size = needed;
      return true;
    }

    if (owner == "java/lang/String" && name == "valueOf")
    {
      if (signature == "(Z)Ljava/lang/String;")
      {
        result = decode(args[0].bits ? "true" : "false");
        return result.kind == Kind::STRING;
      }
      if (signature == "(C)Ljava/lang/String;")
      {
        result = allocate(1);
        if (result.kind != Kind::STRING)
          return false;

        *_heap.chars(result, length) = args[0].bits;
        return true;
      }
      if (signature == "(I)Ljava/lang/String;" || signature == "(J)Ljava/lang/String;")
      {
        char decimal[24];
        const int count = signature == "(I)Ljava/lang/String;" ? snprintf(decimal, sizeof(decimal), "%d", static_cast<int>(args[0].bits)) : snprintf(decimal, sizeof(decimal), "%lld", static_cast<long long>((static_cast<uint64_t>(args[0].bits) << 32) | args[1].bits));
        if (count <= 0 || count >= static_cast<int>(sizeof(decimal)))
          return false;

        result = decode({decimal, static_cast<size_t>(count)});
        return result.kind == Kind::STRING;
      }
      if (signature == "([C)Ljava/lang/String;" || signature == "([CII)Ljava/lang/String;")
      {
        const char16_t* chars = _heap.chars(args[0], length);
        const uint32_t offset = signature == "([C)Ljava/lang/String;" ? 0 : args[1].bits;
        const uint32_t count = signature == "([C)Ljava/lang/String;" ? length : args[2].bits;
        if (!chars || offset > length || count > length - offset)
          return false;

        result = allocate(count);
        if (result.kind != Kind::STRING)
          return false;

        std::copy_n(chars + offset, count, _heap.chars(result, length));
        return true;
      }
      return false;
    }

    if (args[0].kind != Kind::STRING)
      return false;

    auto text = _heap.stringValue(args[0]);
    if (owner == "java/lang/Integer")
    {
      const bool negative = !text.empty() && text.front() == '-';
      if (negative || (!text.empty() && text.front() == '+'))
        text.remove_prefix(1);
      if (text.empty())
        return false;

      uint32_t number = 0;
      const uint32_t limit = negative ? 0x80000000u : INT32_MAX;
      for (const char16_t ch : text)
      {
        const uint32_t digit = ch - '0';
        if (digit > 9 || number > (limit - digit) / 10)
          return false;

        number = number * 10 + digit;
      }
      result = {negative ? 0u - number : number, Kind::INT};
      return true;
    }

    if (name == "<init>" && signature == "()V")
      return _heap.initString(args[0], allocate(0));

    if (name == "<init>" && signature == "(Ljava/lang/StringBuffer;)V")
    {
      Slot value{};
      return stringOp({"java/lang/StringBuffer", "toString", "()Ljava/lang/String;"}, args + 1, value) &&
          _heap.initString(args[0], value);
    }

    if (name == "concat" && signature == "(Ljava/lang/String;)Ljava/lang/String;")
    {
      if (args[1].kind != Kind::STRING) [[unlikely]]
        return false;

      const auto suffix = _heap.stringValue(args[1]);
      if (suffix.empty())
      {
        result = args[0];
        return true;
      }
      if (text.size() > INT32_MAX || suffix.size() > static_cast<size_t>(INT32_MAX) - text.size()) [[unlikely]]
        return false;

      result = allocate(text.size() + suffix.size());
      char16_t* chars = _heap.chars(result, length);
      if (!chars) [[unlikely]]
        return false;

      std::copy(text.begin(), text.end(), chars);
      std::copy(suffix.begin(), suffix.end(), chars + text.size());
      return true;
    }

    if (name == "getChars" && signature == "(II[CI)V")
    {
      uint32_t capacity = 0;
      char16_t* target = _heap.chars(args[3], capacity);
      const uint32_t start = args[1].bits;
      const uint32_t end = args[2].bits;
      const uint32_t offset = args[4].bits;
      if (!target || start > end || end > text.size() || offset > capacity || end - start > capacity - offset) [[unlikely]]
        return false;

      std::copy(text.begin() + start, text.begin() + end, target + offset);
      return true;
    }

    if (name == "<init>" && (signature == "([C)V" || signature == "([CII)V"))
    {
      Slot value{};
      const auto descriptor = signature == "([C)V" ? "([C)Ljava/lang/String;" : "([CII)Ljava/lang/String;";
      return stringOp({"java/lang/String", "valueOf", descriptor}, args + 1, value) && _heap.initString(args[0], value);
    }

    if (name == "getBytes" && (signature == "()[B" || signature == "(Ljava/lang/String;)[B"))
    {
      const auto encoding = signature == "()[B" ? (_windows_1251 ? TextEncoding::WINDOWS_1251 : TextEncoding::UTF8) :
          textEncoding(_heap.stringValue(args[1]));
      const bool ascii = encoding == TextEncoding::ASCII;
      const bool latin = encoding == TextEncoding::LATIN1;
      const bool windows = encoding == TextEncoding::WINDOWS_1251;
      if (encoding == TextEncoding::UNSUPPORTED) [[unlikely]]
        return false;
      uint32_t bytes = 0;
      for (size_t i = 0; i < text.size(); ++i)
      {
        const uint32_t ch = text[i];
        if (ch >= 0xd800 && ch <= 0xdbff && i + 1 < text.size() && text[i + 1] >= 0xdc00 && text[i + 1] <= 0xdfff)
        {
          ++i;
          bytes += ascii || latin || windows ? 1 : 4;
        }
        else
          bytes += ascii || latin || windows || ch < 0x80 || (ch >= 0xd800 && ch <= 0xdfff) ? 1 : ch < 0x800 ? 2 :
                                                                                                    3;
      }
      result = allocate(bytes, 8);
      uint32_t capacity = 0;
      uint8_t* out = _heap.bytes(result, capacity);
      if (!out)
        return false;

      for (size_t i = 0; i < text.size(); ++i)
      {
        uint32_t ch = text[i];
        if (ch >= 0xd800 && ch <= 0xdbff && i + 1 < text.size() && text[i + 1] >= 0xdc00 && text[i + 1] <= 0xdfff)
          ch = 0x10000 + ((ch - 0xd800) << 10) + (text[++i] - 0xdc00);
        else if (ch >= 0xd800 && ch <= 0xdfff)
          ch = '?';
        if (windows)
        {
          uint8_t byte = '?';
          if (ch < 0x80)
            byte = ch;
          else if (ch >= 0x0410 && ch <= 0x044f)
            byte = ch - 0x0410 + 0xc0;
          else if (ch != 0xfffd)
            for (uint8_t j = 0; j < 64; ++j)
              if (WINDOWS_1251_HIGH[j] == ch)
              {
                byte = 0x80 + j;
                break;
              }
          *out++ = byte;
        }
        else if (ascii || latin)
          *out++ = ch <= (ascii ? 0x7fu : 0xffu) ? ch : '?';
        else if (ch < 0x80)
          *out++ = ch;
        else if (ch < 0x800)
        {
          *out++ = 0xc0 | (ch >> 6);
          *out++ = 0x80 | (ch & 0x3f);
        }
        else if (ch < 0x10000)
        {
          *out++ = 0xe0 | (ch >> 12);
          *out++ = 0x80 | ((ch >> 6) & 0x3f);
          *out++ = 0x80 | (ch & 0x3f);
        }
        else
        {
          *out++ = 0xf0 | (ch >> 18);
          *out++ = 0x80 | ((ch >> 12) & 0x3f);
          *out++ = 0x80 | ((ch >> 6) & 0x3f);
          *out++ = 0x80 | (ch & 0x3f);
        }
      }
      return true;
    }

    if (name == "<init>" && (signature == "([B)V" || signature == "([BII)V" || signature == "([BLjava/lang/String;)V" || signature == "([BIILjava/lang/String;)V"))
    {
      const bool range = signature == "([BII)V" || signature == "([BIILjava/lang/String;)V";
      const bool named = signature == "([BLjava/lang/String;)V" || signature == "([BIILjava/lang/String;)V";
      const uint8_t* bytes = _heap.bytes(args[1], length);
      const uint32_t offset = range ? args[2].bits : 0;
      const uint32_t count = range ? args[3].bits : length;
      if (!bytes || offset > length || count > length - offset)
        return false;

      const auto encoding = named ? textEncoding(_heap.stringValue(args[range ? 4 : 2])) :
          (_windows_1251 ? TextEncoding::WINDOWS_1251 : TextEncoding::UTF8);
      if (encoding == TextEncoding::UNSUPPORTED) [[unlikely]]
        return false;
      if (encoding == TextEncoding::UTF8)
      {
        uint32_t chars = 0;
        for (uint32_t pos = 0; pos < count;)
        {
          const uint32_t first = pos;
          const uint32_t ch = readUtf8(bytes + offset, count, pos);
          if (ch == 0xfffd && !_encoding_warning &&
              !(pos - first == 3 && bytes[offset + first] == 0xef && bytes[offset + first + 1] == 0xbf &&
                bytes[offset + first + 2] == 0xbd)) [[unlikely]]
          {
            log_e("JME: некоректний UTF-8 у String, байт %u; використано символ заміни", offset + first);
            _encoding_warning = true;
          }
          chars += ch >= 0x10000 ? 2 : 1;
        }
        const Slot decoded = allocate(chars);
        uint32_t capacity = 0;
        char16_t* out = _heap.chars(decoded, capacity);
        if (!out) [[unlikely]]
          return false;
        for (uint32_t pos = 0; pos < count;)
        {
          uint32_t ch = readUtf8(bytes + offset, count, pos);
          if (ch >= 0x10000)
          {
            ch -= 0x10000;
            *out++ = 0xd800 | (ch >> 10);
            ch = 0xdc00 | (ch & 0x3ff);
          }
          *out++ = ch;
        }
        return _heap.initString(args[0], decoded);
      }

      const Slot decoded = allocate(count);
      uint32_t capacity = 0;
      char16_t* out = _heap.chars(decoded, capacity);
      if (!out) [[unlikely]]
        return false;
      for (uint32_t i = 0; i < count; ++i)
      {
        const uint8_t byte = bytes[offset + i];
        out[i] = encoding == TextEncoding::ASCII && byte > 127 ? 0xfffd :
            encoding == TextEncoding::WINDOWS_1251 && byte >= 0xc0 ? 0x0410 + byte - 0xc0 :
            encoding == TextEncoding::WINDOWS_1251 && byte >= 0x80 ? WINDOWS_1251_HIGH[byte - 0x80] : byte;
        if (out[i] == 0xfffd && !_encoding_warning) [[unlikely]]
        {
          log_e("JME: некоректний байт у %s у String, позиція %u; використано символ заміни",
                encoding == TextEncoding::ASCII ? "US-ASCII" : "Windows-1251", offset + i);
          _encoding_warning = true;
        }
      }

      return _heap.initString(args[0], decoded);
    }

    if (name == "indexOf" && (signature == "(I)I" || signature == "(II)I" || signature == "(Ljava/lang/String;)I" || signature == "(Ljava/lang/String;I)I"))
    {
      if (args[1].kind == Kind::NIL)
        return false;

      const bool from = signature == "(II)I" || signature == "(Ljava/lang/String;I)I";
      const uint32_t start = from && args[2].bits <= INT32_MAX ? args[2].bits : 0;
      size_t index;
      if (signature == "(I)I" || signature == "(II)I")
      {
        index = args[1].bits <= UINT16_MAX ? text.find(static_cast<char16_t>(args[1].bits), start) : text.npos;
      }
      else
      {
        const auto needle = _heap.stringValue(args[1]);
        index = needle.empty() ? std::min<size_t>(start, text.size()) : text.find(needle, start);
      }
      result = {static_cast<uint32_t>(index), Kind::INT};
      return true;
    }
    if (name == "lastIndexOf" && (signature == "(I)I" || signature == "(II)I" ||
                                  signature == "(Ljava/lang/String;)I" || signature == "(Ljava/lang/String;I)I"))
    {
      const bool from = signature == "(II)I" || signature == "(Ljava/lang/String;I)I";
      if (from && args[2].bits > INT32_MAX)
      {
        result = {UINT32_MAX, Kind::INT};
        return true;
      }

      const size_t start = from ? args[2].bits : text.size();
      size_t index;
      if (signature == "(I)I" || signature == "(II)I")
        index = args[1].bits <= UINT16_MAX ? text.rfind(static_cast<char16_t>(args[1].bits), start) : text.npos;
      else
        index = text.rfind(_heap.stringValue(args[1]), start);

      result = {static_cast<uint32_t>(index), Kind::INT};
      return true;
    }
    if (name == "startsWith" && signature == "(Ljava/lang/String;I)Z")
    {
      const auto prefix = _heap.stringValue(args[1]);
      const uint32_t offset = args[2].bits;
      result = {offset <= text.size() && prefix.size() <= text.size() - offset &&
                    text.substr(offset, prefix.size()) == prefix,
                Kind::INT};
      return true;
    }
    if ((name == "equalsIgnoreCase" && signature == "(Ljava/lang/String;)Z") ||
        (name == "regionMatches" && (signature == "(ZILjava/lang/String;II)Z" ||
                                     signature == "(ILjava/lang/String;II)Z")))
    {
      const bool equals = name == "equalsIgnoreCase";
      const bool flag = signature == "(ZILjava/lang/String;II)Z";
      const Slot other_ref = args[equals ? 1 : flag ? 3 : 2];
      if (equals && other_ref.kind == Kind::NIL)
      {
        result = {0, Kind::INT};
        return true;
      }
      if (other_ref.kind != Kind::STRING) [[unlikely]]
        return false;

      const auto other = _heap.stringValue(other_ref);
      const int32_t start = equals ? 0 : static_cast<int32_t>(args[flag ? 2 : 1].bits);
      const int32_t other_start = equals ? 0 : static_cast<int32_t>(args[flag ? 4 : 3].bits);
      const int32_t count = equals ? static_cast<int32_t>(text.size()) : static_cast<int32_t>(args[flag ? 5 : 4].bits);
      const bool ignore_case = equals || (flag && args[1].bits);
      bool matches = start >= 0 && other_start >= 0 && (!equals || text.size() == other.size());
      if (matches && count >= 0)
      {
        matches = static_cast<uint32_t>(start) <= text.size() && static_cast<uint32_t>(other_start) <= other.size() &&
            static_cast<uint32_t>(count) <= text.size() - start &&
            static_cast<uint32_t>(count) <= other.size() - other_start;
      }
      else if (matches)
      {
        const uint32_t extra = 0u - static_cast<uint32_t>(count);
        matches = static_cast<uint32_t>(start) <= text.size() + extra &&
                  static_cast<uint32_t>(other_start) <= other.size() + extra;
      }
      if (matches && count > 0 && !ignore_case)
      {
        matches = std::memcmp(text.data() + start, other.data() + other_start,
                              static_cast<size_t>(count) * sizeof(char16_t)) == 0;
      }
      else
      {
        for (int32_t i = 0; matches && i < count; ++i)
        {
          const char16_t left = text[start + i];
          const char16_t right = other[other_start + i];
          if (left != right)
          {
            const char16_t upper_left = upperChar(left);
            const char16_t upper_right = upperChar(right);
            if (upper_left != upper_right && lowerChar(upper_left) != lowerChar(upper_right))
              matches = false;
          }
        }
      }
      result = {matches, Kind::INT};
      return true;
    }
    if ((name == "startsWith" && signature == "(Ljava/lang/String;)Z") ||
        (name == "compareTo" && signature == "(Ljava/lang/String;)I"))
    {
      if (args[1].kind != Kind::STRING)
        return false;

      const auto other = _heap.stringValue(args[1]);
      const size_t common = std::min(text.size(), other.size());
      size_t i = 0;
      while (i < common && text[i] == other[i])
        ++i;

      if (name == "startsWith")
        result = {i == other.size(), Kind::INT};
      else
        result = {static_cast<uint32_t>(i < common ? static_cast<int32_t>(text[i] - other[i]) :
                                                     static_cast<int32_t>(text.size()) - static_cast<int32_t>(other.size())),
                  Kind::INT};
      return true;
    }

    const bool construct = name == "<init>" && signature == "(Ljava/lang/String;)V";
    const bool upper = name == "toUpperCase" && signature == "()Ljava/lang/String;";
    const bool lower = name == "toLowerCase" && signature == "()Ljava/lang/String;";
    const bool replace = name == "replace" && signature == "(CC)Ljava/lang/String;";
    const bool array = name == "toCharArray" && signature == "()[C";
    if (construct)
    {
      if (args[1].kind != Kind::STRING)
        return false;

      text = _heap.stringValue(args[1]);
    }
    else if (name == "substring" && (signature == "(I)Ljava/lang/String;" || signature == "(II)Ljava/lang/String;"))
    {
      const uint32_t start = args[1].bits;
      const uint32_t end = signature == "(I)Ljava/lang/String;" ? text.size() : args[2].bits;
      if (start > end || end > text.size())
        return false;

      text = text.substr(start, end - start);
    }
    else if (name == "trim" && signature == "()Ljava/lang/String;")
    {
      while (!text.empty() && text.front() <= ' ')
        text.remove_prefix(1);
      while (!text.empty() && text.back() <= ' ')
        text.remove_suffix(1);
    }
    else if (!upper && !lower && !replace && !array)
    {
      return false;
    }

    const Slot copy = allocate(text.size(), array ? 5 : 0);
    if (copy.kind == Kind::EMPTY)
      return false;

    char16_t* chars = _heap.chars(copy, length);
    for (char16_t ch : text)
    {
      if (replace && ch == args[1].bits)
        ch = args[2].bits;
      if (upper)
        ch = upperChar(ch);
      else if (lower)
        ch = lowerChar(ch);
      *chars++ = ch;
    }
    if (construct)
      return _heap.initString(args[0], copy);

    result = copy;
    return true;
  }
}  // namespace pixeler::jme

#endif  // JME_ENABLED
