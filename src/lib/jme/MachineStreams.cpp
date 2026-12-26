#include "config/config.hpp"

#if JME_ENABLED

#include <algorithm>
#include <cstring>

#include "Machine.h"

namespace pixeler::jme
{
  bool Machine::streamOp(MemberRef method, const Slot* args, Slot* result, std::string_view& exception)
  {
    const auto [owner, name, signature] = method;
    Slot stream = args[0];
    Slot* fields = _heap.field(stream, 0);
    if (!fields)
      return false;

    if (name == "<init>")
    {
      if ((owner == "java/io/InputStream" || owner == "java/io/OutputStream") && signature == "()V")
        return true;

      if (fields[0].kind != Kind::EMPTY)
        return false;

      if (owner == "java/io/ByteArrayOutputStream" && (signature == "()V" || signature == "(I)V"))
      {
        fields[0] = allocate(signature == "()V" ? 32 : args[1].bits, 8);
        fields[1] = {0, Kind::INT};
        return fields[0].kind == Kind::ARRAY;
      }
      if (owner == "java/io/DataOutputStream" && signature == "(Ljava/io/OutputStream;)V")
      {
        if (args[1].kind == Kind::NIL)
        {
          exception = "java/lang/NullPointerException";
          return false;
        }
        if (!instanceOf(args[1], "java/io/OutputStream"))
          return false;

        fields[0] = args[1];
        return true;
      }
      if (owner == "java/io/DataInputStream" && signature == "(Ljava/io/InputStream;)V")
      {
        if (args[1].kind == Kind::NIL)
        {
          exception = "java/lang/NullPointerException";
          return false;
        }
        if (!instanceOf(args[1], "java/io/InputStream"))
          return false;

        fields[0] = args[1];
        return true;
      }
      if (owner == "java/io/ByteArrayInputStream" && (signature == "([B)V" || signature == "([BII)V"))
      {
        if (args[1].kind == Kind::NIL)
        {
          exception = "java/lang/NullPointerException";
          return false;
        }
        uint32_t capacity = 0;
        if (!_heap.bytes(args[1], capacity))
          return false;

        uint32_t offset = 0;
        uint32_t limit = capacity;
        if (signature == "([BII)V")
        {
          offset = std::min(args[2].bits, capacity);
          const uint32_t len = args[3].bits;
          limit = args[2].bits <= capacity && len <= capacity - args[2].bits ? args[2].bits + len :
                                                                               (args[2].bits <= capacity && static_cast<int32_t>(len) >= 0 ? capacity : offset);
        }
        fields[0] = args[1];
        fields[1] = {offset, Kind::INT};
        fields[2] = {limit, Kind::INT};
        fields[3] = {offset, Kind::INT};
        return true;
      }
      return false;
    }

    while (instanceOf(stream, "java/io/DataInputStream") || instanceOf(stream, "java/io/DataOutputStream"))
    {
      stream = fields[0];
      fields = _heap.field(stream, 0);
      if (!fields)
        return false;
    }

    const bool output = instanceOf(stream, "java/io/ByteArrayOutputStream");
    const bool byte_input = instanceOf(stream, "java/io/ByteArrayInputStream");
    if (name == "close" && signature == "()V")
    {
      if (!output && !byte_input)
        fields[0] = {0, Kind::NIL};

      return true;
    }
    if (output && name == "flush" && signature == "()V")
      return true;

    if (fields[0].kind == Kind::NIL)
    {
      exception = "java/io/IOException";
      return false;
    }

    uint32_t size = 0;
    uint8_t* bytes = _heap.bytes(fields[0], size);
    const uint32_t limit = byte_input && fields[2].kind == Kind::INT ? std::min(size, fields[2].bits) : size;
    if (!bytes || fields[1].kind != Kind::INT || fields[1].bits > limit)
      return false;

    uint32_t& pos = fields[1].bits;
    const uint32_t remaining = limit - pos;
    if (output)
    {
      if (name == "size" && signature == "()I" && instanceOf(stream, "java/io/ByteArrayOutputStream"))
      {
        result[0] = {pos, Kind::INT};
        return true;
      }
      if (name == "reset" && signature == "()V" && instanceOf(stream, "java/io/ByteArrayOutputStream"))
      {
        pos = 0;
        return true;
      }
      if (name == "toByteArray" && signature == "()[B" && instanceOf(stream, "java/io/ByteArrayOutputStream"))
      {
        result[0] = allocate(pos, 8);
        return result[0].kind == Kind::ARRAY && _heap.copy(fields[0], 0, result[0], 0, pos);
      }
      if (name == "writeUTF" && signature == "(Ljava/lang/String;)V" && owner == "java/io/DataOutputStream")
      {
        if (args[1].kind == Kind::NIL)
        {
          exception = "java/lang/NullPointerException";
          return false;
        }
        const auto text = _heap.stringValue(args[1]);
        uint32_t utf_len = 0;
        for (const char16_t ch : text)
          utf_len += (ch >= 1 && ch <= 0x7f) ? 1 : (ch <= 0x7ff ? 2 : 3);

        if (utf_len > 65535)
        {
          exception = "java/io/IOException";
          return false;
        }
        const uint32_t count = 2 + utf_len;
        if (count > UINT32_MAX - pos)
          return false;

        if (size - pos < count)
        {
          const uint32_t grown = size <= UINT32_MAX / 2 ? size * 2 : UINT32_MAX;
          const Slot next = allocate(std::max(grown, pos + count), 8);
          if (next.kind != Kind::ARRAY || !_heap.copy(fields[0], 0, next, 0, pos))
            return false;

          fields[0] = next;
          bytes = _heap.bytes(next, size);
        }
        bytes[pos++] = utf_len >> 8;
        bytes[pos++] = utf_len & 0xff;
        for (const char16_t ch : text)
        {
          if (ch >= 1 && ch <= 0x7f)
          {
            bytes[pos++] = ch;
          }
          else if (ch <= 0x7ff)
          {
            bytes[pos++] = 0xc0 | (ch >> 6);
            bytes[pos++] = 0x80 | (ch & 0x3f);
          }
          else
          {
            bytes[pos++] = 0xe0 | (ch >> 12);
            bytes[pos++] = 0x80 | ((ch >> 6) & 0x3f);
            bytes[pos++] = 0x80 | (ch & 0x3f);
          }
        }
        return true;
      }

      const bool array = name == "write" && (signature == "([B)V" || signature == "([BII)V");
      const bool single = name == "write" && signature == "(I)V";
      const bool byte = name == "writeByte" || name == "writeBoolean";
      const bool write_long = name == "writeLong" && signature == "(J)V";
      const bool integer = name == "writeInt" || name == "writeShort" || name == "writeChar" || byte;
      if (!array && !single && !write_long &&
          (!integer || signature != (name == "writeBoolean" ? "(Z)V" : "(I)V") || owner != "java/io/DataOutputStream"))
        return false;

      if (write_long && owner != "java/io/DataOutputStream")
        return false;

      uint32_t count = write_long ? 8 : (name == "writeInt" ? 4 : (name == "writeShort" || name == "writeChar" ? 2 : 1));
      uint32_t offset = 0;
      if (array)
      {
        if (args[1].kind == Kind::NIL)
        {
          exception = "java/lang/NullPointerException";
          return false;
        }
        uint32_t capacity = 0;
        if (!_heap.bytes(args[1], capacity))
          return false;

        offset = signature == "([BII)V" ? args[2].bits : 0;
        count = signature == "([BII)V" ? args[3].bits : capacity;
        if (offset > capacity || count > capacity - offset)
        {
          exception = "java/lang/IndexOutOfBoundsException";
          return false;
        }
      }
      if (count > UINT32_MAX - pos)
        return false;

      if (size - pos < count)
      {
        const uint32_t grown = size <= UINT32_MAX / 2 ? size * 2 : UINT32_MAX;
        const Slot next = allocate(std::max(grown, pos + count), 8);
        if (next.kind != Kind::ARRAY || !_heap.copy(fields[0], 0, next, 0, pos))
          return false;

        fields[0] = next;
        bytes = _heap.bytes(next, size);
      }
      if (array)
      {
        if (!_heap.copy(args[1], offset, fields[0], pos, count))
          return false;

        pos += count;
      }
      else if (write_long)
      {
        const uint64_t value = (static_cast<uint64_t>(args[1].bits) << 32) | args[2].bits;
        for (uint32_t i = 8; i; --i)
          bytes[pos++] = value >> ((i - 1) * 8);
      }
      else
      {
        const uint32_t value = name == "writeBoolean" ? (args[1].bits != 0) : args[1].bits;
        for (uint32_t i = count; i; --i)
          bytes[pos++] = value >> ((i - 1) * 8);
      }

      return true;
    }

    const auto eof = [&]()
    {
      pos = limit;
      exception = "java/io/EOFException";
      return false;
    };
    if (name == "markSupported" && signature == "()Z")
    {
      result[0] = {byte_input, Kind::INT};
      return true;
    }
    if (name == "mark" && signature == "(I)V")
    {
      if (byte_input)
        fields[3] = {pos, Kind::INT};

      return true;
    }
    if (name == "reset" && signature == "()V")
    {
      if (!byte_input || fields[3].kind != Kind::INT)
      {
        exception = "java/io/IOException";
        return false;
      }
      pos = std::min(fields[3].bits, limit);
      return true;
    }
    if (name == "read" && signature == "()I")
    {
      result[0] = {remaining ? bytes[pos++] : UINT32_MAX, Kind::INT};
      return true;
    }
    if (name == "available" && signature == "()I")
    {
      result[0] = {remaining, Kind::INT};
      return true;
    }
    if (name == "skip" && signature == "(J)J")
    {
      const int32_t high = args[1].bits;
      const uint32_t count = high < 0 ? 0 : (high ? remaining : std::min(remaining, args[2].bits));
      pos += count;
      result[0] = {0, Kind::LONG_HIGH};
      result[1] = {count, Kind::WIDE_LOW};
      return true;
    }
    if (owner == "java/io/DataInputStream" && name == "skipBytes" && signature == "(I)I")
    {
      const int32_t n = static_cast<int32_t>(args[1].bits);
      const uint32_t count = n <= 0 ? 0 : std::min(remaining, static_cast<uint32_t>(n));
      pos += count;
      result[0] = {count, Kind::INT};
      return true;
    }

    const bool full = name == "readFully" && (signature == "([B)V" || signature == "([BII)V");
    if (full || (name == "read" && (signature == "([B)I" || signature == "([BII)I")))
    {
      if (args[1].kind == Kind::NIL)
      {
        exception = "java/lang/NullPointerException";
        return false;
      }
      uint32_t capacity = 0;
      uint8_t* target = _heap.bytes(args[1], capacity);
      const bool range = signature[3] == 'I';
      const uint32_t offset = range ? args[2].bits : 0;
      const uint32_t length = range ? args[3].bits : capacity;
      if (!target || offset > capacity || length > capacity - offset)
      {
        exception = "java/lang/IndexOutOfBoundsException";
        return false;
      }

      const uint32_t count = std::min(length, remaining);
      memmove(target + offset, bytes + pos, count);
      pos += count;
      if (full && count < length)
        return eof();

      if (!full)
        result[0] = {length && !remaining ? UINT32_MAX : count, Kind::INT};

      return true;
    }
    if (owner == "java/io/DataInputStream" && name == "readLong" && signature == "()J")
    {
      if (remaining < 8)
        return eof();

      uint64_t value = 0;
      for (uint32_t i = 0; i < 8; ++i)
        value = (value << 8) | bytes[pos++];

      result[0] = {static_cast<uint32_t>(value >> 32), Kind::LONG_HIGH};
      result[1] = {static_cast<uint32_t>(value), Kind::WIDE_LOW};
      return true;
    }
    if (owner == "java/io/DataInputStream" &&
        ((signature == "()I" && (name == "readInt" || name == "readUnsignedByte" || name == "readUnsignedShort")) ||
         (signature == "()B" && name == "readByte") || (signature == "()S" && name == "readShort") ||
         (signature == "()C" && name == "readChar") || (signature == "()Z" && name == "readBoolean")))
    {
      const uint32_t count = name == "readInt" ? 4 :
                                                 (name == "readShort" || name == "readUnsignedShort" || name == "readChar" ? 2 : 1);
      if (remaining < count)
        return eof();

      uint32_t value = 0;
      for (uint32_t i = 0; i < count; ++i)
        value = (value << 8) | bytes[pos++];

      if (name == "readByte" && (value & 0x80))
        value |= 0xffffff00u;
      else if (name == "readShort" && (value & 0x8000))
        value |= 0xffff0000u;
      else if (name == "readBoolean")
        value = value != 0;

      result[0] = {value, Kind::INT};
      return true;
    }
    if (name == "readUTF" && signature == "()Ljava/lang/String;")
    {
      if (remaining < 2)
        return eof();

      const uint32_t length = (bytes[pos] << 8) | bytes[pos + 1];
      if (length > remaining - 2)
        return eof();

      result[0] = decode({reinterpret_cast<const char*>(bytes + pos + 2), length}, true);
      if (result[0].kind != Kind::STRING)
      {
        exception = "java/io/UTFDataFormatException";
        return false;
      }

      pos += 2 + length;
      return true;
    }
    return false;
  }
}  // namespace pixeler::jme

#endif  // JME_ENABLED
