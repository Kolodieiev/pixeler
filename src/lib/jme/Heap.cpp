#include "Heap.h"

#include <algorithm>
#include <cstring>
#include <iterator>

#include "Diagnostics.h"
#include "config/config.hpp"
#include "defines.h"

namespace pixeler::jme
{
  static constexpr uint16_t SLAB_SIZES[5] = {16, 32, 48, 64, 128};
  static constexpr uint32_t SLAB_CHUNK_BYTES = 16384u;

  static uint8_t slabClassFor(uint32_t bytes)
  {
    if (bytes <= 16u)
      return 1;
    if (bytes <= 32u)
      return 2;
    if (bytes <= 48u)
      return 3;
    if (bytes <= 64u)
      return 4;
    if (bytes <= 128u)
      return 5;

    return 0;
  }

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
    {
      for (uint32_t i = 0; i < _high_water; ++i)
        if (_entries[i].data && !_entries[i].slab_class)
          free(_entries[i].data);
      std::destroy_n(_entries.get(), MAX_HEAP_ENTRIES);
    }
  }

  uint8_t* Heap::allocateSlab(uint8_t cls)
  {
    void*& head = _slab_free[cls - 1u];
    if (!head) [[unlikely]]
    {
      uint8_t* chunk = static_cast<uint8_t*>(ps_malloc(SLAB_CHUNK_BYTES));
      if (!chunk) [[unlikely]]
        return nullptr;

      _slab_chunks.emplace_back(chunk);
      const uint32_t block_size = SLAB_SIZES[cls - 1u];
      const uint32_t count = SLAB_CHUNK_BYTES / block_size;
      for (uint32_t i = count; i > 0; --i)
      {
        uint8_t* block = chunk + (i - 1u) * block_size;
        *reinterpret_cast<void**>(block) = head;
        head = block;
      }
    }

    void* block = head;
    head = *reinterpret_cast<void**>(block);
    return static_cast<uint8_t*>(block);
  }

  void Heap::freeSlab(uint8_t* ptr, uint8_t cls)
  {
    void*& head = _slab_free[cls - 1u];
    *reinterpret_cast<void**>(ptr) = head;
    head = ptr;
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
        path[++depth] = {reinterpret_cast<Slot*>(_entries[ref.bits].data), count};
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
    return reinterpret_cast<char16_t*>(_entries[ref.bits].data);
  }

  uint8_t* Heap::bytes(Slot ref, uint32_t& length)
  {
    if (!_entries || ref.kind != Kind::ARRAY || ref.bits >= MAX_HEAP_ENTRIES) [[unlikely]]
      return nullptr;

    const Entry& entry = _entries[ref.bits];
    if (entry.owner || entry.type != 'B') [[unlikely]]
      return nullptr;

    length = entry.length;
    return entry.data;
  }

  const uint32_t* Heap::integers(Slot ref, uint32_t& length) const
  {
    if (!_entries || ref.kind != Kind::ARRAY || ref.bits >= MAX_HEAP_ENTRIES) [[unlikely]]
      return nullptr;

    const Entry& entry = _entries[ref.bits];
    if (entry.owner || entry.type != 'I') [[unlikely]]
      return nullptr;

    length = entry.length;
    return reinterpret_cast<const uint32_t*>(entry.data);
  }

  uint32_t* Heap::integers(Slot ref, uint32_t& length)
  {
    if (!_entries || ref.kind != Kind::ARRAY || ref.bits >= MAX_HEAP_ENTRIES) [[unlikely]]
      return nullptr;

    const Entry& entry = _entries[ref.bits];
    if (entry.owner || entry.type != 'I') [[unlikely]]
      return nullptr;

    length = entry.length;
    return reinterpret_cast<uint32_t*>(entry.data);
  }

  Slot Heap::decodeString(std::string_view text, bool modified, bool literal)
  {
    uint32_t cache_index = 0;
    if (literal)
    {
      const uintptr_t hash = (reinterpret_cast<uintptr_t>(text.data()) >> 2) ^ text.size();
      cache_index = hash & (std::size(_literal_cache) - 1);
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
    auto* out = reinterpret_cast<char16_t*>(entry.data);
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
    return {reinterpret_cast<const char16_t*>(entry.data), entry.length};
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
        std::fill_n(entry.data, entry.length * sizeof(uint16_t), 0xff);
    }

    return ref;
  }

  ImageData Heap::image(Slot ref) const
  {
    if (!_entries || ref.kind != Kind::IMAGE || ref.bits >= MAX_HEAP_ENTRIES || _entries[ref.bits].type != 'P')
      return {};

    const Entry& entry = _entries[ref.bits];
    return {reinterpret_cast<uint16_t*>(entry.data), entry.width,
            static_cast<uint16_t>(entry.length / entry.width), entry.writable, entry.opaque};
  }

  Slot Heap::adoptBytes(Resource& resource)
  {
    return reserve('B', 1, resource.size, &resource);
  }

#if JME_DIAGNOSTICS_ENABLED
  void Heap::logDiagnostics()
  {
    _diagnostics.report(_used, _LIMIT_BYTES, MAX_HEAP_ENTRIES * sizeof(Entry));
  }
#endif

  Slot Heap::reserve(char type, uint8_t stride, uint32_t length, Resource* resource)
  {
    const uint32_t count = length ? length : 1;
    const uint32_t available = _LIMIT_BYTES - _used;
    const uint32_t capacity = stride == 1 ? available : stride == 2 ? available >> 1 :
                              stride == 4 ? available >> 2 : stride == 8 ? available >> 3 : available / stride;
    if (count > capacity) [[unlikely]]
    {
#if JME_DIAGNOSTICS_ENABLED
      ++_diagnostics.alloc_failed;
#endif
      return {};
    }

    if (!_entries)
    {
#if JME_DIAGNOSTICS_ENABLED
      const uint32_t table_started = diagnosticMicros();
#endif
      _entries.reset(static_cast<Entry*>(ps_malloc(MAX_HEAP_ENTRIES * sizeof(Entry))));
#if JME_DIAGNOSTICS_ENABLED
      _diagnostics.table_us += static_cast<uint32_t>(diagnosticMicros()) - table_started;
#endif
      if (!_entries) [[unlikely]]
      {
#if JME_DIAGNOSTICS_ENABLED
        ++_diagnostics.alloc_failed;
#endif
        return {};
      }

      std::uninitialized_value_construct_n(_entries.get(), MAX_HEAP_ENTRIES);
    }

    uint32_t i = MAX_HEAP_ENTRIES;
    bool from_free_list = false;
    if (_free_head)
    {
      i = _free_head - 1u;
      _free_head = _entries[i].next;
      _entries[i].next = 0;
      from_free_list = true;
    }
    else if (_high_water < MAX_HEAP_ENTRIES)
    {
      i = _high_water;
    }

    if (i < MAX_HEAP_ENTRIES)
    {
      Entry& array = _entries[i];
      const uint32_t bytes = count * stride;
      uint8_t cls = 0;
      if (resource)
      {
        array.data = resource->data.release();
      }
      else
      {
#if JME_DIAGNOSTICS_ENABLED
        const uint32_t alloc_started = diagnosticMicros();
#endif
        cls = slabClassFor(bytes);
        if (cls)
        {
          array.data = allocateSlab(cls);
          if (array.data && type != 'L')
            std::memset(array.data, 0, bytes);
        }
        if (!array.data)
        {
          cls = 0;
          // Масив посилань одразу повністю ініціалізує allocateSlots().
          array.data = static_cast<uint8_t*>(type == 'L' ? ps_malloc(bytes) : ps_calloc(count, stride));
        }
#if JME_DIAGNOSTICS_ENABLED
        const uint32_t elapsed = static_cast<uint32_t>(diagnosticMicros()) - alloc_started;
        ++_diagnostics.alloc_count;
        _diagnostics.small_count += bytes <= 64;
        _diagnostics.alloc_bytes += bytes;
        _diagnostics.alloc_us += elapsed;
        _diagnostics.alloc_max_us = std::max(_diagnostics.alloc_max_us, elapsed);
#endif
      }
      if (!array.data) [[unlikely]]
      {
        if (from_free_list)
        {
          array.next = _free_head;
          _free_head = static_cast<uint16_t>(i + 1u);
        }
#if JME_DIAGNOSTICS_ENABLED
        ++_diagnostics.alloc_failed;
#endif
        return {};
      }

      array.length = length;
      array.type = type;
      array.stride = stride;
      array.slab_class = cls;
      _used += bytes;
      if (i >= _high_water)
        _high_water = i + 1u;
      if (type == 'T')
        return {i, Kind::STRING};
      if (type == 'P')
        return {i, Kind::IMAGE};

      return {i, type == 'O' ? Kind::OBJECT : (type == 'G' ? Kind::PEN : Kind::ARRAY)};
    }

#if JME_DIAGNOSTICS_ENABLED
    ++_diagnostics.alloc_failed;
#endif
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

    return reinterpret_cast<GraphicsState*>(_entries[ref.bits].data);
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
      std::fill_n(reinterpret_cast<Slot*>(entry.data), count, Slot{0, Kind::NIL});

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
    return reinterpret_cast<Slot*>(entry.data);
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

      uint8_t* element = array.data + args[1].bits * 4;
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

      uint8_t* element = array.data + args[1].bits;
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
      uint8_t* element = array.data + args[1].bits * array.stride;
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

      Slot& value = reinterpret_cast<Slot*>(array.data)[args[1].bits];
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

    uint8_t* element = array.data + args[1].bits * array.stride;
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

    uint8_t* destination = dst.data + to * dst.stride;
    const uint8_t* source_data = src.data + from * src.stride;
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
        mark(&reinterpret_cast<const GraphicsState*>(entry.data)->buffer, 1);
      else
        mark(reinterpret_cast<const Slot*>(entry.data), entry.length);
    }

    uint32_t high_water = 0;
    _free_head = 0;
    for (uint32_t i = _high_water; i > 0; --i)
    {
      const uint32_t idx = i - 1u;
      Entry& array = _entries[idx];
      if (array.marked)
      {
        array.marked = false;
        if (!high_water)
          high_water = idx + 1u;
      }
      else
      {
        if (array.data)
        {
          _used -= (array.length ? array.length : 1) * array.stride;
#if JME_DIAGNOSTICS_ENABLED
          const uint32_t free_started = diagnosticMicros();
#endif
          if (array.slab_class)
            freeSlab(array.data, array.slab_class);
          else
            free(array.data);
          array = Entry{};
#if JME_DIAGNOSTICS_ENABLED
          _diagnostics.free_us += static_cast<uint32_t>(diagnosticMicros()) - free_started;
          ++_diagnostics.free_count;
#endif
        }
        if (high_water)
        {
          array.next = _free_head;
          _free_head = static_cast<uint16_t>(idx + 1u);
        }
      }
    }
    _high_water = high_water;
  }
}  // namespace pixeler::jme
