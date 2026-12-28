#include "FirmwareContext.h"

#include <Preferences.h>

#include <cstring>
#include <vector>

#include "../WidgetCreator.h"
#include "context/menu/MenuContext.h"
#include "manager/FileManager.h"
#include "manager/SettingsManager.h"
#include "manager/UsbManager.h"

static constexpr size_t WRITE_SIZE{4096};
static constexpr size_t SHA256_SIZE{32};
static constexpr uint16_t ID_FILES_MENU{1};
static constexpr uint16_t ID_STATUS{2};
static constexpr uint16_t ID_TITLE{1};
static constexpr uint16_t ID_INSTALL_MENU{2};
static constexpr uint16_t ID_PROGRESS{2};
static constexpr uint16_t ID_CANCEL_HINT{3};
static constexpr uint16_t ID_ALTERNATIVE{1};
static constexpr uint16_t ID_USB_STORAGE{2};
static constexpr uint16_t ID_FIRST_FILE{3};
static constexpr uint16_t ID_PRIMARY{1};
static constexpr uint16_t ID_ADDITIONAL{2};
static constexpr uint16_t ROW_HEIGHT{30};
static constexpr uint16_t INSTALL_ROWS{4};
static constexpr uint16_t PROGRESS_TITLE_HEIGHT{40};
static constexpr uint16_t PROGRESS_TITLE_GAP{5};
static constexpr uint16_t PROGRESS_MARGIN{20};
static constexpr uint16_t PROGRESS_HEIGHT{20};
static constexpr uint16_t PROGRESS_OFFSET{2};
static constexpr uint32_t PROGRESS_MAX{100};
static constexpr char PREF_NAMESPACE[] = "pixeler_fw";
static constexpr char FIRMWARE_SETTINGS_DIR[] = "firmware";
static constexpr char FIRMWARE_EXTENSION[] = ".bin";
static constexpr char PARTITION_KEY[] = "partition";
static constexpr char SHA256_KEY[] = "sha256";
static constexpr char NAME_KEY[] = "name";
static constexpr char OPEN_DIRECTORY_ERROR[] = "Не вдалося відкрити каталог прошивок";
static constexpr char SAVE_DIRECTORY_ERROR[] = "Не вдалося зберегти каталог прошивок";
static constexpr char CANCELED_MESSAGE[] = "Скасовано";
static constexpr char ALTERNATIVE_PREFIX[] = "Запустити: ";
static constexpr char EMPTY_DIRECTORY_MESSAGE[] = "Порожній каталог";
static constexpr char PRIMARY_LABEL[] = "Зробити основною";
static constexpr char ADDITIONAL_LABEL[] = "Додаткова (rollback)";
static constexpr char WRITING_LABEL[] = "Запис прошивки";
static constexpr char CANCEL_LABEL[] = "BACK - скасувати";
static constexpr char WRITE_ERROR[] = "Неможливо записати прошивку";
static constexpr char NVS_ERROR[] = "Помилка NVS";
static constexpr char OTA_ABORT_ERROR[] = "Не вдалося скасувати OTA";
static constexpr char RESTORE_PARTITION_ERROR[] = "Не вдалося відновити основний розділ";
static constexpr char OTA_BEGIN_ERROR[] = "esp_ota_begin: ";
static constexpr char OTA_END_ERROR[] = "esp_ota_end: ";
static constexpr char ROLLBACK_DISABLED[] = "Rollback не увімкнено";
static constexpr char ROLLBACK_UNAVAILABLE[] = "Rollback неможливий";
static constexpr char FIRMWARE_TITLE[] = "Прошивка";
static constexpr char USB_STORAGE_LABEL[] = "USB-диск";

/**
 * @brief Відкладає автоматичне підтвердження образу під час запуску Arduino.
 *
 * @return Завжди true, щоб залишити підтвердження прошивці.
 */
extern "C" bool verifyRollbackLater()
{
  return true;
}

FirmwareContext::FirmwareContext()
{
  setCpuFrequency(FREQ_MAX);
  _explorer.setShowHidden(SettingsManager::get(STR_PREF_SHOW_HIDDEN, STR_FILE_SETTINGS_DIR) == STR_VALUE_ONE);
  _explorer.setExtensions({FIRMWARE_EXTENSION});
  loadAlternative();

  if (_fs.isMounted())
  {
    if (_explorer.setRoot(STR_ROOT) != FileExplorer::OK)
    {
      showToast(STR_FAIL);
    }
    else
    {
      const String last_directory = SettingsManager::get(STR_PREF_LAST_DIRECTORY, FIRMWARE_SETTINGS_DIR);
      if (!last_directory.isEmpty() && last_directory != STR_ROOT)
      {
        const FileExplorer::Result result = _explorer.open(last_directory);
        if (result != FileExplorer::OK && result != FileExplorer::NOT_FOUND)
          showToast(OPEN_DIRECTORY_ERROR);
      }
    }
    showFiles();
  }
  else if (_fs.isUsbMounted())
  {
    openUsbStorage();
  }
  else if (_alternative_name.isEmpty())
  {
    showNoSdCard();
  }
  else
  {
    showFiles();
  }
}

FirmwareContext::~FirmwareContext()
{
  releaseWritingResources();
}

bool FirmwareContext::loop()
{
  return true;
}

void FirmwareContext::update()
{
  (this->*_state_handler)();
}

FirmwareContext::MenuAction FirmwareContext::readMenuAction()
{
  if (_input.isHolded(BtnID::BTN_UP))
    _menu->focusUp();
  else if (_input.isHolded(BtnID::BTN_DOWN))
    _menu->focusDown();
  else if (_input.isReleased(BtnID::BTN_BACK))
    return MenuAction::BACK;
  else if (_input.isReleased(BtnID::BTN_OK))
    return MenuAction::SELECT;

  return MenuAction::NONE;
}

void FirmwareContext::handleFilesInput()
{
  const MenuAction action = readMenuAction();
  if (action == MenuAction::NONE)
    return;

  if (action == MenuAction::BACK)
  {
    const char* root = _on_usb ? FileManager::USB_MOUNTPOINT : STR_ROOT;
    if ((!_fs.isMounted() && !_on_usb) || _explorer.getPath() == root)
      openContext(new MenuContext());
    else if (_explorer.openParent() == FileExplorer::OK)
      showFiles();
    else
      showToast(STR_FAIL);

    return;
  }

  const uint16_t id = _menu->getCurrItemID();
  if (id == ID_ALTERNATIVE)
  {
    bootAlternative();
    return;
  }

  if (id == ID_USB_STORAGE)
  {
    if (_fs.isUsbMounted())
      openUsbStorage();
    else if (_usb.enableMscHost())
      showUsbWait();
    else
      showToast(STR_FAIL);
    return;
  }

  const auto& entries = _explorer.getEntries();
  if (id < ID_FIRST_FILE || static_cast<size_t>(id - ID_FIRST_FILE) >= entries.size())
    return;

  const FileInfo& entry = entries[id - ID_FIRST_FILE];
  if (entry.isDir())
  {
    if (_explorer.openChild(entry.getName()) == FileExplorer::OK)
      showFiles();
    else
      showToast(STR_FAIL);

    return;
  }

  _selected_name = entry.getName();
  if (_selected_name != entry.getName())
  {
    showToast(STR_FAIL);
    return;
  }

  if (!_on_usb && !SettingsManager::set(STR_PREF_LAST_DIRECTORY, _explorer.getPath(), FIRMWARE_SETTINGS_DIR))
    showToast(SAVE_DIRECTORY_ERROR);

  showInstallMenu();
}

void FirmwareContext::handleNoSdInput()
{
  if (_input.isReleased(BtnID::BTN_OK))
  {
    if (_fs.isUsbMounted())
      openUsbStorage();
    else if (_usb.enableMscHost())
    {
      if (_fs.isUsbMounted())
        openUsbStorage();
      else
        showUsbWait();
    }
    else
      showToast(STR_FAIL);
  }
  else if (_input.isReleased(BtnID::BTN_BACK))
  {
    openContext(new MenuContext());
  }
}

void FirmwareContext::handleUsbWaitInput()
{
  if (_fs.isUsbMounted() || (_usb.isMscDeviceConnected() && _usb.mountMsc()))
  {
    openUsbStorage();
    return;
  }

  if (_input.isReleased(BtnID::BTN_BACK))
  {
    _usb.disableMscHost();
    if (_alternative_name.isEmpty())
      showNoSdCard();
    else
      showFiles();
  }
}

void FirmwareContext::showNoSdCard()
{
  _state_handler = &FirmwareContext::handleNoSdInput;
  setLayout(WidgetCreator::createNoSdCardLayout(FIRMWARE_TITLE));
}

void FirmwareContext::showUsbWait()
{
  _state_handler = &FirmwareContext::handleUsbWaitInput;
  setLayout(WidgetCreator::createUsbWaitLayout());
}

void FirmwareContext::openUsbStorage()
{
  if (_explorer.setRoot(FileManager::USB_MOUNTPOINT) != FileExplorer::OK)
  {
    showToast(STR_FAIL);
    showNoSdCard();
    return;
  }

  _on_usb = true;
  showFiles();
}

void FirmwareContext::handleInstallInput()
{
  const MenuAction action = readMenuAction();
  if (action == MenuAction::BACK)
  {
    showFiles();
  }
  else if (action == MenuAction::SELECT)
  {
    const uint16_t id = _menu->getCurrItemID();
    if (id == ID_PRIMARY || id == ID_ADDITIONAL)
      startWriting(id == ID_PRIMARY);
  }
}

/**
 * @brief Створює меню на всю доступну висоту під заголовком.
 *
 * @param[in,out] layout Контейнер екрана.
 * @param id Ідентифікатор меню.
 * @param top Верхня межа меню.
 * @param item_height Висота одного пункту.
 * @return Меню, що належить контейнеру.
 */
static FixedMenu* addMenu(EmptyLayout& layout, uint16_t id, uint16_t top, uint16_t item_height)
{
  FixedMenu* menu = new FixedMenu(id);
  layout.addWidget(menu);
  menu->setWidth(UI_WIDTH);
  menu->setHeight(UI_HEIGHT - DISPLAY_CUTOUT - top);
  menu->setPos(0, top);
  menu->setItemHeight(item_height);
  menu->setBackColor(COLOR_MAIN_BACK);
  return menu;
}

void FirmwareContext::showFiles()
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  _menu = addMenu(*layout, ID_FILES_MENU, DISPLAY_CUTOUT, ROW_HEIGHT);

  if (!_alternative_name.isEmpty())
  {
    MenuItem* item = WidgetCreator::getMenuItem(ID_ALTERNATIVE);
    item->setLabel(WidgetCreator::getItemLabel(String(ALTERNATIVE_PREFIX) + _alternative_name, font_10x20));
    _menu->addItem(item);
  }

  if (!_fs.isMounted() && !_on_usb)
  {
    MenuItem* item = WidgetCreator::getMenuItem(ID_USB_STORAGE);
    item->setLabel(WidgetCreator::getItemLabel(USB_STORAGE_LABEL, font_10x20));
    _menu->addItem(item);
  }

  const std::vector<FileInfo>& entries = _explorer.getEntries();
  for (size_t i = 0; i < entries.size() && i <= UINT16_MAX - ID_FIRST_FILE; ++i)
  {
    MenuItem* item = WidgetCreator::getMenuItem(ID_FIRST_FILE + i);
    if (entries[i].isDir())
      item->setImage(WidgetCreator::getFolderIcon());

    item->setLabel(WidgetCreator::getItemLabel(entries[i].getName(), font_9x15));
    _menu->addItem(item);
  }

  if (_menu->getSize() == 0)
    layout->addWidget(WidgetCreator::getStatusMsgLable(ID_STATUS, EMPTY_DIRECTORY_MESSAGE));

  _state_handler = &FirmwareContext::handleFilesInput;
  setLayout(layout);
}

void FirmwareContext::showInstallMenu()
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  Label* title = WidgetCreator::getWindowHeader(ID_TITLE, _selected_name);
  layout->addWidget(title);
  title->setHeight(ROW_HEIGHT);
  title->setAutoscroll(true);

  const uint16_t top = title->getHeight() < DISPLAY_CUTOUT ? DISPLAY_CUTOUT : title->getHeight();
  _menu = addMenu(*layout, ID_INSTALL_MENU, top, (UI_HEIGHT - DISPLAY_CUTOUT - top) / INSTALL_ROWS);

  MenuItem* primary = WidgetCreator::getMenuItem(ID_PRIMARY);
  primary->setLabel(WidgetCreator::getItemLabel(PRIMARY_LABEL));
  _menu->addItem(primary);

  MenuItem* alternative = WidgetCreator::getMenuItem(ID_ADDITIONAL);
  alternative->setLabel(WidgetCreator::getItemLabel(ADDITIONAL_LABEL));
  _menu->addItem(alternative);

  _state_handler = &FirmwareContext::handleInstallInput;
  setLayout(layout);
}

void FirmwareContext::showProgress()
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  Label* label = WidgetCreator::getStatusMsgLable(ID_TITLE, WRITING_LABEL);
  layout->addWidget(label);
  label->setHeight(PROGRESS_TITLE_HEIGHT);
  label->setPos(DISPLAY_CUTOUT, UI_HEIGHT / 2 - PROGRESS_TITLE_HEIGHT - PROGRESS_TITLE_GAP);

  _progress = new ProgressBar(ID_PROGRESS);
  layout->addWidget(_progress);
  _progress->setWidth(UI_WIDTH - 2 * PROGRESS_MARGIN);
  _progress->setHeight(PROGRESS_HEIGHT);
  _progress->setPos(PROGRESS_MARGIN, UI_HEIGHT / 2 + PROGRESS_OFFSET);
  _progress->setBackColor(THEME_PROGRESS_BACK);
  _progress->setProgressColor(THEME_PROGRESS_FILL);
  _progress->setBorderColor(THEME_PROGRESS_BORDER);
  _progress->setMax(PROGRESS_MAX);
  _progress->setProgress(0);

  Label* cancel_label = WidgetCreator::getStatusMsgLable(ID_CANCEL_HINT, CANCEL_LABEL);
  layout->addWidget(cancel_label);
  cancel_label->setHeight(ROW_HEIGHT);
  cancel_label->setPos(DISPLAY_CUTOUT, UI_HEIGHT - cancel_label->getHeight());

  _state_handler = &FirmwareContext::handleWriting;
  setLayout(layout);
}

/**
 * @brief Вибирає поточну прошивку для завантаження та підтверджує її для відкату.
 *
 * @param running Розділ, з якого запущено застосунок.
 * @return true після підтвердження, false у разі помилки вибору чи підтвердження.
 */
static bool confirmRunningPartition(const esp_partition_t* running)
{
  return esp_ota_set_boot_partition(running) == ESP_OK && esp_ota_mark_app_valid_cancel_rollback() == ESP_OK;
}

void FirmwareContext::startWriting(bool primary)
{
  const String path = _explorer.getEntryPath(_selected_name);
  const String& directory = _explorer.getPath();
  const size_t separator_length = directory == STR_ROOT ? 0 : 1;
  const size_t expected_length = directory.length() + separator_length + _selected_name.length();
  if (path.length() != expected_length)
  {
    showToast(STR_FAIL);
    return;
  }

  const esp_partition_t* running = esp_ota_get_running_partition();
  _target = esp_ota_get_next_update_partition(nullptr);
  _file_size = _fs.getFileSize(path.c_str());
  if (!running || !_target || _target == running || !_file_size || _file_size > _target->size)
  {
    showToast(WRITE_ERROR);
    return;
  }

  esp_ota_img_states_t state;
  const esp_err_t state_result = esp_ota_get_state_partition(running, &state);
  if ((state_result != ESP_OK && state_result != ESP_ERR_NOT_FOUND) ||
      (state_result == ESP_OK && state == ESP_OTA_IMG_PENDING_VERIFY) ||
      esp_ota_get_boot_partition() != running)
  {
    showToast(WRITE_ERROR);
    return;
  }

  _file = _fs.openFile(path.c_str(), STR_READ_MODE);
  if (_file)
    _buffer = static_cast<uint8_t*>(malloc(WRITE_SIZE));

  if (!_file || !_buffer)
  {
    releaseWritingResources();
    showToast(STR_FAIL);
    return;
  }

  _written = 0;
  if (state_result == ESP_ERR_NOT_FOUND && !confirmRunningPartition(running))
  {
    finishWriting(STR_FAIL);
    return;
  }

  const esp_err_t err = esp_ota_begin(_target, OTA_WITH_SEQUENTIAL_WRITES, &_ota_handle);
  if (err != ESP_OK)
  {
    log_e("%s%s", OTA_BEGIN_ERROR, esp_err_to_name(err));
    finishWriting(STR_FAIL);
    return;
  }

  _ota_active = true;
  _primary = primary;
  showProgress();
}

/**
 * @brief Видаляє метадані попереднього образу перед першим записом у розділ.
 *
 * @return true, якщо NVS очищено, або false, якщо запис прошивки слід припинити.
 */
static bool clearAlternativeMetadata()
{
  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE))
    return false;

  const bool cleared = prefs.clear();
  prefs.end();
  return cleared;
}

void FirmwareContext::handleWriting()
{
  if (_input.isReleased(BtnID::BTN_BACK))
  {
    finishWriting(CANCELED_MESSAGE);
    return;
  }

  const size_t remaining = _file_size - _written;
  const size_t length = remaining < WRITE_SIZE ? remaining : WRITE_SIZE;
  if (!_fs.readFromFileExact(_file, _buffer, length))
  {
    finishWriting(STR_FAIL);
    return;
  }

  // У режимі OTA_WITH_SEQUENTIAL_WRITES стирання починається з першого esp_ota_write.
  if (_written == 0)
  {
    if (!clearAlternativeMetadata())
    {
      finishWriting(NVS_ERROR);
      return;
    }

    _alternative_name = emptyString;
  }

  if (esp_ota_write(_ota_handle, _buffer, length) != ESP_OK)
  {
    finishWriting(STR_FAIL);
    return;
  }

  _written += length;
  _progress->setProgress((_written * PROGRESS_MAX) / _file_size);
  if (_written == _file_size)
    completeInstallation();
}

void FirmwareContext::completeInstallation()
{
  const esp_err_t result = esp_ota_end(_ota_handle);
  _ota_active = false;
  if (result != ESP_OK)
  {
    log_e("%s%s", OTA_END_ERROR, esp_err_to_name(result));
    finishWriting(STR_FAIL);
    return;
  }

  if (!_primary)
  {
    const bool saved = saveAlternative();
    if (saved)
      _alternative_name = _selected_name;

    finishWriting(saved ? STR_SUCCESS : NVS_ERROR);
    return;
  }

  if (esp_ota_set_boot_partition(_target) != ESP_OK)
  {
    finishWriting(STR_FAIL);
    return;
  }

  if (esp_ota_mark_app_valid_cancel_rollback() != ESP_OK)
  {
    if (!confirmRunningPartition(esp_ota_get_running_partition()))
      log_e("%s", RESTORE_PARTITION_ERROR);

    finishWriting(STR_FAIL);
    return;
  }

  releaseWritingResources();
  ESP.restart();
}

bool FirmwareContext::saveAlternative() const
{
  uint8_t digest[SHA256_SIZE];
  if (esp_partition_get_sha256(_target, digest) != ESP_OK)
    return false;

  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE))
    return false;

  const bool saved = prefs.putString(PARTITION_KEY, _target->label) > 0 &&
      prefs.putBytes(SHA256_KEY, digest, sizeof(digest)) == sizeof(digest) &&
      prefs.putString(NAME_KEY, _selected_name) > 0;
  prefs.end();
  return saved;
}

void FirmwareContext::finishWriting(const char* message)
{
  releaseWritingResources();
  if (_written == 0 && !_alternative_name.isEmpty() && !loadAlternative())
    _alternative_name = emptyString;

  showFiles();
  showToast(message);
}

void FirmwareContext::releaseWritingResources()
{
  if (_ota_active)
  {
    if (esp_ota_abort(_ota_handle) != ESP_OK)
      log_e("%s", OTA_ABORT_ERROR);

    _ota_active = false;
  }

  _fs.closeFile(_file);
  free(_buffer);
  _buffer = nullptr;
}

const esp_partition_t* FirmwareContext::loadAlternative()
{
  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, true))
    return nullptr;

  const String name = prefs.getString(NAME_KEY, emptyString);
  const String label = prefs.getString(PARTITION_KEY, emptyString);
  uint8_t expected[SHA256_SIZE];
  const size_t length = prefs.getBytes(SHA256_KEY, expected, sizeof(expected));
  prefs.end();

  if (name.isEmpty() || label.isEmpty() || length != sizeof(expected))
    return nullptr;

  const esp_partition_t* partition = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_ANY, label.c_str());
  uint8_t actual[SHA256_SIZE];
  if (!partition || partition == esp_ota_get_running_partition() ||
      esp_partition_get_sha256(partition, actual) != ESP_OK ||
      std::memcmp(expected, actual, sizeof(expected)) != 0)
    return nullptr;

  _alternative_name = name;
  return partition;
}

void FirmwareContext::bootAlternative()
{
#if !CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
  showToast(ROLLBACK_DISABLED);
  return;
#endif
  const esp_partition_t* partition = loadAlternative();
  if (!partition)
  {
    _alternative_name = emptyString;
    showFiles();
    showToast(STR_FAIL);
    return;
  }

  const esp_partition_t* running = esp_ota_get_running_partition();
  esp_ota_img_states_t state;
  if (!running || esp_ota_get_boot_partition() != running ||
      esp_ota_get_state_partition(running, &state) != ESP_OK ||
      (state != ESP_OTA_IMG_VALID && state != ESP_OTA_IMG_UNDEFINED) ||
      esp_ota_set_boot_partition(partition) != ESP_OK)
  {
    showToast(STR_FAIL);
    return;
  }

  if (!esp_ota_check_rollback_is_possible())
  {
    if (!confirmRunningPartition(running))
      log_e("%s", RESTORE_PARTITION_ERROR);

    showToast(ROLLBACK_UNAVAILABLE);
    return;
  }

  ESP.restart();
}
