#include "config/config.hpp"

#if JME_ENABLED

#include "Jme.h"

#include <cstring>

namespace pixeler
{
  static bool readField(const char* text, String& field)
  {
    text += strspn(text, " \t");
    size_t length = strlen(text);
    while (length && (text[length - 1] == ' ' || text[length - 1] == '\t'))
      --length;

    return length && field.concat(text, length);
  }

  static bool parseMidlet(char* value, String& name, String& class_name)
  {
    char* icon = strchr(value, ',');
    if (!icon)
      return false;

    *icon++ = '\0';
    const char* type = strchr(icon, ',');
    if (!type || !readField(value, name) || !readField(type + 1, class_name))
      return false;

    const char* text = class_name.c_str();
    if (*text == '.' || text[class_name.length() - 1] == '.' ||
        strstr(text, "..") || strpbrk(text, "/\\,;[ \t"))
      return false;

    class_name.replace('.', '/');
    return true;
  }

  bool Jme::init(const char* path)
  {
    _machine.reset();
    _main_class = jme::ClassFile{};
    _jar = jme::JarArchive{};
    _name = String();
    jme::JarArchive jar;
    if (!jar.open(path)) [[unlikely]]
    {
      log_e("JME: не вдалося відкрити JAR");
      return false;
    }

    String name;
    String class_name;
    jme::Resource midlet;
    if (!jar.property("MIDlet-1", midlet) || !midlet.data ||
        !parseMidlet(reinterpret_cast<char*>(midlet.data.get()), name, class_name)) [[unlikely]]
    {
      log_e("JME: відсутній або некоректний MIDlet-1 у маніфесті");
      return false;
    }

    midlet.data.reset();
    if (!_main_class.loadFrom(jar, class_name.c_str())) [[unlikely]]
    {
      log_e("JME: не вдалося завантажити клас %s", class_name.c_str());
      return false;
    }

    _jar = std::move(jar);
    _name = std::move(name);
    return true;
  }

  bool Jme::start(uint16_t width, uint16_t height, uint32_t heap_bytes, uint8_t volume, uint16_t frame_delay_ms, bool windows_1251)
  {
    _machine.reset(new jme::Machine(_jar, _main_class, heap_bytes));
    if (_machine->start(width, height, volume, frame_delay_ms, windows_1251))
      return true;

    _machine.reset();
    return false;
  }

  jme::Machine::Status Jme::tick()
  {
    return _machine ? _machine->tick() : jme::Machine::Status::ERROR;
  }

  bool Jme::isPainting() const
  {
    return _machine && _machine->isPainting();
  }

  void Jme::setKeys(uint16_t keys, uint16_t repeat)
  {
    if (_machine)
      _machine->setKeys(keys, repeat);
  }

  void Jme::setPointer(bool down, uint16_t x, uint16_t y)
  {
    if (_machine)
      _machine->setPointer(down, x, y);
  }

  void Jme::requestStop()
  {
    if (_machine)
      _machine->requestStop();
  }

  const String& Jme::getName() const
  {
    return _name;
  }

  const jme::ClassFile& Jme::getMainClass() const
  {
    return _main_class;
  }
}  // namespace pixeler

#endif  // JME_ENABLED
