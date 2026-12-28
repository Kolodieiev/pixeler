#include "FileExplorer.h"

#include <algorithm>
#include <utility>

#include "manager/FileManager.h"
#include "util/string_util.h"

namespace pixeler
{
  bool FileExplorer::normalize(const String& path, String& result) const
  {
    if (path.isEmpty() || path[0] != '/')
      return false;

    result = "/";
    uint32_t start = 1;
    while (start < path.length())
    {
      int end = path.indexOf('/', start);
      if (end < 0)
        end = path.length();

      const String part = path.substring(start, end);
      if (part == "..")
        return false;

      if (!part.isEmpty() && part != ".")
      {
        if (result != "/")
          result += "/";
        result += part;
      }
      start = end + 1;
    }
    return true;
  }

  bool FileExplorer::contains(const String& path) const
  {
    return _root == "/" || path == _root ||
        (path.startsWith(_root) && path.length() > _root.length() && path[_root.length()] == '/');
  }

  FileExplorer::Result FileExplorer::readDirectory(const String& path, std::vector<FileInfo>& entries) const
  {
    const bool ready = FileManager::isUsbPath(path.c_str()) ? _fs.isUsbMounted() : _fs.isMounted();
    if (!ready)
      return NOT_MOUNTED;

    if (!_fs.dirExistSilently(path.c_str()))
      return NOT_FOUND;

    if (!_fs.indexAll(path.c_str(), entries))
      return READ_ERROR;

    if (!_show_hidden || !_extensions.empty())
    {
      entries.erase(std::remove_if(entries.begin(), entries.end(), [this](const FileInfo& entry)
                                   {
        if (!_show_hidden && entry.getName()[0] == '.')
          return true;
        if (_extensions.empty())
          return false;
        if (entry.isDir())
          return false;
        for (const String& extension : _extensions)
          if (_case_insensitive ? endsWith(entry.getName(), extension.c_str()) : entry.nameEndsWith(extension.c_str()))
            return false;
        return true; }),
                    entries.end());
    }
    return OK;
  }

  FileExplorer::Result FileExplorer::setRoot(const String& path)
  {
    String normalized;
    if (!normalize(path, normalized))
      return INVALID_PATH;

    std::vector<FileInfo> entries;
    const Result result = readDirectory(normalized, entries);
    if (result != OK)
      return result;

    _root = normalized;
    _path = normalized;
    _entries = std::move(entries);
    return OK;
  }

  void FileExplorer::setExtensions(const std::vector<String>& extensions, bool case_insensitive)
  {
    _extensions = extensions;
    _case_insensitive = case_insensitive;
  }

  void FileExplorer::setShowHidden(bool show_hidden)
  {
    _show_hidden = show_hidden;
  }

  bool FileExplorer::isShowingHidden() const
  {
    return _show_hidden;
  }

  FileExplorer::Result FileExplorer::open(const String& path)
  {
    String normalized;
    if (!normalize(path, normalized) || !contains(normalized))
      return INVALID_PATH;

    std::vector<FileInfo> entries;
    const Result result = readDirectory(normalized, entries);
    if (result != OK)
      return result;

    _path = normalized;
    _entries = std::move(entries);
    return OK;
  }

  FileExplorer::Result FileExplorer::openChild(const String& name)
  {
    const String path = getEntryPath(name);
    return path.isEmpty() ? INVALID_PATH : open(path);
  }

  FileExplorer::Result FileExplorer::openParent()
  {
    if (_path == _root)
      return AT_ROOT;

    const int slash = _path.lastIndexOf('/');
    return open(slash == 0 ? String("/") : _path.substring(0, slash));
  }

  FileExplorer::Result FileExplorer::refresh()
  {
    std::vector<FileInfo> entries;
    const Result result = readDirectory(_path, entries);
    _entries = std::move(entries);
    return result;
  }

  const String& FileExplorer::getPath() const
  {
    return _path;
  }

  const std::vector<FileInfo>& FileExplorer::getEntries() const
  {
    return _entries;
  }

  String FileExplorer::getEntryPath(const String& name) const
  {
    if (name.isEmpty() || name == "." || name == ".." || name.indexOf('/') >= 0)
      return emptyString;

    return _path == "/" ? _path + name : _path + "/" + name;
  }

  bool FileExplorer::createDir(const String& name)
  {
    const String path = getEntryPath(name);
    return !path.isEmpty() && _fs.createDir(path.c_str());
  }

  bool FileExplorer::rename(const String& old_name, const String& new_name)
  {
    const String source = getEntryPath(old_name);
    const String destination = getEntryPath(new_name);
    return !source.isEmpty() && !destination.isEmpty() && !_fs.existsSilently(destination.c_str()) &&
        _fs.rename(source.c_str(), destination.c_str());
  }

  bool FileExplorer::startRemoving(const String& name)
  {
    const String path = getEntryPath(name);
    return !path.isEmpty() && _fs.startRemoving(path.c_str());
  }

  bool FileExplorer::startWiping(const String& name)
  {
    const String path = getEntryPath(name);
    return !path.isEmpty() && _fs.startWiping(path.c_str());
  }

  bool FileExplorer::removeFile(const String& name)
  {
    const String path = getEntryPath(name);
    return !path.isEmpty() && _fs.rmFile(path.c_str());
  }

  bool FileExplorer::startCopyingFile(const String& source, const String& name)
  {
    String normalized;
    const String destination = getEntryPath(name);
    const bool cross_storage = FileManager::isUsbPath(source.c_str()) != FileManager::isUsbPath(destination.c_str());
    return normalize(source, normalized) && (cross_storage || contains(normalized)) && !destination.isEmpty() &&
        !_fs.existsSilently(destination.c_str()) && _fs.startCopyingFile(normalized.c_str(), destination.c_str());
  }

  bool FileExplorer::move(const String& source, const String& name)
  {
    String normalized;
    const String destination = getEntryPath(name);
    if (FileManager::isUsbPath(source.c_str()) != FileManager::isUsbPath(destination.c_str()))
      return false;

    return normalize(source, normalized) && contains(normalized) && normalized != _root &&
        !destination.isEmpty() && !_fs.existsSilently(destination.c_str()) &&
        _fs.rename(normalized.c_str(), destination.c_str());
  }
}  // namespace pixeler
