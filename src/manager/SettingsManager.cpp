#include "SettingsManager.h"

#include <cstring>

#include "FileManager.h"

namespace pixeler
{
  static const char DATA_ROOT[] = "/.data";
  static const char PREF_ROOT[] = "/.data/preferences";
  static const char USB_DATA_ROOT[] = "/usb/.data";
  static const char USB_PREF_ROOT[] = "/usb/.data/preferences";

  static const char STR_EMPTY_PREF_VAL[] = "Ім'я налаштування не може бути порожнім";

  static bool resolveSettingsRoots(const char*& data_root, const char*& pref_root)
  {
    if (_fs.isMounted(FileManager::SD_MOUNTPOINT, true))
    {
      data_root = DATA_ROOT;
      pref_root = PREF_ROOT;
      return true;
    }

    if (_fs.isMounted(FileManager::USB_MOUNTPOINT, true))
    {
      data_root = USB_DATA_ROOT;
      pref_root = USB_PREF_ROOT;
      return true;
    }

    _fs.isMounted();
    return false;
  }

  bool SettingsManager::set(const String& pref_name, const String& value, const String& subdir)
  {
    if (pref_name.isEmpty())
    {
      log_e("%s", STR_EMPTY_PREF_VAL);
      return false;
    }

    const String path = getSettingsFilePath(pref_name, subdir);
    if (path.isEmpty())
      return false;

    return _fs.writeFileExact(path.c_str(), value.c_str(), value.length());
  }

  String SettingsManager::get(const String& pref_name, const String& subdir)
  {
    if (pref_name.isEmpty())
    {
      log_e("%s", STR_EMPTY_PREF_VAL);
      return emptyString;
    }

    const String path = getSettingsFilePath(pref_name, subdir);
    if (path.isEmpty())
      return emptyString;

    return _fs.readFileToStr(path);
  }

  String SettingsManager::getSettingsFilePath(const String& pref_name, const String& subdir)
  {
    if (pref_name.isEmpty())
    {
      log_e("%s", STR_EMPTY_PREF_VAL);
      return emptyString;
    }

    String path = getSettingsDirPath(subdir);
    if (path.isEmpty())
      return emptyString;

    path += "/";
    path += pref_name;

    return path;
  }

  String SettingsManager::getSettingsDirPath(const String& sub_dirname)
  {
    const char* data_root = nullptr;
    const char* pref_root = nullptr;
    if (!resolveSettingsRoots(data_root, pref_root))
      return emptyString;

    if (!_fs.dirExistSilently(data_root) && !_fs.createDir(data_root))
      return emptyString;

    if (!_fs.dirExistSilently(pref_root) && !_fs.createDir(pref_root))
      return emptyString;

    String path{pref_root};

    if (!sub_dirname.isEmpty())
    {
      path += "/";
      path += sub_dirname;

      if (!_fs.dirExistSilently(path.c_str()) && !_fs.createDir(path.c_str()))
        return emptyString;
    }

    return path;
  }

  bool SettingsManager::load(void* out_data_struct, size_t data_struct_size, const String& filename, const String& subdir)
  {
    String sets_path = SettingsManager::getSettingsFilePath(filename, subdir);

    if (sets_path.isEmpty())
      return false;

    if (!_fs.fileExistSilently(sets_path.c_str()))
      return false;

    return _fs.readFile(sets_path.c_str(), out_data_struct, data_struct_size) == data_struct_size;
  }

  bool SettingsManager::save(const void* data_struct, size_t data_struct_size, const String& filename, const String& subdir)
  {
    String sets_path = SettingsManager::getSettingsFilePath(filename, subdir);

    if (sets_path.isEmpty())
      return false;

    return _fs.writeFileExact(sets_path.c_str(), data_struct, data_struct_size);
  }

  bool SettingsManager::remove(const String& pref_name, const String& subdir)
  {
    if (pref_name.isEmpty())
    {
      log_e("%s", STR_EMPTY_PREF_VAL);
      return false;
    }

    String path = getSettingsDirPath(subdir);
    if (path.isEmpty())
      return false;

    path += "/";
    path += pref_name;

    return _fs.rmFile(path.c_str());
  }
}  // namespace pixeler
