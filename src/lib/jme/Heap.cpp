#include "Heap.h"

#include <algorithm>
#include <cstring>

#include "config/config.hpp"
#include "defines.h"

namespace pixeler::jme
{
  struct Heap::Entry
  {
    std::unique_ptr<uint8_t[], ReleaseBuffer> data;
    const LoadedClass* owner{nullptr};
    uint32_t length{0};
    char type{0};
    uint8_t stride{0};
    uint16_t next{0};
    std::string_view component;
    uint16_t width{0};
    bool marked{false};
    bool writable{false};
    bool opaque{false};
  };

  Heap::Heap(uint32_t limit_bytes) : _LIMIT_BYTES{limit_bytes ? limit_bytes : DEFAULT_HEAP_BYTES} {}
  uint32_t Heap::getLimitBytes() const
  {
    return _LIMIT_BYTES;
  }
  uint32_t Heap::getFreeBytes() const
  {
    return _LIMIT_BYTES - _used;
  }
  Heap::~Heap()
  {
    if (_entries)
      std::destroy_n(_entries.get(), MAX_HEAP_ENTRIES);
  }

  void Heap::logAllocationFailure(uint32_t count, uint8_t stride) const
  {
    uint32_t entries = 0;
    if (_entries)
      for (uint32_t i = 0; i < _high_water; ++i)
        if (_entries[i].data)
          ++entries;

    const uint32_t reserved = count ? count : 1;
    const char* reason = reserved > (_LIMIT_BYTES - _used) / stride ? "ліміт купи" :
        !_entries                                                   ? "не вдалося виділити таблицю об'єктів" :
        entries == MAX_HEAP_ENTRIES                                 ? "таблицю об'єктів заповнено" :
                                                                      "системне виділення пам'яті не вдалося";
    log_e("JME: %s; купа: %u/%u байт, об'єкти: %u/%u", reason, _used, _LIMIT_BYTES, entries,
          static_cast<unsigned>(MAX_HEAP_ENTRIES));
  }

  void Heap::logStatistics() const
  {
#if JME_PERF_LOG_ENABLED
    uint32_t objects = 0, strings = 0, reference_arrays = 0, primitive_arrays = 0, images = 0, graphics = 0;
    uint32_t byte_arrays = 0, boolean_arrays = 0, byte_arrays_8 = 0, boolean_arrays_8 = 0;
    if (_entries)
      for (uint32_t i = 0; i < _high_water; ++i)
      {
        const Entry& entry = _entries[i];
        if (!entry.data)
          continue;

        switch (entry.type)
        {
          case 'O':
            ++objects;
            break;
          case 'T':
            ++strings;
            break;
          case 'L':
            ++reference_arrays;
            break;
          case 'P':
            ++images;
            break;
          case 'G':
            ++graphics;
            break;
          default:
            ++primitive_arrays;
            if (entry.type == 'B')
            {
              ++byte_arrays;
              byte_arrays_8 += entry.length == 8;
            }
            else if (entry.type == 'Z')
            {
              ++boolean_arrays;
              boolean_arrays_8 += entry.length == 8;
            }
            break;
        }
      }
    log_i("JME GC: objects=%u strings=%u ref_arrays=%u arrays=%u images=%u graphics=%u bytes=%u/%u",
          objects, strings, reference_arrays, primitive_arrays, images, graphics, _used, _LIMIT_BYTES);
    log_i("JME GC arrays: byte=%u byte[8]=%u boolean=%u boolean[8]=%u table_bytes=%u",
          byte_arrays, byte_arrays_8, boolean_arrays, boolean_arrays_8,
          static_cast<unsigned>(MAX_HEAP_ENTRIES * sizeof(Entry)));
#endif
  }

  Slot Heap::allocate(uint8_t type, uint32_t length)
  {
    char descriptor;
    uint8_t stride;
    switch (type)
    {
      case 4:
        descriptor = 'Z';
        stride = 1;
        break;
      case 5:
        descriptor = 'C';
        stride = 2;
        break;
      case 6:
        descriptor = 'F';
        stride = 4;
        break;
      case 7:
        descriptor = 'D';
        stride = 8;
        break;
      case 8:
        descriptor = 'B';
        stride = 1;
        break;
      case 9:
        descriptor = 'S';
        stride = 2;
        break;
      case 10:
        descriptor = 'I';
        stride = 4;
        break;
      case 11:
        descriptor = 'J';
        stride = 8;
        break;
      default:
        return {};
    }

    return reserve(descriptor, stride, length);
  }

  Slot Heap::allocateMulti(std::string_view type, const Slot* sizes, uint8_t dimensions)
  {
    struct Cursor
    {
      Slot* next;
      uint32_t remaining;
    };

    Cursor local_path[4];
    std::unique_ptr<Cursor[], ReleaseBuffer> allocated_path;
    Cursor* path = local_path;
    if (dimensions > 4)
    {
      allocated_path.reset(static_cast<Cursor*>(ps_malloc(dimensions * sizeof(Cursor))));
      if (!allocated_path) [[unlikely]]
        return {};

      path = allocated_path.get();
    }

    Slot root{};
    path[0] = {&root, 1};
    uint8_t depth = 0;
    while (true)
    {
      Cursor& cursor = path[depth];
      if (!cursor.remaining)
      {
        if (!depth)
          return root;

        --depth;
        continue;
      }

      const auto component = type.substr(depth + 1);
      const uint32_t count = sizes[depth].bits;
      Slot& ref = *cursor.next++;
      --cursor.remaining;
      if (component.front() == '[')
      {
        ref = allocateSlots(nullptr, component, count);
      }
      else if (component.front() == 'L')
      {
        ref = allocateSlots(nullptr, component.substr(1, component.size() - 2), count);
      }
      else
      {
        const auto code = std::string_view("ZCFDBSIJ").find(component.front());
        if (code == std::string_view::npos)
          return {};

        ref = allocate(4 + code, count);
      }

      if (ref.kind != Kind::ARRAY)
        return {};

      if (count && depth + 1 < dimensions)
        path[++depth] = {reinterpret_cast<Slot*>(_entries[ref.bits].data.get()), count};
    }
  }

  Slot Heap::allocateString(uint32_t length)
  {
    return reserve('T', sizeof(char16_t), length);
  }

  bool Heap::initString(Slot target, Slot source)
  {
    if (target.kind != Kind::STRING || source.kind != Kind::STRING ||
        _entries[target.bits].component.data() || _entries[target.bits].length)
      return false;

    std::swap(_entries[target.bits], _entries[source.bits]);
    return true;
  }

  char16_t* Heap::chars(Slot ref, uint32_t& length)
  {
    if (ref.kind != Kind::STRING && elementType(ref) != 'C')
      return nullptr;

    length = _entries[ref.bits].length;
    return reinterpret_cast<char16_t*>(_entries[ref.bits].data.get());
  }

  uint8_t* Heap::bytes(Slot ref, uint32_t& length)
  {
    if (!_entries || ref.kind != Kind::ARRAY || ref.bits >= MAX_HEAP_ENTRIES) [[unlikely]]
      return nullptr;

    const Entry& entry = _entries[ref.bits];
    if (entry.owner || entry.type != 'B') [[unlikely]]
      return nullptr;

    length = entry.length;
    return entry.data.get();
  }

  const uint32_t* Heap::integers(Slot ref, uint32_t& length) const
  {
    if (!_entries || ref.kind != Kind::ARRAY || ref.bits >= MAX_HEAP_ENTRIES) [[unlikely]]
      return nullptr;

    const Entry& entry = _entries[ref.bits];
    if (entry.owner || entry.type != 'I') [[unlikely]]
      return nullptr;

    length = entry.length;
    return reinterpret_cast<const uint32_t*>(entry.data.get());
  }

  uint32_t* Heap::integers(Slot ref, uint32_t& length)
  {
    if (!_entries || ref.kind != Kind::ARRAY || ref.bits >= MAX_HEAP_ENTRIES) [[unlikely]]
      return nullptr;

    const Entry& entry = _entries[ref.bits];
    if (entry.owner || entry.type != 'I') [[unlikely]]
      return nullptr;

    length = entry.length;
    return reinterpret_cast<uint32_t*>(entry.data.get());
  }

  Slot Heap::decodeString(std::string_view text, bool modified, bool literal)
  {
    uint32_t cache_index = 0;
    if (literal)
    {
      const uintptr_t hash = (reinterpret_cast<uintptr_t>(text.data()) >> 2) ^ text.size();
      cache_index = hash % 32;
    }
    if (literal && _entries)
    {
      uint16_t& cached = _literal_cache[cache_index];
      if (cached && cached - 1u < _high_water)
      {
        const Entry& entry = _entries[cached - 1u];
        if (entry.type == 'T' && entry.component.data() &&
            (entry.component.data() == text.data() ? entry.component.size() == text.size() : entry.component == text))
          return {static_cast<uint32_t>(cached - 1u), Kind::STRING};
      }
      for (uint32_t i = 0; i < _high_water; ++i)
        if (_entries[i].type == 'T' && _entries[i].component.data() && _entries[i].component == text)
        {
          cached = i + 1;
          return {i, Kind::STRING};
        }
    }

    uint32_t length = 0;
    for (const uint8_t byte : text)
      if ((byte & 0xc0) != 0x80)
        length += byte >= 0xf0 ? 2 : 1;

    const Slot ref = allocateString(length);
    if (ref.kind == Kind::EMPTY)
      return {};

    Entry& entry = _entries[ref.bits];
    auto* out = reinterpret_cast<char16_t*>(entry.data.get());
    for (size_t i = 0; i < text.size();)
    {
      const uint8_t first = text[i++];
      if ((!first && modified) || (first >= 0x80 && first < 0xc0) || first >= (modified ? 0xf0 : 0xf5))
        return {};

      // Modified UTF-8 кодує нуль як C0 80, а сурогати UTF-16 окремо.
      const unsigned extra = first < 0x80 ? 0 : (first < 0xe0 ? 1 : (first < 0xf0 ? 2 : 3));
      uint32_t unit = first & (extra ? (0x3f >> extra) : 0x7f);
      for (unsigned j = 0; j < extra; ++j)
      {
        if (i == text.size() || (text[i] & 0xc0) != 0x80)
          return {};

        unit = (unit << 6) | (text[i++] & 0x3f);
      }
      if ((extra == 1 && unit < 0x80 && (unit || !modified)) || (extra == 2 && unit < 0x800) ||
          (extra == 3 && (unit < 0x10000 || unit > 0x10ffff)) ||
          (!modified && unit >= 0xd800 && unit <= 0xdfff))
        return {};

      if (extra == 3)
      {
        unit -= 0x10000;
        *out++ = 0xd800 | (unit >> 10);
        unit = 0xdc00 | (unit & 0x3ff);
      }
      *out++ = unit;
    }

    if (literal)
    {
      entry.component = text;
      _literal_cache[cache_index] = ref.bits + 1;
    }
    return ref;
  }

  std::u16string_view Heap::stringValue(Slot ref) const
  {
    if (!_entries || ref.kind != Kind::STRING || ref.bits >= MAX_HEAP_ENTRIES || _entries[ref.bits].type != 'T')
      return {};

    const Entry& entry = _entries[ref.bits];
    return {reinterpret_cast<const char16_t*>(entry.data.get()), entry.length};
  }

  Slot Heap::allocateImage(uint16_t width, uint16_t height, bool writable, bool opaque)
  {
    if (!width || !height)
      return {};

    const Slot ref = reserve('P', sizeof(uint16_t), static_cast<uint32_t>(width) * height);
    if (ref.kind == Kind::IMAGE)
    {
      Entry& entry = _entries[ref.bits];
      entry.width = width;
      entry.writable = writable;
      entry.opaque = writable || opaque;
      if (writable)
        std::fill_n(entry.data.get(), entry.length * sizeof(uint16_t), 0xff);
    }

    return ref;
  }

  ImageData Heap::image(Slot ref) const
  {
    if (!_entries || ref.kind != Kind::IMAGE || ref.bits >= MAX_HEAP_ENTRIES || _entries[ref.bits].type != 'P')
      return {};

    const Entry& entry = _entries[ref.bits];
    return {reinterpret_cast<uint16_t*>(entry.data.get()), entry.width,
            static_cast<uint16_t>(entry.length / entry.width), entry.writable, entry.opaque};
  }

  Slot Heap::adoptBytes(Resource& resource)
  {
    return reserve('B', 1, resource.size, &resource);
  }

  Slot Heap::reserve(char type, uint8_t stride, uint32_t length, Resource* resource)
  {
    const uint32_t count = length ? length : 1;
    const uint32_t available = _LIMIT_BYTES - _used;
    const uint32_t capacity = stride == 1 ? available : stride == 2 ? available >> 1 :
                              stride == 4 ? available >> 2 : stride == 8 ? available >> 3 : available / stride;
    if (count > capacity) [[unlikely]]
      return {};

    if (!_entries)
    {
      _entries.reset(static_cast<Entry*>(ps_malloc(MAX_HEAP_ENTRIES * sizeof(Entry))));
      if (!_entries) [[unlikely]]
        return {};

      std::uninitialized_value_construct_n(_entries.get(), MAX_HEAP_ENTRIES);
    }

    for (uint32_t i = _next_free; i < MAX_HEAP_ENTRIES; ++i)
    {
      Entry& array = _entries[i];
      if (array.data)
        continue;

      if (resource)
        array.data = std::move(resource->data);
      else
        // Масив посилань одразу повністю ініціалізує allocateSlots().
        array.data.reset(static_cast<uint8_t*>(type == 'L' ? ps_malloc(count * stride) : ps_calloc(count, stride)));
      if (!array.data) [[unlikely]]
        return {};

      array.length = length;
      array.type = type;
      array.stride = stride;
      _used += count * stride;
      _next_free = i + 1;
      _high_water = std::max(_high_water, i + 1);
      if (type == 'T')
        return {i, Kind::STRING};
      if (type == 'P')
        return {i, Kind::IMAGE};

      return {i, type == 'O' ? Kind::OBJECT : (type == 'G' ? Kind::PEN : Kind::ARRAY)};
    }

    return {};
  }

  Slot Heap::allocateGraphics(Slot buffer)
  {
    const Slot ref = reserve('G', sizeof(GraphicsState), 1);
    if (ref.kind == Kind::PEN)
      *graphics(ref) = {buffer, 0, 0, 0, {}};

    return ref;
  }

  GraphicsState* Heap::graphics(Slot ref)
  {
    if (!_entries || ref.kind != Kind::PEN || ref.bits >= MAX_HEAP_ENTRIES || _entries[ref.bits].type != 'G')
      return nullptr;

    return reinterpret_cast<GraphicsState*>(_entries[ref.bits].data.get());
  }

  Slot Heap::allocateSlots(const LoadedClass* owner, std::string_view component, uint32_t count)
  {
    if ((owner != nullptr) != component.empty())
      return {};

    const Slot ref = reserve(owner ? 'O' : 'L', sizeof(Slot), count);
    if (ref.kind == Kind::EMPTY)
      return {};

    Entry& entry = _entries[ref.bits];
    entry.owner = owner;
    entry.component = component;
    if (!owner)
      std::fill_n(reinterpret_cast<Slot*>(entry.data.get()), count, Slot{0, Kind::NIL});

    return ref;
  }

  Slot* Heap::references(Slot ref, uint32_t& capacity)
  {
    if (!_entries || ref.kind != Kind::ARRAY || ref.bits >= MAX_HEAP_ENTRIES) [[unlikely]]
      return nullptr;

    const Entry& entry = _entries[ref.bits];
    if (entry.owner || entry.type != 'L') [[unlikely]]
      return nullptr;

    capacity = entry.length;
    return reinterpret_cast<Slot*>(entry.data.get());
  }

  const LoadedClass* Heap::classOf(Slot ref) const
  {
    return _entries && ref.kind == Kind::OBJECT && ref.bits < MAX_HEAP_ENTRIES ? _entries[ref.bits].owner : nullptr;
  }

  Slot* Heap::field(Slot ref, uint32_t index)
  {
    if (!_entries || ref.kind != Kind::OBJECT || ref.bits >= MAX_HEAP_ENTRIES) [[unlikely]]
      return nullptr;

    const Entry& entry = _entries[ref.bits];
    if (!entry.owner || index >= entry.length) [[unlikely]]
      return nullptr;

    return reinterpret_cast<Slot*>(entry.data.get()) + index;
  }

  std::string_view Heap::component(Slot ref) const
  {
    return elementType(ref) == 'L' ? _entries[ref.bits].component : std::string_view{};
  }

  char Heap::elementType(Slot ref) const
  {
    if (!_entries || ref.kind != Kind::ARRAY || ref.bits >= MAX_HEAP_ENTRIES || _entries[ref.bits].owner)
      return 0;

    return _entries[ref.bits].type;
  }

  bool Heap::access(uint8_t opcode, Slot* args, uint16_t count)
  {
    if (!count || !_entries || args[0].kind != Kind::ARRAY || args[0].bits >= MAX_HEAP_ENTRIES) [[unlikely]]
      return false;

    const Entry& array = _entries[args[0].bits];
    if (array.owner || !array.type) [[unlikely]]
      return false;
    if (opcode == 0xbe)
    {
      args[0] = {array.length, Kind::INT};
      return true;
    }

    const bool store = opcode >= 0x4f;
    if (count < (store ? 3 : 2) || args[1].kind != Kind::INT || args[1].bits >= array.length)
      return false;

    const uint8_t load = store ? opcode - 0x21 : opcode;
    if (load == 0x2e || load == 0x30)
    {
      if (array.type != (load == 0x2e ? 'I' : 'F')) [[unlikely]]
        return false;

      uint8_t* element = array.data.get() + args[1].bits * 4;
      if (store)
      {
        if (args[2].kind != Kind::INT) [[unlikely]]
          return false;

        memcpy(element, &args[2].bits, sizeof(uint32_t));
      }
      else
      {
        uint32_t value;
        memcpy(&value, element, sizeof(value));
        args[0] = {value, Kind::INT};
      }
      return true;
    }

    if (load == 0x33)
    {
      if (array.type != 'B' && array.type != 'Z') [[unlikely]]
        return false;

      uint8_t* element = array.data.get() + args[1].bits;
      if (store)
      {
        if (args[2].kind != Kind::INT) [[unlikely]]
          return false;

        *element = array.type == 'Z' ? args[2].bits & 1u : args[2].bits;
      }
      else
      {
        const uint32_t value = array.type == 'B' ? static_cast<int8_t>(*element) : *element;
        args[0] = {value, Kind::INT};
      }
      return true;
    }

    if (load == 0x2f || load == 0x31)
    {
      const bool is_long = load == 0x2f;
      if (array.type != (is_long ? 'J' : 'D'))
        return false;

      const Kind kind = is_long ? Kind::LONG_HIGH : Kind::DOUBLE_HIGH;
      uint8_t* element = array.data.get() + args[1].bits * array.stride;
      if (store)
      {
        if (count != 4 || args[2].kind != kind || args[3].kind != Kind::WIDE_LOW)
          return false;

        memcpy(element, &args[2].bits, 4);
        memcpy(element + 4, &args[3].bits, 4);
      }
      else
      {
        memcpy(&args[0].bits, element, 4);
        memcpy(&args[1].bits, element + 4, 4);
        args[0].kind = kind;
        args[1].kind = Kind::WIDE_LOW;
      }
      return true;
    }

    if (array.type == 'L')
    {
      if (load != 0x32 || (store && args[2].kind < Kind::NIL))
        return false;

      Slot& value = reinterpret_cast<Slot*>(array.data.get())[args[1].bits];
      if (store)
        value = args[2];
      else
        args[0] = value;
      return true;
    }

    if (store && args[2].kind != Kind::INT)
      return false;

    if (!((load == 0x2e && array.type == 'I') || (load == 0x30 && array.type == 'F') ||
          (load == 0x33 && (array.type == 'B' || array.type == 'Z')) ||
          (load == 0x34 && array.type == 'C') || (load == 0x35 && array.type == 'S')))
      return false;

    uint8_t* element = array.data.get() + args[1].bits * array.stride;
    if (store)
    {
      const uint32_t value = args[2].bits;
      if (array.stride == 1)
      {
        *element = array.type == 'Z' ? value & 1u : value;
      }
      else if (array.stride == 2)
      {
        const uint16_t narrow = static_cast<uint16_t>(value);
        memcpy(element, &narrow, sizeof(narrow));
      }
      else
      {
        memcpy(element, &value, sizeof(value));
      }
      return true;
    }

    uint32_t value;
    if (array.stride == 1)
    {
      value = array.type == 'B' ? static_cast<int8_t>(*element) : *element;
    }
    else if (array.stride == 2)
    {
      uint16_t narrow;
      memcpy(&narrow, element, sizeof(narrow));
      value = array.type == 'S' ? static_cast<int16_t>(narrow) : narrow;
    }
    else
    {
      memcpy(&value, element, sizeof(value));
    }
    args[0] = {value, Kind::INT};
    return true;
  }

  bool Heap::copy(Slot source, uint32_t from, Slot target, uint32_t to, uint32_t length)
  {
    const char type = elementType(source);
    if (!type || elementType(target) != type)
      return false;

    const Entry& src = _entries[source.bits];
    const Entry& dst = _entries[target.bits];
    if (src.component != dst.component || from > src.length || length > src.length - from ||
        to > dst.length || length > dst.length - to)
      return false;

    uint8_t* destination = dst.data.get() + to * dst.stride;
    const uint8_t* source_data = src.data.get() + from * src.stride;
    const uint32_t bytes = length * src.stride;
    if (source.bits == target.bits)
      memmove(destination, source_data, bytes);
    else
      memcpy(destination, source_data, bytes);
    return true;
  }

  void Heap::mark(const Slot* slots, uint32_t count)
  {
    if (!_entries)
      return;

    for (uint32_t i = 0; i < count; ++i)
    {
      const Slot ref = slots[i];
      if ((ref.kind < Kind::OBJECT || ref.kind > Kind::IMAGE || ref.kind == Kind::DEVICE) ||
          ref.bits >= MAX_HEAP_ENTRIES)
        continue;

      Entry& entry = _entries[ref.bits];
      if (entry.marked || !entry.data)
        continue;

      entry.marked = true;
      if (entry.owner || entry.type == 'L' || entry.type == 'G')
      {
        entry.next = _pending;
        _pending = ref.bits + 1;
      }
    }
  }

  void Heap::sweep()
  {
    if (!_entries)
      return;

    while (_pending)
    {
      const Entry& entry = _entries[_pending - 1];
      _pending = entry.next;
      if (entry.type == 'G')
        mark(&reinterpret_cast<const GraphicsState*>(entry.data.get())->buffer, 1);
      else
        mark(reinterpret_cast<const Slot*>(entry.data.get()), entry.length);
    }

    uint32_t high_water = 0;
    for (uint32_t i = 0; i < _high_water; ++i)
    {
      Entry& array = _entries[i];
      if (array.marked)
      {
        array.marked = false;
        high_water = i + 1;
      }
      else if (array.data)
      {
        _used -= (array.length ? array.length : 1) * array.stride;
        array = Entry{};
        _next_free = std::min<uint32_t>(_next_free, i);
      }
    }
    _high_water = high_water;
  }
}  // namespace pixeler::jme
