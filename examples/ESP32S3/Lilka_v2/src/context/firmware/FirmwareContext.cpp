#include "FirmwareContext.h"

#include <Preferences.h>

#include <cstring>

#include "../WidgetCreator.h"
#include "context/menu/MenuContext.h"
#include "manager/FileManager.h"
#include "manager/SettingsManager.h"

static constexpr size_t WRITE_SIZE{4096};
static constexpr uint16_t ID_ALTERNATIVE{1};
static constexpr uint16_t ID_FIRST_FILE{2};
static constexpr uint16_t ID_PRIMARY{1};
static constexpr uint16_t ID_ADDITIONAL{2};
static const char PREF_NAMESPACE[] = "pixeler_fw";
static constexpr char FIRMWARE_SETTINGS_DIR[] = "firmware";
static constexpr char LAST_DIRECTORY_SETTING[] = "last_directory";

extern "C" bool verifyRollbackLater()
{
  return true;
}

FirmwareContext::FirmwareContext()
{
  setCpuFrequency(FREQ_MAX);
  _explorer.setShowHidden(SettingsManager::get("show_hidden", "files") == "1");
  _explorer.setExtensions({".bin"});
  if (_explorer.setRoot("/") != FileExplorer::OK)
  {
    if (_fs.isMounted())
      showToast(STR_FAIL);
  }
  else
  {
    const String last_directory = SettingsManager::get(LAST_DIRECTORY_SETTING, FIRMWARE_SETTINGS_DIR);
    if (!last_directory.isEmpty() && last_directory != "/")
    {
      const FileExplorer::Result result = _explorer.open(last_directory);
      if (result != FileExplorer::OK && result != FileExplorer::NOT_FOUND)
        showToast("Не вдалося відкрити каталог прошивок");
    }
  }

  loadAlternative();
  showFiles();
}

FirmwareContext::~FirmwareContext()
{
  if (_ota_active && esp_ota_abort(_ota_handle) != ESP_OK)
    log_e("Не вдалося скасувати OTA");
  _fs.closeFile(_file);
  free(_buffer);
}

bool FirmwareContext::loop()
{
  return true;
}

void FirmwareContext::update()
{
  if (_mode == MODE_WRITING)
  {
    if (_input.isReleased(BtnID::BTN_BACK))
    {
      finishWriting();
      showToast("Скасовано");
      return;
    }
    writeChunk();
    return;
  }

  if (_input.isHolded(BtnID::BTN_UP))
  {
    _menu->focusUp();
  }
  else if (_input.isHolded(BtnID::BTN_DOWN))
  {
    _menu->focusDown();
  }
  else if (_input.isReleased(BtnID::BTN_BACK))
  {
    if (_mode == MODE_INSTALL)
    {
      showFiles();
    }
    else if (_explorer.getPath() != "/")
    {
      if (_explorer.openParent() == FileExplorer::OK)
        showFiles();
      else
        showToast(STR_FAIL);
    }
    else
    {
      openContext(new MenuContext());
    }
  }
  else if (_input.isReleased(BtnID::BTN_OK))
  {
    const uint16_t id = _menu->getCurrItemID();
    if (_mode == MODE_INSTALL)
    {
      if (id == ID_PRIMARY || id == ID_ADDITIONAL)
        startWriting(id == ID_PRIMARY);
    }
    else if (id == ID_ALTERNATIVE && !_alternative_name.isEmpty())
    {
      bootAlternative();
    }
    else if (id >= ID_FIRST_FILE && id - ID_FIRST_FILE < _explorer.getEntries().size())
    {
      const FileInfo& entry = _explorer.getEntries()[id - ID_FIRST_FILE];
      if (entry.isDir())
      {
        if (_explorer.openChild(entry.getName()) == FileExplorer::OK)
          showFiles();
        else
          showToast(STR_FAIL);
      }
      else
      {
        _selected_name = entry.getName();
        _selected_path = _explorer.getEntryPath(_selected_name);
        if (!SettingsManager::set(LAST_DIRECTORY_SETTING, _explorer.getPath(), FIRMWARE_SETTINGS_DIR))
          showToast("Не вдалося зберегти каталог прошивок");
        showInstallMenu();
      }
    }
  }
}

void FirmwareContext::showFiles()
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  _menu = new FixedMenu(1);
  layout->addWidget(_menu);
  _menu->setWidth(UI_WIDTH);
  _menu->setHeight(UI_HEIGHT - DISPLAY_CUTOUT * 2);
  _menu->setPos(0, DISPLAY_CUTOUT);
  _menu->setItemHeight(30);
  _menu->setBackColor(COLOR_MAIN_BACK);

  if (!_alternative_name.isEmpty())
  {
    MenuItem* item = WidgetCreator::getMenuItem(ID_ALTERNATIVE);
    item->setLabel(WidgetCreator::getItemLabel(String("Запустити: ") + _alternative_name, font_10x20));
    _menu->addItem(item);
  }

  const std::vector<FileInfo>& entries = _explorer.getEntries();
  for (size_t i = 0; i < entries.size() && i < UINT16_MAX - ID_FIRST_FILE; ++i)
  {
    MenuItem* item = WidgetCreator::getMenuItem(ID_FIRST_FILE + i);
    if (entries[i].isDir())
      item->setImage(WidgetCreator::getFolderIcon());
    item->setLabel(WidgetCreator::getItemLabel(entries[i].getName(), font_9x15));
    _menu->addItem(item);
  }

  if (_menu->getSize() == 0)
  {
    const char* message = _fs.isMounted() ? "Порожній каталог" : STR_SD_ERR;
    layout->addWidget(WidgetCreator::getStatusMsgLable(2, message));
  }

  _mode = MODE_FILES;
  setLayout(layout);
}

void FirmwareContext::showInstallMenu()
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  Label* title = WidgetCreator::getWindowHeader(1, _selected_name);
  layout->addWidget(title);
  title->setHeight(30);
  title->setWidth(UI_WIDTH - DISPLAY_CUTOUT * 2);
  title->setPos(DISPLAY_CUTOUT, 0);
  title->setAutoscroll(true);

  _menu = new FixedMenu(2);
  layout->addWidget(_menu);
  _menu->setWidth(UI_WIDTH);
  _menu->setHeight(UI_HEIGHT - DISPLAY_CUTOUT * 2);
  _menu->setPos(0, DISPLAY_CUTOUT);
  _menu->setItemHeight((_menu->getHeight() - 4) / 4);
  _menu->setBackColor(COLOR_MAIN_BACK);

  MenuItem* primary = WidgetCreator::getMenuItem(ID_PRIMARY);
  primary->setLabel(WidgetCreator::getItemLabel("Зробити основною"));
  _menu->addItem(primary);
  MenuItem* alternative = WidgetCreator::getMenuItem(ID_ADDITIONAL);
  alternative->setLabel(WidgetCreator::getItemLabel("Додаткова (rollback)"));
  _menu->addItem(alternative);

  _mode = MODE_INSTALL;
  setLayout(layout);
}

void FirmwareContext::showProgress()
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  Label* label = WidgetCreator::getStatusMsgLable(1, "Запис прошивки");
  layout->addWidget(label);
  label->setHeight(40);
  label->setPos(0, UI_HEIGHT / 2 - 45);

  _progress = new ProgressBar(2);
  layout->addWidget(_progress);
  _progress->setWidth(UI_WIDTH - 40);
  _progress->setHeight(20);
  _progress->setPos(20, UI_HEIGHT / 2 + 2);
  _progress->setBackColor(THEME_PROGRESS_BACK);
  _progress->setProgressColor(THEME_PROGRESS_FILL);
  _progress->setBorderColor(THEME_PROGRESS_BORDER);
  _progress->setMax(100);
  _progress->setProgress(0);

  Label* cancel_label = WidgetCreator::getStatusMsgLable(3, "BACK - скасувати");
  layout->addWidget(cancel_label);
  cancel_label->setHeight(30);
  cancel_label->setPos(0, UI_HEIGHT - cancel_label->getHeight());

  _mode = MODE_WRITING;
  setLayout(layout);
}

void FirmwareContext::startWriting(bool primary)
{
  const esp_partition_t* running = esp_ota_get_running_partition();
  _target = esp_ota_get_next_update_partition(nullptr);
  const String path = _selected_path;
  _file_size = _fs.getFileSize(path.c_str());

  esp_ota_img_states_t state;
  const esp_err_t state_result = esp_ota_get_state_partition(running, &state);
  if (!_target || _target == running || !_file_size || _file_size > _target->size ||
      (state_result != ESP_OK && state_result != ESP_ERR_NOT_FOUND) ||
      (state_result == ESP_OK && state == ESP_OTA_IMG_PENDING_VERIFY) ||
      esp_ota_get_boot_partition() != running)
  {
    showToast("Неможливо записати прошивку");
    return;
  }

  _file = _fs.openFile(path.c_str(), "rb");
  _buffer = static_cast<uint8_t*>(malloc(WRITE_SIZE));
  if (!_file || !_buffer)
  {
    _fs.closeFile(_file);
    free(_buffer);
    _buffer = nullptr;
    showToast(STR_FAIL);
    return;
  }

  // A valid OTA entry for the running image is needed as the rollback target.
  if (state_result == ESP_ERR_NOT_FOUND &&
      (esp_ota_set_boot_partition(running) != ESP_OK || esp_ota_mark_app_valid_cancel_rollback() != ESP_OK))
  {
    finishWriting();
    showToast(STR_FAIL);
    return;
  }

  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE) || !prefs.clear())
  {
    prefs.end();
    finishWriting();
    showToast("Помилка NVS");
    return;
  }
  prefs.end();
  _alternative_name = "";

  const esp_err_t err = esp_ota_begin(_target, OTA_WITH_SEQUENTIAL_WRITES, &_ota_handle);
  if (err != ESP_OK)
  {
    log_e("esp_ota_begin: %s", esp_err_to_name(err));
    finishWriting();
    showToast(STR_FAIL);
    return;
  }
  _ota_active = true;
  _primary = primary;
  _written = 0;
  showProgress();
}

void FirmwareContext::writeChunk()
{
  const size_t remaining = _file_size - _written;
  const size_t length = remaining < WRITE_SIZE ? remaining : WRITE_SIZE;
  if (!_fs.readFromFileExact(_file, _buffer, length) ||
      esp_ota_write(_ota_handle, _buffer, length) != ESP_OK)
  {
    finishWriting();
    showToast(STR_FAIL);
    return;
  }

  _written += length;
  _progress->setProgress((_written * 100U) / _file_size);
  if (_written != _file_size)
    return;

  const esp_err_t result = esp_ota_end(_ota_handle);
  _ota_active = false;
  if (result != ESP_OK)
  {
    log_e("esp_ota_end: %s", esp_err_to_name(result));
    finishWriting();
    showToast(STR_FAIL);
    return;
  }

  if (_primary)
  {
    if (esp_ota_set_boot_partition(_target) != ESP_OK)
    {
      finishWriting();
      showToast(STR_FAIL);
      return;
    }
    if (esp_ota_mark_app_valid_cancel_rollback() != ESP_OK)
    {
      const esp_partition_t* running = esp_ota_get_running_partition();
      if (esp_ota_set_boot_partition(running) != ESP_OK || esp_ota_mark_app_valid_cancel_rollback() != ESP_OK)
        log_e("Не вдалося відновити основний розділ");
      finishWriting();
      showToast(STR_FAIL);
      return;
    }
    _fs.closeFile(_file);
    free(_buffer);
    _buffer = nullptr;
    ESP.restart();
    return;
  }

  uint8_t digest[32];
  Preferences prefs;
  const bool saved = esp_partition_get_sha256(_target, digest) == ESP_OK &&
      prefs.begin(PREF_NAMESPACE) &&
      prefs.putString("partition", _target->label) > 0 &&
      prefs.putBytes("sha256", digest, sizeof(digest)) == sizeof(digest) &&
      prefs.putString("name", _selected_name) > 0;
  prefs.end();
  if (saved)
    _alternative_name = _selected_name;
  finishWriting();
  showToast(saved ? STR_SUCCESS : "Помилка NVS");
}

void FirmwareContext::finishWriting()
{
  if (_ota_active)
  {
    if (esp_ota_abort(_ota_handle) != ESP_OK)
      log_e("Не вдалося скасувати OTA");
    _ota_active = false;
  }
  _fs.closeFile(_file);
  free(_buffer);
  _buffer = nullptr;
  showFiles();
}

bool FirmwareContext::loadAlternative()
{
  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, true))
    return false;

  const String name = prefs.getString("name", "");
  const String label = prefs.getString("partition", "");
  uint8_t expected[32];
  const size_t length = prefs.getBytes("sha256", expected, sizeof(expected));
  prefs.end();

  const esp_partition_t* partition = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_ANY, label.c_str());
  uint8_t actual[32];
  if (name.isEmpty() || label.isEmpty() || length != sizeof(expected) || !partition ||
      partition == esp_ota_get_running_partition() ||
      esp_partition_get_sha256(partition, actual) != ESP_OK ||
      std::memcmp(expected, actual, sizeof(expected)) != 0)
    return false;

  _alternative_name = name;
  return true;
}

void FirmwareContext::bootAlternative()
{
#if !CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
  showToast("Rollback не увімкнено");
  return;
#endif
  if (!loadAlternative())
  {
    _alternative_name = "";
    showFiles();
    showToast(STR_FAIL);
    return;
  }

  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, true))
  {
    showToast("Помилка NVS");
    return;
  }
  const String label = prefs.getString("partition", "");
  prefs.end();
  const esp_partition_t* partition = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_ANY, label.c_str());
  const esp_partition_t* running = esp_ota_get_running_partition();
  esp_ota_img_states_t state;
  if (!partition || esp_ota_get_boot_partition() != running ||
      esp_ota_get_state_partition(running, &state) != ESP_OK ||
      (state != ESP_OTA_IMG_VALID && state != ESP_OTA_IMG_UNDEFINED) ||
      esp_ota_set_boot_partition(partition) != ESP_OK)
  {
    showToast(STR_FAIL);
    return;
  }
  if (!esp_ota_check_rollback_is_possible())
  {
    if (esp_ota_set_boot_partition(running) != ESP_OK || esp_ota_mark_app_valid_cancel_rollback() != ESP_OK)
      log_e("Не вдалося відновити основний розділ");
    showToast("Rollback неможливий");
    return;
  }
  ESP.restart();
}
