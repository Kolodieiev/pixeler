#include "config/config.hpp"

#if JME_ENABLED

#include "ClassFile.h"

#include <cstring>

#include "config/config.hpp"
#include "defines.h"

namespace pixeler::jme
{
  bool ClassFile::loadFrom(const JarArchive& jar, std::string_view name)
  {
    if (name.empty() || name.size() > UINT16_MAX || name.find('\0') != name.npos)
      return false;

    String filename;
    if (!filename.concat(name.data(), name.size()) || !filename.concat(".class"))
      return false;

    Resource file = jar.read(filename.c_str(), MAX_CLASS_SIZE);
    filename.remove(name.size());
#if JME_DIAGNOSTICS_ENABLED
    _allocation_stats = &jar.allocationDiagnostics();
#endif
    const bool result = load(std::move(file), filename.c_str());
#if JME_DIAGNOSTICS_ENABLED
    _allocation_stats = nullptr;
#endif
    return result;
  }

  static uint16_t big16(const uint8_t* p)
  {
    return (p[0] << 8) | p[1];
  }

  static uint32_t big32(const uint8_t* p)
  {
    return (static_cast<uint32_t>(big16(p)) << 16) | big16(p + 2);
  }

  static bool skipAttributes(const uint8_t*& pos, const uint8_t* end)
  {
    if (end - pos < 2)
      return false;

    const uint16_t count = big16(pos);
    pos += 2;
    for (uint32_t i = 0; i < count; ++i)
    {
      if (end - pos < 6)
        return false;

      const uint32_t size = big32(pos + 2);
      pos += 6;
      if (size > static_cast<uint32_t>(end - pos))
        return false;

      pos += size;
    }

    return true;
  }

  const uint8_t* ClassFile::constant(uint16_t index, uint8_t tag) const
  {
    if (!_pool || !index || index >= _count || !_pool[index])
      return nullptr;

    const uint8_t* entry = _file.data.get() + _pool[index];
    return *entry == tag ? entry + 1 : nullptr;
  }

  std::string_view ClassFile::utf8(uint16_t index) const
  {
    const uint8_t* p = constant(index, 1);
    if (!p)
      return {};

    return {reinterpret_cast<const char*>(p + 2), big16(p)};
  }

  std::string_view ClassFile::className(uint16_t index) const
  {
    const uint8_t* p = constant(index, 7);
    return p ? utf8(big16(p)) : std::string_view{};
  }

  std::string_view ClassFile::getName() const
  {
    return className(_self);
  }

  std::string_view ClassFile::getParent() const
  {
    return className(_parent);
  }

  bool ClassFile::implements(std::string_view name) const
  {
    if (!_file.data)
      return false;

    const uint8_t* table = _file.data.get() + _header + 6;
    const uint16_t count = big16(table);
    for (uint16_t i = 0; i < count; ++i)
      if (className(big16(table + 2 + 2 * i)) == name)
        return true;

    return false;
  }

  bool ClassFile::isConcrete() const
  {
    return _file.data && !(big16(_file.data.get() + _header) & 0x0600);
  }

  MemberRef ClassFile::memberRef(uint16_t index, uint8_t opcode) const
  {
    const uint8_t* member = constant(index, opcode <= 0xb5 ? 9 : (opcode == 0xb9 ? 11 : 10));
    if (!member)
      return {};

    const uint8_t* signature = constant(big16(member + 2), 12);
    if (!signature)
      return {};

    return {className(big16(member)), utf8(big16(signature)), utf8(big16(signature + 2))};
  }

  uint16_t ClassFile::fieldCount() const
  {
    return _field_count;
  }

  FieldInfo ClassFile::fieldAt(uint16_t index) const
  {
    if (!_fields || index >= _field_count)
      return {};

    const uint8_t* pos = _file.data.get() + _fields[index];
    FieldInfo info{utf8(big16(pos + 2)), utf8(big16(pos + 4)), big16(pos), 0};
    const uint16_t count = big16(pos + 6);
    pos += 8;
    for (uint16_t i = 0; i < count; ++i)
    {
      const uint32_t length = big32(pos + 2);
      if (utf8(big16(pos)) == "ConstantValue")
      {
        if (length != 2 || info.constant || !big16(pos + 6))
          return {};

        info.constant = big16(pos + 6);
      }
      pos += 6 + length;
    }

    return info;
  }

  bool ClassFile::readInteger(uint16_t index, uint32_t& value) const
  {
    const uint8_t* p = constant(index, 3);
    if (!p)
      return false;

    value = big32(p);
    return true;
  }

  bool ClassFile::readFloat(uint16_t index, uint32_t& value) const
  {
    const uint8_t* p = constant(index, 4);
    if (!p)
      return false;

    value = big32(p);
    return true;
  }

  char ClassFile::readWide(uint16_t index, uint32_t& high, uint32_t& low) const
  {
    const uint8_t* p = constant(index, 5);
    const char type = p ? 'J' : 'D';
    if (!p)
      p = constant(index, 6);
    if (!p)
      return 0;

    high = big32(p);
    low = big32(p + 4);
    return type;
  }

  std::string_view ClassFile::stringLiteral(uint16_t index) const
  {
    const uint8_t* p = constant(index, 8);
    const auto text = p ? utf8(big16(p)) : std::string_view{};
    if (!text.data()) [[unlikely]]
    {
      const unsigned tag = _pool && index && index < _count && _pool[index] ? _file.data.get()[_pool[index]] : 0;
      log_e("JME: некоректна або непідтримувана константа #%u, tag=%u", index, tag);
    }

    return text;
  }

  bool ClassFile::load(Resource resource, const char* name)
  {
#if JME_DIAGNOSTICS_ENABLED
    Diagnostics::Allocations* stats = _allocation_stats;
#endif
    *this = ClassFile{};
#if JME_DIAGNOSTICS_ENABLED
    _allocation_stats = stats;
#endif
    if (!resource.data || resource.size < 10 || !name || !*name)
      return false;

    _file = std::move(resource);
    if (parse(name))
      return true;

    *this = ClassFile{};
    return false;
  }

  bool ClassFile::parse(const char* name)
  {
    const uint8_t* data = _file.data.get();
    const uint8_t* end = data + _file.size;
    const uint16_t version = big16(data + 6);
    _count = big16(data + 8);
    if (big32(data) != 0xcafebabe)
      return false;

    if (version < 45 || version > 48) [[unlikely]]
    {
      log_e("JME: %s має версію ClassFile %u, підтримуються 45–48", name, version);
      return false;
    }

    if (_count < 2 ||
        3u * (_count - 1u) > _file.size - 10)
      return false;

#if JME_DIAGNOSTICS_ENABLED
    if (_allocation_stats)
      _pool.reset(static_cast<uint32_t*>(trackAllocation(*_allocation_stats, Diagnostics::AllocationKind::CLASS_METADATA,
                                                         _count * sizeof(uint32_t), [&] { return ps_malloc(_count * sizeof(uint32_t)); })));
    else
#endif
      _pool.reset(static_cast<uint32_t*>(ps_malloc(_count * sizeof(uint32_t))));
    if (!_pool)
      return false;

    const uint8_t* pos = data + 10;
    for (uint32_t i = 1; i < _count; ++i)
    {
      if (end - pos < 3)
        return false;

      _pool[i] = static_cast<uint32_t>(pos - data);
      uint32_t size;
      switch (*pos)
      {
        case 1:  // Utf8
          size = 3u + big16(pos + 1);
          break;
        case 7:  // Class
        case 8:  // String
          size = 3;
          break;
        case 3:   // Integer
        case 4:   // Float
        case 9:   // Fieldref
        case 10:  // Methodref
        case 11:  // InterfaceMethodref
        case 12:  // NameAndType
          size = 5;
          break;
        case 5:  // Long
        case 6:  // Double
          if (++i >= _count)
            return false;

          _pool[i] = 0;
          size = 9;
          break;
        default:
          return false;
      }

      if (size > static_cast<uint32_t>(end - pos))
        return false;

      pos += size;
    }

    if (end - pos < 8)
      return false;

    _header = static_cast<uint32_t>(pos - data);
    _self = big16(pos + 2);
    _parent = big16(pos + 4);
    if (getName() != name || (_parent && getParent().empty()))
      return false;

    const uint32_t interfaces = 2u * big16(pos + 6);
    pos += 8;
    if (interfaces > static_cast<uint32_t>(end - pos))
      return false;

    for (uint32_t i = 0; i < interfaces; i += 2)
      if (className(big16(pos + i)).empty())
        return false;

    pos += interfaces;
    for (uint32_t section = 0; section < 2; ++section)
    {
      if (end - pos < 2)
        return false;

      if (section == 1)
        _methods = static_cast<uint32_t>(pos - data);

      const uint16_t count = big16(pos);
      pos += 2;
      if (!section && count)
      {
        if (count > (end - pos) / 8)
          return false;

        _field_count = count;
#if JME_DIAGNOSTICS_ENABLED
        if (_allocation_stats)
          _fields.reset(static_cast<uint32_t*>(trackAllocation(*_allocation_stats, Diagnostics::AllocationKind::CLASS_METADATA,
                                                               count * sizeof(uint32_t), [=] { return ps_malloc(count * sizeof(uint32_t)); })));
        else
#endif
          _fields.reset(static_cast<uint32_t*>(ps_malloc(count * sizeof(uint32_t))));
        if (!_fields)
          return false;
      }

      for (uint32_t i = 0; i < count; ++i)
      {
        if (end - pos < 6 || utf8(big16(pos + 2)).empty() || utf8(big16(pos + 4)).empty())
          return false;

        if (!section)
          _fields[i] = static_cast<uint32_t>(pos - data);

        pos += 6;
        if (!skipAttributes(pos, end))
          return false;
      }
    }

    return skipAttributes(pos, end) && pos == end;
  }

  MethodCode ClassFile::findMethod(std::string_view name, std::string_view descriptor) const
  {
    if (!_file.data || name.empty() || descriptor.empty())
      return {};

    const uint8_t* pos = _file.data.get() + _methods;
    const uint16_t count = big16(pos);
    pos += 2;
    for (uint32_t i = 0; i < count; ++i)
    {
      const uint16_t access = big16(pos);
      const bool found = utf8(big16(pos + 2)) == name && utf8(big16(pos + 4)) == descriptor;
      const MethodCode missing_code{nullptr, 0, 0, 0, access, true};
      const uint16_t attributes = big16(pos + 6);
      pos += 8;
      for (uint32_t j = 0; j < attributes; ++j)
      {
        const uint16_t key = big16(pos);
        const uint32_t size = big32(pos + 2);
        pos += 6;
        if (found && utf8(key) == "Code")
        {
          if (size < 12 || (access & 0x0500))
            return missing_code;

          const uint32_t length = big32(pos + 4);
          if (!length || length > UINT16_MAX || length > size - 12)
            return missing_code;

          const uint8_t* tail = pos + 8 + length;
          const uint32_t exceptions = 8u * big16(tail);
          if (exceptions > size - length - 12)
            return missing_code;

          tail += 2 + exceptions;
          if (!skipAttributes(tail, pos + size) || tail != pos + size)
            return missing_code;

          return {pos + 8, length, big16(pos), big16(pos + 2), access, true};
        }

        pos += size;
      }

      if (found)
        return missing_code;
    }

    return {};
  }
}  // namespace pixeler::jme

#endif  // JME_ENABLED
