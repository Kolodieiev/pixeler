#include "config/config.hpp"

#if JME_ENABLED

#include <algorithm>

#include "Machine.h"

namespace pixeler::jme
{
  bool Machine::resizeReferences(Slot& buffer, uint32_t size, uint32_t capacity)
  {
    Slot fresh = _heap.allocateSlots(nullptr, "java/lang/Object", capacity);
    if (fresh.kind == Kind::EMPTY)
    {
      collect();
      fresh = _heap.allocateSlots(nullptr, "java/lang/Object", capacity);
    }
    if (fresh.kind != Kind::ARRAY || (size && !_heap.copy(buffer, 0, fresh, 0, size)))
      return false;

    buffer = fresh;
    return true;
  }

  bool Machine::vectorOp(MemberRef method, const Slot* args, Slot& result, std::string_view& exception)
  {
    const auto [owner, name, signature] = method;
    Slot* fields = _heap.field(args[0], 0);
    if (!fields)
      return false;

    Slot& buffer = fields[0];
    uint32_t& size = fields[1].bits;

    if (name == "<init>")
    {
      if (buffer.kind != Kind::EMPTY || (signature != "()V" && signature != "(I)V" && signature != "(II)V"))
        return false;

      const uint32_t capacity = signature == "()V" ? 10 : args[1].bits;
      if (capacity > INT32_MAX) [[unlikely]]
        return false;

      buffer = {capacity, Kind::INT};
      fields[1] = {0, Kind::INT};
      fields[2] = {signature == "(II)V" ? args[2].bits : 0, Kind::INT};
      return true;
    }

    const bool deferred = buffer.kind == Kind::INT;
    uint32_t capacity = deferred ? buffer.bits : 0;
    Slot* data = deferred ? nullptr : _heap.references(buffer, capacity);
    if (fields[1].kind != Kind::INT || (deferred ? size != 0 : !data || size > capacity)) [[unlikely]]
      return false;

    const auto resize = [&](uint32_t next_capacity)
    {
      if (resizeReferences(buffer, size, next_capacity))
        return true;

      _heap.logAllocationFailure(next_capacity, sizeof(Slot));
      exception = "java/lang/OutOfMemoryError";
      return false;
    };

    if (name == "size" && signature == "()I")
      result = {size, Kind::INT};
    else if (name == "capacity" && signature == "()I")
      result = {capacity, Kind::INT};
    else if (name == "isEmpty" && signature == "()Z")
      result = {size == 0, Kind::INT};
    else if (name == "trimToSize" && signature == "()V")
    {
      if (!size)
      {
        buffer = {0, Kind::INT};
        return true;
      }
      return size == capacity || resize(size);
    }
    else if (name == "ensureCapacity" && signature == "(I)V")
    {
      const uint32_t requested = args[1].bits;
      if (requested > INT32_MAX || requested <= capacity)
        return true;
      if (deferred)
      {
        buffer.bits = requested;
        return true;
      }
      return resize(requested);
    }
    else if (name == "setSize" && signature == "(I)V")
    {
      const uint32_t next_size = args[1].bits;
      if (next_size > INT32_MAX)
        return false;
      if ((next_size > capacity || (deferred && next_size)) &&
          !resize(std::max(capacity, next_size)))
        return false;
      if (next_size < size)
        std::fill_n(data + next_size, size - next_size, Slot{0, Kind::NIL});

      size = next_size;
    }
    else if (name == "removeAllElements" && signature == "()V")
    {
      if (size)
        std::fill_n(data, size, Slot{0, Kind::NIL});
      size = 0;
    }
    else if ((name == "elementAt" && signature == "(I)Ljava/lang/Object;") ||
             ((name == "firstElement" || name == "lastElement") && signature == "()Ljava/lang/Object;"))
    {
      const uint32_t index = name == "elementAt" ? args[1].bits : (name == "firstElement" ? 0 : size - 1);
      if (index >= size)
        return false;

      result = data[index];
    }
    else if (name == "setElementAt" && signature == "(Ljava/lang/Object;I)V")
    {
      if (args[2].bits >= size)
        return false;

      data[args[2].bits] = args[1];
    }
    else if ((name == "addElement" && signature == "(Ljava/lang/Object;)V") ||
             (name == "insertElementAt" && signature == "(Ljava/lang/Object;I)V"))
    {
      const uint32_t index = name == "addElement" ? size : args[2].bits;
      if (index > size)
        return false;

      if (size == capacity)
      {
        const int32_t increment = fields[2].bits;
        const uint32_t growth = increment > 0 ? increment : std::max<uint32_t>(1, capacity);
        if (growth > INT32_MAX - capacity) [[unlikely]]
        {
          exception = "java/lang/OutOfMemoryError";
          return false;
        }
        if (!resize(capacity + growth)) [[unlikely]]
          return false;

        data = _heap.references(buffer, capacity);
      }
      else if (deferred)
      {
        if (!resize(capacity)) [[unlikely]]
          return false;

        data = _heap.references(buffer, capacity);
      }
      std::move_backward(data + index, data + size, data + size + 1);
      data[index] = args[1];
      ++size;
    }
    else
    {
      uint32_t index;
      if (name == "removeElementAt" && signature == "(I)V")
      {
        index = args[1].bits;
        if (index >= size)
          return false;
      }
      else
      {
        const bool from = signature == "(Ljava/lang/Object;I)I";
        if (!(name == "indexOf" && (from || signature == "(Ljava/lang/Object;)I")) &&
            !((name == "removeElement" || name == "contains") && signature == "(Ljava/lang/Object;)Z"))
          return false;

        index = from ? args[2].bits : 0;
        if (index > INT32_MAX)
          return false;

        const Slot key = args[1];
        const bool integer_key = index < size && key.kind == Kind::OBJECT && instanceOf(key, "java/lang/Integer");
        const bool short_key = index < size && key.kind == Kind::OBJECT && !integer_key && instanceOf(key, "java/lang/Short");
        const Slot* number = integer_key || short_key ? _heap.field(key, 0) : nullptr;
        const std::u16string_view text = key.kind == Kind::STRING && index < size ? _heap.stringValue(key) : std::u16string_view{};
        for (; index < size; ++index)
        {
          const Slot item = data[index];
          if (item.kind != key.kind)
            continue;

          if (item.bits == key.bits || (key.kind == Kind::STRING && text == _heap.stringValue(item)))
            break;

          if (integer_key && instanceOf(item, "java/lang/Integer") && number->bits == _heap.field(item, 0)->bits)
            break;
          if (short_key && instanceOf(item, "java/lang/Short") && number->bits == _heap.field(item, 0)->bits)
            break;
        }
        if (name == "indexOf")
        {
          result = {index < size ? index : UINT32_MAX, Kind::INT};
          return true;
        }

        result = {index < size, Kind::INT};
        if (name == "contains" || index >= size)
          return true;
      }
      std::move(data + index + 1, data + size, data + index);
      data[--size] = {0, Kind::NIL};
    }
    return true;
  }
}  // namespace pixeler::jme

#endif  // JME_ENABLED
