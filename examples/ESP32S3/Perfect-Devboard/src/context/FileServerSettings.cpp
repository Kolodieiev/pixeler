#include "FileServerSettings.h"

#include "manager/SettingsManager.h"
#include "resources/strings.h"

using namespace pixeler;

static constexpr char SETTINGS_FILE[]{"fsap"};
static constexpr char TEMP_FILE[]{"fsap.tmp"};
static constexpr char BACKUP_FILE[]{"fsap.bak"};

struct FileServerRecord
{
  char ssid[33];
  char pwd[64];
};

bool FileServerSettings::load()
{
  const String path = SettingsManager::getSettingsFilePath(SETTINGS_FILE);
  const String backup = SettingsManager::getSettingsFilePath(BACKUP_FILE);
  if (path.isEmpty() || backup.isEmpty())
    return false;

  const bool has_settings = _fs.fileExistSilently(path.c_str());
  if (has_settings || _fs.fileExistSilently(backup.c_str()))
  {
    const char* selected = has_settings ? path.c_str() : backup.c_str();
    FileServerRecord record;
    if (_fs.readFile(selected, &record, sizeof(record)) != sizeof(record) ||
        record.ssid[sizeof(record.ssid) - 1] || record.pwd[sizeof(record.pwd) - 1])
      return false;

    ssid = record.ssid;
    pwd = record.pwd;
    return !ssid.isEmpty() && pwd.length() >= 8;
  }

  ssid = SettingsManager::get(STR_PREF_FS_AP_SSID);
  pwd = SettingsManager::get(STR_PREF_FS_AP_PWD);
  if (ssid.isEmpty() && pwd.isEmpty())
  {
    ssid = STR_DEF_SSID;
    pwd = STR_DEF_PWD;
  }

  return !ssid.isEmpty() && !pwd.isEmpty();
}

bool FileServerSettings::save() const
{
  FileServerRecord record{};
  if (ssid.isEmpty() || ssid.length() >= sizeof(record.ssid) ||
      pwd.length() < 8 || pwd.length() >= sizeof(record.pwd))
    return false;

  ssid.toCharArray(record.ssid, sizeof(record.ssid));
  pwd.toCharArray(record.pwd, sizeof(record.pwd));

  const String path = SettingsManager::getSettingsFilePath(SETTINGS_FILE);
  const String temp = SettingsManager::getSettingsFilePath(TEMP_FILE);
  const String backup = SettingsManager::getSettingsFilePath(BACKUP_FILE);
  if (path.isEmpty() || temp.isEmpty() || backup.isEmpty() ||
      !_fs.writeFileExact(temp.c_str(), &record, sizeof(record)))
    return false;

  // FAT не дозволяє перейменування поверх наявного файла.
  if (_fs.fileExistSilently(path.c_str()))
  {
    if (_fs.fileExistSilently(backup.c_str()) && !_fs.rmFile(backup.c_str()))
      return false;

    if (!_fs.rename(path.c_str(), backup.c_str()))
      return false;
  }

  if (!_fs.rename(temp.c_str(), path.c_str()))
    return false;

  if (_fs.fileExistSilently(backup.c_str()) && !_fs.rmFile(backup.c_str()))
    log_e("Не вдалося видалити резервну копію налаштувань файлового сервера");

  return true;
}
