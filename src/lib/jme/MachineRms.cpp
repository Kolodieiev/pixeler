#include "config/config.hpp"

#if JME_ENABLED

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>

#include "Machine.h"
#include "config/config.hpp"
#include "manager/FileManager.h"
#include "manager/res/zlib/zlib.h"

namespace pixeler::jme
{
  static constexpr uint32_t MAX_NAME = 32;
  static constexpr uint32_t STORE_HEADER = 16 + MAX_NAME * 2;
  static constexpr uint32_t RECORD_HEADER = 8;
  static constexpr uint32_t NAME_MASK = 0x3f;
  static constexpr uint32_t AUTH_ANY = 0x100;
  static constexpr uint32_t AUTH_WRITE = 0x200;
  static constexpr std::string_view STORE_ERROR = "javax/microedition/rms/RecordStoreException";
  static constexpr std::string_view MISSING = "javax/microedition/rms/RecordStoreNotFoundException";
  static constexpr std::string_view FULL = "javax/microedition/rms/RecordStoreFullException";
  static constexpr std::string_view BAD_RANGE = "java/lang/ArrayIndexOutOfBoundsException";
  static constexpr std::string_view NULL_ARGUMENT = "java/lang/NullPointerException";

  // PRM1/PRM2, CRC32, vendor\0name\0, потім блоки [розмір, наступний ID, версія, довжина/права, UTF-16].
  // Після заголовка кожного блоку — записи [ID, довжина, байти] у порядку зростання ID.
  static uint32_t read32(const uint8_t* p)
  {
    return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<uint32_t>(p[3]) << 24);
  }

  static void write32(uint8_t* p, uint32_t value)
  {
    for (unsigned i = 0; i < 4; ++i)
      p[i] = value >> (8 * i);
  }

  static bool validStores(const Resource& file, uint32_t start)
  {
    const uint8_t* data = file.data.get();
    if (read32(data + 4) != crc32(0, data + 8, file.size - 8))
      return false;

    for (uint32_t pos = start; pos < file.size;)
    {
      const uint8_t* store = data + pos;
      if (file.size - pos < STORE_HEADER)
        return false;

      const uint32_t size = read32(store);
      const uint32_t next = read32(store + 4);
      const uint32_t metadata = read32(store + 12);
      const uint32_t length = metadata & NAME_MASK;
      const bool extended = !memcmp(data, "PRM2", 4);
      if (size < STORE_HEADER || size > file.size - pos || !next || next > INT32_MAX || !length || length > MAX_NAME ||
          (metadata & ~(NAME_MASK | (extended ? AUTH_ANY | AUTH_WRITE : 0u))) ||
          ((metadata & AUTH_WRITE) && !(metadata & AUTH_ANY)))
        return false;

      uint32_t last = 0;
      for (uint32_t offset = STORE_HEADER; offset < size;)
      {
        if (size - offset < RECORD_HEADER)
          return false;

        const uint32_t id = read32(store + offset);
        const uint32_t bytes = read32(store + offset + 4);
        if (id <= last || id >= next || bytes > size - offset - RECORD_HEADER)
          return false;

        last = id;
        offset += RECORD_HEADER + bytes;
      }
      pos += size;
    }
    return true;
  }

  bool Machine::loadStores()
  {
    Resource vendor;
    Resource name;
    if (!_fs.isMounted() || !_jar.property("MIDlet-Vendor", vendor) || !_jar.property("MIDlet-Name", name))
      return false;

    const auto fallback = _main.getName();
    const uint32_t length = name.size ? name.size : fallback.size();
    const uint32_t start = 8 + vendor.size + 1 + length + 1;
    Resource header;
    header.size = start;
    header.data.reset(static_cast<uint8_t*>(ps_calloc(start, 1)));
    if (!header.data)
      return false;

    uint8_t* data = header.data.get();
    memcpy(data, "PRM1", 4);
    if (vendor.size)
      memcpy(data + 8, vendor.data.get(), vendor.size);

    if (name.size)
      memcpy(data + 9 + vendor.size, name.data.get(), length);
    else
      memcpy(data + 9 + vendor.size, fallback.data(), length);

    vendor.data.reset();
    name.data.reset();
    const uint32_t key = crc32(0, data + 8, start - 8);
    snprintf(_stores_path, sizeof(_stores_path), "/.data/jme/%08x.rms", static_cast<unsigned>(key));
    _stores_saved = _fs.existsSilently(_stores_path);
    if (_stores_saved)
    {
      const size_t size = _fs.getFileSize(_stores_path);
      if (size < start || size > MAX_RMS_BYTES)
        return false;

      Resource file;
      file.size = size;
      file.data.reset(static_cast<uint8_t*>(ps_malloc(size)));
      if (!file.data || _fs.readFile(_stores_path, file.data.get(), size) != size ||
          (memcmp(file.data.get(), "PRM1", 4) && memcmp(file.data.get(), "PRM2", 4)) ||
          memcmp(file.data.get() + 8, data + 8, start - 8) ||
          !validStores(file, start))
        return false;

      _stores = std::move(file);
    }
    else
    {
      _stores = std::move(header);
    }
    _stores_start = start;
    return true;
  }

  bool Machine::saveStores(Resource& next)
  {
    if (!_stores_saved && ((!_fs.dirExistSilently("/.data") && !_fs.createDir("/.data")) || (!_fs.dirExistSilently("/.data/jme") && !_fs.createDir("/.data/jme"))))
      return false;

    char temp[sizeof(_stores_path) + 4];
    snprintf(temp, sizeof(temp), "%s.tmp", _stores_path);
    write32(next.data.get() + 4, crc32(0, next.data.get() + 8, next.size - 8));
    const bool written = _fs.writeFileExact(temp, next.data.get(), next.size);
    if (!written || !_fs.rename(temp, _stores_path, _stores_saved)) [[unlikely]]
    {
      log_e("JME: не вдалося %s RMS %s (файл існує: %d)", written ? "перейменувати" : "записати", _stores_path, _stores_saved);
      if (_fs.fileExistSilently(temp) && !_fs.rmFile(temp)) [[unlikely]]
        log_e("JME: не вдалося видалити %s", temp);

      return false;
    }

    _stores = std::move(next);
    _stores_saved = true;
    return true;
  }

  void Machine::selectStores(uint32_t index)
  {
    if (index == _rms_active)
      return;

    RmsSuite& previous = *_rms_suites[_rms_active];
    previous.stores = std::move(_stores);
    previous.start = _stores_start;
    std::copy(std::begin(_stores_path), std::end(_stores_path), std::begin(previous.path));
    previous.saved = _stores_saved;

    RmsSuite& next = *_rms_suites[index];
    _stores = std::move(next.stores);
    _stores_start = next.start;
    std::copy(std::begin(next.path), std::end(next.path), std::begin(_stores_path));
    _stores_saved = next.saved;
    _rms_active = index;
  }

  bool Machine::loadForeignStores(Slot vendor, Slot suite, uint32_t& index, bool& missing)
  {
    const auto encode = [](std::u16string_view text, String& result)
    {
      for (size_t i = 0; i < text.size(); ++i)
      {
        uint32_t ch = text[i];
        if (!ch)
          return false;
        if (ch >= 0xd800 && ch <= 0xdbff)
        {
          if (i + 1 >= text.size() || text[i + 1] < 0xdc00 || text[i + 1] > 0xdfff)
            return false;
          ch = 0x10000 + ((ch - 0xd800) << 10) + (text[++i] - 0xdc00);
        }
        else if (ch >= 0xdc00 && ch <= 0xdfff)
          return false;

        char bytes[4];
        uint8_t count;
        if (ch < 0x80)
        {
          bytes[0] = ch;
          count = 1;
        }
        else if (ch < 0x800)
        {
          bytes[0] = 0xc0 | (ch >> 6);
          bytes[1] = 0x80 | (ch & 0x3f);
          count = 2;
        }
        else if (ch < 0x10000)
        {
          bytes[0] = 0xe0 | (ch >> 12);
          bytes[1] = 0x80 | ((ch >> 6) & 0x3f);
          bytes[2] = 0x80 | (ch & 0x3f);
          count = 3;
        }
        else
        {
          bytes[0] = 0xf0 | (ch >> 18);
          bytes[1] = 0x80 | ((ch >> 12) & 0x3f);
          bytes[2] = 0x80 | ((ch >> 6) & 0x3f);
          bytes[3] = 0x80 | (ch & 0x3f);
          count = 4;
        }
        if (!result.concat(bytes, count))
          return false;
      }
      return true;
    };

    String vendor_name;
    String suite_name;
    if (!encode(_heap.stringValue(vendor), vendor_name) || !encode(_heap.stringValue(suite), suite_name)) [[unlikely]]
      return false;

    const uint32_t start = 8 + vendor_name.length() + 1 + suite_name.length() + 1;
    if (start > MAX_RMS_BYTES) [[unlikely]]
      return false;

    Resource header;
    header.size = start;
    header.data.reset(static_cast<uint8_t*>(ps_calloc(start, 1)));
    if (!header.data) [[unlikely]]
      return false;

    memcpy(header.data.get() + 8, vendor_name.c_str(), vendor_name.length());
    memcpy(header.data.get() + 9 + vendor_name.length(), suite_name.c_str(), suite_name.length());
    for (uint32_t i = 0; i < _rms_suites.size(); ++i)
    {
      const Resource& existing = i == _rms_active ? _stores : _rms_suites[i]->stores;
      const uint32_t existing_start = i == _rms_active ? _stores_start : _rms_suites[i]->start;
      if (existing_start == start && !memcmp(existing.data.get() + 8, header.data.get() + 8, start - 8))
      {
        index = i;
        missing = false;
        return true;
      }
    }

    auto entry = std::make_unique<RmsSuite>();
    const uint32_t key = crc32(0, header.data.get() + 8, start - 8);
    snprintf(entry->path, sizeof(entry->path), "/.data/jme/%08x.rms", static_cast<unsigned>(key));
    if (!_fs.existsSilently(entry->path))
    {
      missing = true;
      return true;
    }

    const size_t size = _fs.getFileSize(entry->path);
    if (size < start || size > MAX_RMS_BYTES) [[unlikely]]
      return false;

    entry->stores.size = size;
    entry->stores.data.reset(static_cast<uint8_t*>(ps_malloc(size)));
    const uint8_t* data = entry->stores.data.get();
    if (!data || _fs.readFile(entry->path, entry->stores.data.get(), size) != size ||
        (memcmp(data, "PRM1", 4) && memcmp(data, "PRM2", 4)) ||
        memcmp(data + 8, header.data.get() + 8, start - 8) || !validStores(entry->stores, start)) [[unlikely]]
      return false;

    entry->start = start;
    entry->saved = true;
    index = _rms_suites.size();
    _rms_suites.push_back(std::move(entry));
    missing = false;
    return true;
  }

  static Resource replaceRange(const Resource& file, uint32_t pos, uint32_t removed, uint32_t added)
  {
    Resource next;
    next.size = file.size - removed + added;
    next.data.reset(static_cast<uint8_t*>(ps_malloc(next.size)));
    if (next.data)
    {
      memcpy(next.data.get(), file.data.get(), pos);
      memcpy(next.data.get() + pos + added, file.data.get() + pos + removed, file.size - pos - removed);
    }
    return next;
  }

  bool Machine::rebuildRecordEnumeration(Slot enumeration, uint32_t pos, bool preserve)
  {
    Slot* state = _heap.field(enumeration, 0);
    if (!state) [[unlikely]]
      return false;

    uint32_t old_count = 0;
    const uint32_t* old_ids = _heap.integers(state[1], old_count);
    const uint32_t old_index = state[2].bits;
    const bool positioned = preserve && old_ids && old_index < old_count;
    const uint32_t old_id = positioned ? old_ids[old_index] : 0;
    const uint8_t* data = _stores.data.get();
    const uint32_t end = pos + read32(data + pos);
    uint32_t count = 0;
    for (uint32_t record = pos + STORE_HEADER; record < end; record += RECORD_HEADER + read32(data + record + 4))
      ++count;

    const Slot ids = allocate(count, 10);
    uint32_t capacity = 0;
    uint32_t* values = _heap.integers(ids, capacity);
    if (!values || capacity != count) [[unlikely]]
      return false;

    uint32_t index = 0;
    uint32_t cursor = UINT32_MAX;
    for (uint32_t record = pos + STORE_HEADER; record < end; record += RECORD_HEADER + read32(data + record + 4))
    {
      const uint32_t id = read32(data + record);
      values[index] = id;
      if (positioned && id <= old_id)
        cursor = index;
      ++index;
    }
    state[1] = ids;
    state[2] = {cursor, Kind::INT};
    state[4] = {read32(data + pos + 8), Kind::INT};
    return true;
  }

  bool Machine::recordEnumerationOp(MemberRef method, uint16_t count)
  {
    const auto name = method.name;
    const auto signature = method.descriptor;
    Slot* args = _slots.get() + _top - count;
    Slot* state = _heap.field(args[0], 0);
    if (!state) [[unlikely]]
      return false;
    if (state[0].kind == Kind::NIL) [[unlikely]]
      return raiseException("java/lang/IllegalStateException");

    const auto finish = [&](Slot value = {})
    {
      _top -= count;
      if (value.kind != Kind::EMPTY)
        _slots[_top++] = value;
      return true;
    };
    if (name == "destroy" && signature == "()V")
    {
      state[0] = {0, Kind::NIL};
      state[1] = {0, Kind::NIL};
      return finish();
    }

    const Slot* store = _heap.field(state[0], 0);
    if (!store || store[1].kind != Kind::INT || !store[1].bits)
    {
      if ((name == "hasNextElement" || name == "hasPreviousElement") && signature == "()Z")
        return finish({0, Kind::INT});
      return raiseException("javax/microedition/rms/RecordStoreNotOpenException");
    }
    if (store[2].kind != Kind::INT || store[2].bits >= _rms_suites.size()) [[unlikely]]
      return false;

    selectStores(store[2].bits);
    const uint8_t* data = _stores.data.get();
    const auto store_name = _heap.stringValue(store[0]);
    uint32_t pos = _stores_start;
    while (pos < _stores.size && ((read32(data + pos + 12) & NAME_MASK) != store_name.size() || memcmp(data + pos + 16, store_name.data(), store_name.size() * 2)))
      pos += read32(data + pos);
    if (pos == _stores.size) [[unlikely]]
      return raiseException("javax/microedition/rms/RecordStoreNotOpenException");

    if (state[3].bits && state[4].bits != read32(data + pos + 8) &&
        !rebuildRecordEnumeration(args[0], pos, true)) [[unlikely]]
      return raiseException("java/lang/OutOfMemoryError");

    if (name == "rebuild" && signature == "()V")
    {
      if (!rebuildRecordEnumeration(args[0], pos, false)) [[unlikely]]
        return raiseException("java/lang/OutOfMemoryError");
      return finish();
    }
    if (name == "keepUpdated" && signature == "(Z)V")
    {
      if (args[1].bits && !state[3].bits && !rebuildRecordEnumeration(args[0], pos, false)) [[unlikely]]
        return raiseException("java/lang/OutOfMemoryError");
      state[3] = {args[1].bits != 0, Kind::INT};
      return finish();
    }
    if (name == "isKeptUpdated" && signature == "()Z")
      return finish(state[3]);
    if (name == "reset" && signature == "()V")
    {
      state[2] = {UINT32_MAX, Kind::INT};
      return finish();
    }

    uint32_t total = 0;
    const uint32_t* ids = _heap.integers(state[1], total);
    if (!ids || state[2].kind != Kind::INT || (state[2].bits != UINT32_MAX && state[2].bits >= total)) [[unlikely]]
      return false;
    if (name == "numRecords" && signature == "()I")
      return finish({total, Kind::INT});

    const uint32_t current = state[2].bits;
    const bool has_next = current == UINT32_MAX ? total != 0 : current + 1 < total;
    const bool has_previous = current == UINT32_MAX ? total != 0 : current > 0;
    if (name == "hasNextElement" && signature == "()Z")
      return finish({has_next, Kind::INT});
    if (name == "hasPreviousElement" && signature == "()Z")
      return finish({has_previous, Kind::INT});

    const bool next = name == "nextRecord" || name == "nextRecordId";
    const bool previous = name == "previousRecord" || name == "previousRecordId";
    const bool id_only = name == "nextRecordId" || name == "previousRecordId";
    if ((!next && !previous) || signature != (id_only ? "()I" : "()[B")) [[unlikely]]
      return false;
    if (!(next ? has_next : has_previous))
      return raiseException("javax/microedition/rms/InvalidRecordIDException");

    const uint32_t index = current == UINT32_MAX ? (next ? 0 : total - 1) : (next ? current + 1 : current - 1);
    const uint32_t id = ids[index];
    state[2].bits = index;
    if (id_only)
      return finish({id, Kind::INT});

    const uint32_t end = pos + read32(data + pos);
    uint32_t record = pos + STORE_HEADER;
    while (record < end && read32(data + record) < id)
      record += RECORD_HEADER + read32(data + record + 4);
    if (record == end || read32(data + record) != id)
      return raiseException("javax/microedition/rms/InvalidRecordIDException");

    const uint32_t length = read32(data + record + 4);
    if (!length)
      return finish({0, Kind::NIL});
    const Slot result = allocate(length, 8);
    uint32_t capacity = 0;
    uint8_t* bytes = _heap.bytes(result, capacity);
    if (!bytes) [[unlikely]]
      return raiseException("java/lang/OutOfMemoryError");
    memcpy(bytes, data + record + RECORD_HEADER, length);
    return finish(result);
  }

  bool Machine::recordStoreOp(MemberRef method, uint16_t count)
  {
    const auto [owner, name, signature] = method;
    const Slot* args = _slots.get() + _top - count;
    const auto finish = [&](Slot value = {})
    {
      _top -= count;
      if (value.kind != Kind::EMPTY)
        _slots[_top++] = value;

      return true;
    };
    if (_rms_suites.empty())
    {
      if (!loadStores()) [[unlikely]]
      {
        log_e("JME: не вдалося прочитати або перевірити RMS");
        return raiseException(STORE_ERROR);
      }
      _rms_suites.push_back(std::make_unique<RmsSuite>());
    }

    const bool open = name == "openRecordStore";
    const bool remove = name == "deleteRecordStore";
    const bool named_suite = open && signature == "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)Ljavax/microedition/rms/RecordStore;";
    const bool shared_open = open && signature == "(Ljava/lang/String;ZIZ)Ljavax/microedition/rms/RecordStore;";
    if ((open && !named_suite && !shared_open && signature != "(Ljava/lang/String;Z)Ljavax/microedition/rms/RecordStore;") ||
        (remove && signature != "(Ljava/lang/String;)V")) [[unlikely]]
      return false;

    if (open || remove)
    {
      if (args[0].kind != Kind::STRING) [[unlikely]]
        return raiseException(NULL_ARGUMENT);
      const auto store_name = _heap.stringValue(args[0]);
      if (store_name.empty() || store_name.size() > MAX_NAME) [[unlikely]]
        return raiseException("java/lang/IllegalArgumentException");
      if (shared_open && args[2].bits > 1) [[unlikely]]
        return raiseException("java/lang/IllegalArgumentException");
    }

    uint32_t suite_index = 0;
    if (named_suite)
    {
      if (args[1].kind == Kind::NIL || args[2].kind == Kind::NIL) [[unlikely]]
        return raiseException(NULL_ARGUMENT);
      if (args[1].kind != Kind::STRING || args[2].kind != Kind::STRING) [[unlikely]]
        return false;

      bool missing = false;
      if (!loadForeignStores(args[1], args[2], suite_index, missing)) [[unlikely]]
        return raiseException(STORE_ERROR);
      if (missing)
        return raiseException(MISSING);
    }
    else if (!open && !remove && name != "listRecordStores")
    {
      const Slot* fields = _heap.field(args[0], 0);
      if (!fields || !fields[1].bits)
        return raiseException("javax/microedition/rms/RecordStoreNotOpenException");
      if (fields[2].kind != Kind::INT || fields[2].bits >= _rms_suites.size()) [[unlikely]]
        return false;

      suite_index = fields[2].bits;
    }
    selectStores(suite_index);
    const uint8_t* data = _stores.data.get();
    if (name == "listRecordStores")
    {
      if (signature != "()[Ljava/lang/String;")
        return false;

      uint32_t total = 0;
      for (uint32_t pos = _stores_start; pos < _stores.size; pos += read32(data + pos))
        ++total;

      if (!total)
        return finish({0, Kind::NIL});

      Slot list = _heap.allocateSlots(nullptr, "java/lang/String", total);
      if (list.kind == Kind::EMPTY)
      {
        collect();
        list = _heap.allocateSlots(nullptr, "java/lang/String", total);
        if (list.kind == Kind::EMPTY)
          return false;
      }

      // Масив і вже заповнені елементи мають пережити GC під час allocate().
      _slots[_top++] = list;
      uint32_t index = 0;
      for (uint32_t pos = _stores_start; pos < _stores.size; pos += read32(data + pos))
      {
        uint32_t length = read32(data + pos + 12) & NAME_MASK;
        const Slot text = allocate(length);
        if (text.kind == Kind::EMPTY)
          return false;

        char16_t* chars = _heap.chars(text, length);
        memcpy(chars, data + pos + 16, length * 2);
        Slot item[] = {list, {index++, Kind::INT}, text};
        if (!_heap.access(0x53, item, 3))
          return false;
      }
      return true;
    }

    Slot* fields = nullptr;
    if (!open && !remove)
    {
      fields = _heap.field(args[0], 0);
      if (!fields || !fields[1].bits)
        return raiseException("javax/microedition/rms/RecordStoreNotOpenException");

      if (name == "closeRecordStore" && signature == "()V")
      {
        if (!--fields[1].bits)
        {
          const auto entry = std::find_if(_open_stores.begin(), _open_stores.end(),
                                          [&](Slot ref)
                                          { return ref.bits == args[0].bits; });
          if (entry == _open_stores.end())
            return false;

          _open_stores.erase(entry);
        }
        return finish();
      }
      if (name == "getName" && signature == "()Ljava/lang/String;")
        return finish(fields[0]);
    }

    const Slot key = fields ? fields[0] : args[0];
    if (key.kind != Kind::STRING)
      return raiseException(NULL_ARGUMENT);

    const auto text = _heap.stringValue(key);
    if (text.empty() || text.size() > MAX_NAME)
      return raiseException("java/lang/IllegalArgumentException");

    if (open || remove)
    {
      for (const Slot ref : _open_stores)
      {
        Slot* active = _heap.field(ref, 0);
        if (active[2].bits != suite_index || _heap.stringValue(active[0]) != text)
          continue;
        if (remove || active[1].bits == INT32_MAX)
          return raiseException(STORE_ERROR);

        ++active[1].bits;
        return finish(ref);
      }
    }

    uint32_t pos = _stores_start;
    while (pos < _stores.size && ((read32(data + pos + 12) & NAME_MASK) != text.size() || memcmp(data + pos + 16, text.data(), text.size() * 2)))
      pos += read32(data + pos);

    if (pos == _stores.size && (!open || named_suite || !args[1].bits))
      return raiseException(MISSING);

    if (pos < _stores.size && suite_index && !(read32(data + pos + 12) & AUTH_ANY))
      return raiseException("java/lang/SecurityException");
    if (open)
    {
      const LoadedClass* type = resolve(owner);
      if (!type)
        return false;

      const Slot ref = createObject(*type);
      fields = _heap.field(ref, 0);
      if (!fields)
        return false;

      if (pos == _stores.size)
      {
        if (MAX_RMS_BYTES - pos < STORE_HEADER)
          return raiseException(FULL);

        Resource next = replaceRange(_stores, pos, 0, STORE_HEADER);
        if (!next.data)
          return false;

        uint8_t* store = next.data.get() + pos;
        memset(store, 0, STORE_HEADER);
        write32(store, STORE_HEADER);
        write32(store + 4, 1);
        const uint32_t flags = shared_open && args[2].bits ? AUTH_ANY | (args[3].bits ? AUTH_WRITE : 0u) : 0u;
        if (flags)
          memcpy(next.data.get(), "PRM2", 4);
        write32(store + 12, text.size() | flags);
        memcpy(store + 16, text.data(), text.size() * 2);
        if (!saveStores(next))
          return raiseException(STORE_ERROR);
      }

      fields[0] = key;
      fields[1] = {1, Kind::INT};
      fields[2] = {suite_index, Kind::INT};
      _open_stores.push_back(ref);
      return finish(ref);
    }

    if (name == "enumerateRecords" &&
        signature == "(Ljavax/microedition/rms/RecordFilter;Ljavax/microedition/rms/RecordComparator;Z)Ljavax/microedition/rms/RecordEnumeration;")
    {
      if (args[1].kind != Kind::NIL || args[2].kind != Kind::NIL) [[unlikely]]
      {
        log_e("JME: RecordEnumeration: фільтр і компаратор ще не підтримуються");
        return raiseException("java/lang/UnsupportedOperationException");
      }

      const LoadedClass* type = resolve("pixeler/jme/RecordEnumeration");
      if (!type) [[unlikely]]
        return false;
      const Slot enumeration = createObject(*type);
      Slot* state = _heap.field(enumeration, 0);
      if (!state) [[unlikely]]
        return raiseException("java/lang/OutOfMemoryError");

      const Slot store = args[0];
      const bool keep_updated = args[3].bits != 0;
      _slots[_top - count + 1] = enumeration;
      state[0] = store;
      state[1] = {0, Kind::NIL};
      state[2] = {UINT32_MAX, Kind::INT};
      state[3] = {keep_updated, Kind::INT};
      state[4] = {0, Kind::INT};
      if (!rebuildRecordEnumeration(enumeration, pos, false)) [[unlikely]]
        return raiseException("java/lang/OutOfMemoryError");
      return finish(enumeration);
    }

    const uint32_t size = read32(data + pos);
    if (remove)
    {
      Resource next = replaceRange(_stores, pos, size, 0);
      if (!next.data)
        return false;

      return saveStores(next) ? finish() : raiseException(STORE_ERROR);
    }

    if (name == "setMode" && signature == "(IZ)V")
    {
      if (suite_index)
        return raiseException("java/lang/SecurityException");
      if (args[1].bits > 1) [[unlikely]]
        return raiseException("java/lang/IllegalArgumentException");

      const uint32_t flags = args[1].bits ? AUTH_ANY | (args[2].bits ? AUTH_WRITE : 0u) : 0u;
      const uint32_t metadata = read32(data + pos + 12);
      if ((metadata & (AUTH_ANY | AUTH_WRITE)) == flags)
        return finish();

      Resource next = replaceRange(_stores, 0, 0, 0);
      if (!next.data) [[unlikely]]
        return raiseException("java/lang/OutOfMemoryError");

      memcpy(next.data.get(), "PRM2", 4);
      write32(next.data.get() + pos + 12, (metadata & NAME_MASK) | flags);
      return saveStores(next) ? finish() : raiseException(STORE_ERROR);
    }

    const uint32_t next_id = read32(data + pos + 4);
    const uint32_t version = read32(data + pos + 8);
    if (signature == "()I")
    {
      if (name == "getSize")
        return finish({size, Kind::INT});
      if (name == "getSizeAvailable")
        return finish({MAX_RMS_BYTES - _stores.size, Kind::INT});
      if (name == "getNextRecordID")
        return finish({next_id, Kind::INT});
      if (name == "getVersion")
        return finish({version, Kind::INT});
      if (name != "getNumRecords")
        return false;

      uint32_t total = 0;
      for (uint32_t i = pos + STORE_HEADER; i < pos + size; i += RECORD_HEADER + read32(data + i + 4))
        ++total;

      return finish({total, Kind::INT});
    }

    const bool add = name == "addRecord" && signature == "([BII)I";
    const bool set = name == "setRecord" && signature == "(I[BII)V";
    const bool erase = name == "deleteRecord" && signature == "(I)V";
    const bool get = name == "getRecord" && signature == "(I)[B";
    const bool copy = name == "getRecord" && signature == "(I[BI)I";
    const bool measure = name == "getRecordSize" && signature == "(I)I";
    if (!add && !set && !erase && !get && !copy && !measure)
      return false;
    if (suite_index && (add || set || erase) && !(read32(data + pos + 12) & AUTH_WRITE))
      return raiseException("java/lang/SecurityException");

    const uint32_t id = add ? next_id : args[1].bits;
    uint32_t record = pos + size;
    if (!add)
    {
      record = pos + STORE_HEADER;
      while (record < pos + size && read32(data + record) < id)
        record += RECORD_HEADER + read32(data + record + 4);

      if (record == pos + size || read32(data + record) != id)
        return raiseException("javax/microedition/rms/InvalidRecordIDException");
    }

    const uint32_t length = add ? 0 : read32(data + record + 4);
    if (measure)
      return finish({length, Kind::INT});
    if (get || copy)
    {
      if (get && !length)
        return finish({0, Kind::NIL});

      const Slot target = get ? allocate(length, 8) : args[2];
      if (target.kind == Kind::EMPTY)
        return false;

      uint32_t capacity = 0;
      uint8_t* bytes = _heap.bytes(target, capacity);
      const uint32_t offset = get ? 0 : args[3].bits;
      if (!bytes)
        return raiseException(NULL_ARGUMENT);
      if (offset > capacity || length > capacity - offset)
        return raiseException(BAD_RANGE);

      memcpy(bytes + offset, data + record + RECORD_HEADER, length);
      return finish(get ? target : Slot{length, Kind::INT});
    }

    const uint8_t* source = nullptr;
    uint32_t bytes = 0;
    if (!erase)
    {
      const Slot* input = args + (add ? 1 : 2);
      const uint32_t offset = input[1].bits;
      bytes = input[2].bits;
      uint32_t capacity = 0;
      source = _heap.bytes(input[0], capacity);
      if (!source && bytes)
        return raiseException(NULL_ARGUMENT);
      if (offset > capacity || bytes > capacity - offset)
        return raiseException(BAD_RANGE);
      if (bytes)
        source += offset;
    }

    const uint32_t removed = add ? 0 : RECORD_HEADER + length;
    const uint32_t added = erase ? 0 : RECORD_HEADER + bytes;
    if ((add && id == INT32_MAX) || added > MAX_RMS_BYTES - _stores.size + removed)
      return raiseException(FULL);

    Resource next = replaceRange(_stores, record, removed, added);
    if (!next.data)
      return false;

    uint8_t* store = next.data.get() + pos;
    write32(store, size - removed + added);
    write32(store + 4, next_id + add);
    write32(store + 8, version + 1);
    if (!erase)
    {
      uint8_t* dest = next.data.get() + record;
      write32(dest, id);
      write32(dest + 4, bytes);
      if (bytes)
        memcpy(dest + RECORD_HEADER, source, bytes);
    }
    if (!saveStores(next))
      return raiseException(STORE_ERROR);

    return finish(add ? Slot{id, Kind::INT} : Slot{});
  }
}  // namespace pixeler::jme

#endif  // JME_ENABLED
