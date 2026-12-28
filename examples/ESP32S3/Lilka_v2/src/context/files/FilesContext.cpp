#include "FilesContext.h"

#include <stdint.h>

#include <cstring>

#include "../WidgetCreator.h"
#include "./res/ico_audio.h"
#include "./res/ico_img.h"
#include "./res/ico_txt.h"
#include "context/editor/EditorContext.h"
#include "context/games/icons/jme_ico.h"
#include "context/games/jme/JmeLauncherContext.h"
#include "context/menu/MenuContext.h"
#include "context/mp3/Mp3Context.h"
#include "context/reader/ReaderContext.h"
#include "lib/qr/QR_Gen.h"
#include "manager/SettingsManager.h"
#include "manager/UsbManager.h"
#include "manager/WiFiManager.h"
#include "manager/res/BmpLoader.h"
#include "manager/res/JpegLoader.h"
#include "manager/res/PngLoader.h"
#include "util/string_util.h"
#include "widget/menu/item/MenuItem.h"
#include "widget/menu/item/ToggleItem.h"
#include "widget/progress/ProgressBar.h"

static constexpr uint16_t CONTEXT_MENU_MARGIN{2};
static constexpr uint16_t CONTEXT_SCROLLBAR_WIDTH{4};
static constexpr uint16_t CONTEXT_TOGGLE_WIDTH{24};
static constexpr uint16_t CONTEXT_TOGGLE_HEIGHT{12};
static constexpr unsigned long TASK_MESSAGE_INTERVAL_MS{1000UL};
static constexpr uint16_t FOOTER_HEIGHT{40};
static constexpr uint16_t CHILD_ID{1};
static constexpr uint16_t UI_GAP{2};
static constexpr uint16_t MENU_PADDING{4};
static constexpr uint8_t LABEL_PADDING{1};
static constexpr uint8_t CONTEXT_TOGGLE_RADIUS{4};
static constexpr uint8_t SETTINGS_TOGGLE_WIDTH{40};
static constexpr uint8_t SETTINGS_TOGGLE_HEIGHT{20};
static constexpr uint8_t SETTINGS_TOGGLE_RADIUS{7};
static constexpr uint8_t SETTINGS_ROWS{5};
static constexpr uint8_t INPUT_MARGIN{5};
static constexpr uint8_t INPUT_HEIGHT{40};
static constexpr uint8_t INPUT_RADIUS{3};
static constexpr uint8_t LARGE_TEXT_SIZE{2};
static constexpr uint8_t PROGRESS_LABEL_HEIGHT{32};
static constexpr uint8_t PROGRESS_HEIGHT{20};
static constexpr uint8_t PROGRESS_MARGIN{20};
static constexpr uint8_t PROGRESS_MAX{100};
static constexpr uint8_t QR_SCALE{3};
static constexpr uint8_t SERVER_HEADER_PADDING{4};
static constexpr uint32_t BYTES_PER_KB{1024};
static constexpr uint32_t BYTES_PER_MB{BYTES_PER_KB * 1024};
static constexpr const char* TASK_SUFFIXES[]{STR_EMPTY, ".", "..", "..."};
static constexpr size_t TASK_SUFFIX_COUNT = sizeof(TASK_SUFFIXES) / sizeof(TASK_SUFFIXES[0]);
// shortcut: ID пункту має 16 біт; для більших каталогів потрібні окремі індекси записів у DynamicMenu.
static constexpr size_t MAX_MENU_ENTRIES{UINT16_MAX};
static constexpr uint8_t NOTICE_WIDTH_REDUCTION{40};
static constexpr uint8_t NOTICE_HEIGHT_REDUCTION{100};
static constexpr char STR_POSITION_START[] = "[";
static constexpr char STR_POSITION_END[] = "]";
static constexpr char STR_EMPTY_POSITION[] = "[0/0]";
static constexpr char STR_NEW_FILE[] = "Новий файл";
static constexpr char STR_CREATE_FILE_MODE[] = "wx";
static constexpr char STR_READ[] = "Читати";
static constexpr char STR_PLAY[] = "Відтворити";
static constexpr char STR_SHOW_HIDDEN[] = "Показувати приховані";
static constexpr char STR_HEADER_SEPARATOR[] = ": ";
static constexpr char STR_SIZE_BYTES[] = "b";
static constexpr char STR_SIZE_KILOBYTES[] = "kb";
static constexpr char STR_SIZE_MEGABYTES[] = "mb";
static constexpr char STR_SCRIPT_EMPTY[] = "Скрипт порожній";
static constexpr char STR_ALLOC_ERROR[] = "Помилка виділення пам'яті";
static constexpr char STR_SCRIPT_READ_ERROR[] = "Не вдалося прочитати скрипт";
static constexpr char STR_AP_SETTINGS_ERROR[] = "Перевірте SSID і пароль файлового сервера";

static const char STR_SIZE[] = "File size:";

// Editable
static const char STR_CSV_EXT[] = ".csv";
static const char STR_LOG_EXT[] = ".log";
static const char STR_MD_EXT[] = ".md";

// Audio
static const char STR_M4A_EXT[] = ".m4a";
static const char STR_OGG_EXT[] = ".ogg";
static const char STR_ASX_EXT[] = ".asx";
static const char STR_PLS_EXT[] = ".pls";

// Image
static const char STR_BMP_EXT[] = ".bmp";

static const char STR_SET_WALLPP[] = "На шпалери";
static const char STR_BACK_IMPORT[] = "Отримати у фоні";
static constexpr char STR_USB_STORAGE[] = "USB-диск";
static constexpr char STR_SD_STORAGE[] = "SD-карта";
static constexpr char STR_USB_EJECT[] = "Від'єднати USB";
static constexpr char STR_CARD_READER[] = "Кардрідер";
static constexpr char STR_USB_WAIT_STATUS[] = "Підключіть накопичувач";
static constexpr char STR_USB_WAIT_SUB[] = "Вставте USB-флешку або\nкардрідер у порт USB";
static constexpr char STR_USB_WAIT_HINT[] = "BACK - скасувати";
static constexpr char STR_CARD_READER_STATUS[] = "SD-карта підключена";
static constexpr char STR_CARD_READER_SUB[] = "Карта доступна як USB-диск.\nПеред виходом виконайте\nбезпечне вилучення.";
static constexpr char STR_CARD_READER_DIRTY[] = "Перевірте карту на помилки!";
static constexpr char STR_CARD_READER_DIRTY_SUB[] =
    "Попередній вихід був аварійним.\n"
    "Linux: sudo umount /dev/sdX1\n"
    "sudo fsck.vfat -a /dev/sdX1\n"
    "Win: chkdsk X: /f";
static constexpr char STR_CARD_READER_EJECT_WARN[] = "Спочатку відключіть на ПК!";
static constexpr char STR_CARD_READER_EJECT_SUB[] = "Виконайте безпечне відключення\nв системі ПК, інакше можлива\nвтрата даних.";
static constexpr char STR_CARD_READER_FORCE_HINT[] = "BACK ще раз - вийти примусово";
static constexpr char STR_CARD_READER_EJECTED[] = "Диск відключено";
static constexpr char STR_CARD_READER_EJECTED_SUB[] = "Можна вийти з режиму\nкардрідера.";
static constexpr char STR_CARD_READER_EJECTED_DIRTY_SUB[] = "Диск відключено, але на карті\nзалишилася позначка помилки.";
static constexpr char STR_CARD_READER_HINT[] = "Відключіть на ПК, потім BACK";
static constexpr char STR_CARD_READER_EXIT_HINT[] = "Натисніть BACK для виходу";
static constexpr char STR_USB_DISCONNECTED[] = "USB від'єднано";
static constexpr char STR_WIPE[] = "Затерти";
static constexpr char STR_WIPING[] = "Затирання";
static constexpr char STR_CONFIRM_REMOVE_TITLE[] = "Видалення";
static constexpr char STR_CONFIRM_WIPE_TITLE[] = "Затирання";
static constexpr char STR_CONFIRM_REMOVE_FILE[] = "Файл буде видалено.";
static constexpr char STR_CONFIRM_REMOVE_DIR[] = "Каталог і весь його вміст\nбуде видалено.";
static constexpr char STR_CONFIRM_WIPE_FILE[] = "Файл буде перезаписано\nнулями та видалено.\nВідновлення неможливе.";
static constexpr char STR_CONFIRM_REMOVE_HINT[] = "OK - видалити  |  BACK - відміна";
static constexpr char STR_CONFIRM_WIPE_HINT[] = "OK - затерти  |  BACK - відміна";
static constexpr char STR_USB_PREFIX[] = "[USB ";
static constexpr uint16_t USB_CARD_MARGIN{14};
static constexpr uint16_t USB_CARD_HEIGHT{64};
static constexpr uint8_t USB_CARD_TOP_GAP{10};
static constexpr uint8_t USB_CARD_RADIUS{12};
static constexpr uint8_t USB_CARD_H_PADDING{10};
static constexpr uint8_t USB_HEADER_PADDING{8};
static constexpr uint8_t USB_SUB_GAP{8};
static constexpr uint8_t USB_HINT_PADDING{6};

/**
 * @brief Перевіряє підтримку текстовим редактором.
 *
 * @param filename Ім'я файлу.
 * @return true для редагованих форматів, false для решти.
 */
static bool isEditable(const char* filename)
{
  return endsWith(filename, STR_LUA_EXT) || endsWith(filename, STR_TXT_EXT) ||
      endsWith(filename, STR_CSV_EXT) || endsWith(filename, STR_LOG_EXT) || endsWith(filename, STR_MD_EXT);
}

/**
 * @brief Перевіряє підтримку відтворення окремого файлу.
 *
 * @param filename Ім'я файлу.
 * @return true для підтримуваного аудіо, false для решти.
 */
static bool isPlayable(const char* filename)
{
  return endsWith(filename, STR_MP3_EXT) || endsWith(filename, STR_FLAC_EXT) ||
      endsWith(filename, STR_AAC_EXT) || endsWith(filename, STR_FM_EXT);
}

/**
 * @brief Визначає, чи потрібна іконка аудіофайлу.
 *
 * @param filename Ім'я файлу.
 * @return true для аудіо та списків відтворення, false для решти.
 */
static bool isAudio(const char* filename)
{
  return isPlayable(filename) || endsWith(filename, STR_M4A_EXT) || endsWith(filename, STR_ASX_EXT) ||
      endsWith(filename, STR_PLS_EXT) || endsWith(filename, STR_OGG_EXT);
}

/**
 * @brief Перевіряє розширення архіву Java ME.
 *
 * @param filename Ім'я файлу.
 * @return true для JAR, false для решти файлів.
 */
static bool isJar(const char* filename)
{
  return endsWith(filename, STR_JAR_EXTENSIONS);
}

/**
 * @brief Перевіряє розширення PNG.
 *
 * @param filename Назва або шлях до файлу.
 * @return true для PNG, false для решти файлів.
 */
static bool isPng(const char* filename)
{
  return endsWith(filename, STR_PNG_EXT);
}

/**
 * @brief Перевіряє підтримку перегляду зображення.
 *
 * @param filename Ім'я файлу.
 * @return true для підтримуваного зображення, false для решти.
 */
static bool isImage(const char* filename)
{
  return isPng(filename) || endsWith(filename, STR_BMP_EXT) || endsWith(filename, STR_JPEG_EXT) ||
      endsWith(filename, STR_JPG_EXT);
}

bool FilesContext::loop()
{
  if (_editor_context)
  {
    if (!_editor_context->isReleased())
    {
      _editor_context->tick();
      return false;
    }

    delete _editor_context;
    _editor_context = nullptr;
    getLayout()->drawForced();
  }

  if (_lua_context)
  {
    if (!_lua_context->isReleased())
    {
      _lua_context->tick();
      return false;
    }

    const String message = _lua_context->getMsg();
    delete _lua_context;
    _lua_context = nullptr;
    if (!message.isEmpty())
      showScriptMessage(message);

    getLayout()->drawForced();
  }

  return true;
}

FilesContext::FilesContext()
{
  setCpuFrequency(FREQ_MAX);

  _dir_img = WidgetCreator::getFolderIcon();
  _ico_txt = _dir_img->clone(CHILD_ID);
  _ico_txt->setSrc(ICO_TXT);

  _ico_audio = _dir_img->clone(CHILD_ID);
  _ico_audio->setSrc(ICO_AUDIO);

  _ico_img = _dir_img->clone(CHILD_ID);
  _ico_img->setSrc(ICO_IMG);

  _ico_jar = _dir_img->clone(CHILD_ID);
  _ico_jar->setSrc(ICO_JAR.data());

  _explorer.setShowHidden(SettingsManager::get(STR_PREF_SHOW_HIDDEN, STR_FILE_SETTINGS_DIR) == STR_VALUE_ONE);
  if (_explorer.setRoot(STR_ROOT) != FileExplorer::OK)
  {
    if (_fs.isUsbMounted())
      openUsbStorage();
    else
      showSDErrTmpl();
    return;
  }

  showFilesTmpl();
  fillFilesTmpl();
}

FilesContext::~FilesContext()
{
  if (_usb.isCardReaderActive())
    _usb.stopCardReader();
  else if (!_keep_usb_host && _usb.isMscHostEnabled())
    _usb.disableMscHost();

  delete _dir_img;
  delete _ico_audio;
  delete _ico_txt;
  delete _ico_img;
  delete _ico_jar;
  delete _lua_context;
  delete _editor_context;
  delete _script_notice;
  free(_qr_img_buff);
  delete _preview_resource;
}

//-------------------------------------------------------------------------------------------

void FilesContext::showSDErrTmpl()
{
  WidgetCreator::StatusCardWidgets widgets{};
  EmptyLayout* layout = WidgetCreator::createNoSdCardLayout(STR_SD_STORAGE, &widgets);
  _msg_lbl = widgets.status;
  _usb_sub_lbl = widgets.subtitle;
  _usb_hint_lbl = widgets.hint;
  _state_handler = &FilesContext::handleSdErrorInput;
  setLayout(layout);
}

void FilesContext::showServerTmpl(const String& address)
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  String header_str = _server.getServerMode() == FileServer::SERVER_MODE_SEND ? STR_SHARE : STR_GET;
  header_str += STR_HEADER_SEPARATOR;
  header_str += address;

  Label* header = WidgetCreator::getStatusMsgLable(ID_MSG_LBL, header_str);
  layout->addWidget(header);
  header->setPos(DISPLAY_CUTOUT, DISPLAY_PADDING);
  header->setWidth(UI_WIDTH - DISPLAY_CUTOUT * 2);
  header->setHeight(header->getCharHgt() + SERVER_HEADER_PADDING);

  QR_Gen generator;
  _qr_img_buff = generator.generateQR(address.c_str(), QR_SCALE);
  if (_qr_img_buff)
  {
    const uint16_t width = generator.getImageWidth();
    Image* image = new Image(ID_QR_IMG);
    layout->addWidget(image);
    image->setWidth(width);
    image->setHeight(width);
    image->setSrc(_qr_img_buff);
    image->setPos((UI_WIDTH - width) / 2, (UI_HEIGHT - width) / 2);
  }

  _state_handler = &FilesContext::handleServerInput;
  setLayout(layout);
}

void FilesContext::showCopyingTmpl()
{
  IWidgetContainer* layout = WidgetCreator::getEmptyLayout();

  _msg_lbl = WidgetCreator::getStatusMsgLable(ID_MSG_LBL, STR_COPYING, LARGE_TEXT_SIZE);
  layout->addWidget(_msg_lbl);
  _msg_lbl->setHeight(PROGRESS_LABEL_HEIGHT);
  _msg_lbl->setPos(DISPLAY_CUTOUT, UI_HEIGHT / 2 - _msg_lbl->getHeight() - UI_GAP);

  _task_progress_bar = new ProgressBar(ID_PROGRESS);
  layout->addWidget(_task_progress_bar);
  _task_progress_bar->setBackColor(THEME_PROGRESS_BACK);
  _task_progress_bar->setProgressColor(THEME_PROGRESS_FILL);
  _task_progress_bar->setBorderColor(THEME_PROGRESS_BORDER);
  _task_progress_bar->setMax(PROGRESS_MAX);
  _task_progress_bar->setWidth(UI_WIDTH - 2 * PROGRESS_MARGIN);
  _task_progress_bar->setHeight(PROGRESS_HEIGHT);
  _task_progress_bar->setProgress(0);
  _task_progress_bar->setPos(PROGRESS_MARGIN, UI_HEIGHT / 2 + UI_GAP);

  _state_handler = &FilesContext::handleTaskInput;

  setLayout(layout);
}

void FilesContext::showTaskMessage(const char* message)
{
  IWidgetContainer* layout = WidgetCreator::getEmptyLayout();
  _task_progress_bar = nullptr;
  _msg_lbl = WidgetCreator::getStatusMsgLable(ID_MSG_LBL, message, LARGE_TEXT_SIZE);
  layout->addWidget(_msg_lbl);

  _state_handler = &FilesContext::handleTaskInput;
  setLayout(layout);
}

/**
 * @brief Додає підпис нижньої панелі з шириною за текстом.
 *
 * @param[in,out] layout Контейнер файлового менеджера.
 * @param id Ідентифікатор підпису.
 * @param text Початковий текст.
 * @return Підпис, який належить контейнеру.
 */
static Label* addFooterLabel(IWidgetContainer& layout, uint16_t id, const char* text)
{
  Label* label = new Label(id);
  layout.addWidget(label);
  label->setText(text);
  label->setTextColor(THEME_TEXT);
  label->setBackColor(COLOR_MAIN_BACK);
  label->initWidthToFit();
  return label;
}

void FilesContext::showFilesTmpl()
{
  IWidgetContainer* layout = WidgetCreator::getEmptyLayout();

  _scrollbar = new ScrollBar(ID_SCROLLBAR);
  _scrollbar->setSliderColor(THEME_SCROLLBAR_SLIDER);
  layout->addWidget(_scrollbar);
  _scrollbar->setWidth(SCROLLBAR_WIDTH);
  _scrollbar->setHeight(UI_HEIGHT - FOOTER_HEIGHT - DISPLAY_CUTOUT);
  _scrollbar->setPos(UI_WIDTH - SCROLLBAR_WIDTH, DISPLAY_CUTOUT);
  _scrollbar->setBackColor(COLOR_MAIN_BACK);

  Label* size_title_lbl = addFooterLabel(*layout, ID_SIZE_TITLE_LBL, STR_SIZE);
  size_title_lbl->setPos(DISPLAY_CUTOUT, UI_HEIGHT - size_title_lbl->getHeight() * 2 - UI_GAP);

  _file_size_lbl = addFooterLabel(*layout, ID_SIZE_LBL, STR_VALUE_ZERO);
  _file_size_lbl->setPos(size_title_lbl->getXPos() + size_title_lbl->getWidth() + UI_GAP, size_title_lbl->getYPos());

  _file_pos_lbl = addFooterLabel(*layout, ID_FILE_POS_LBL, STR_EMPTY_POSITION);
  _file_pos_lbl->setPos(DISPLAY_CUTOUT, UI_HEIGHT - _file_pos_lbl->getHeight() - UI_GAP);

  _files_list = WidgetCreator::getDynamicMenu(ID_DYNAMIC_MENU);
  layout->addWidget(_files_list);
  _files_list->setPos(0, DISPLAY_CUTOUT);
  _files_list->setHeight(_file_size_lbl->getYPos() - DISPLAY_CUTOUT - UI_GAP);
  _files_list->setItemHeight((_files_list->getHeight() - UI_GAP) / MENU_ITEMS_NUM);
  _files_list->setWidth(UI_WIDTH - SCROLLBAR_WIDTH);

  _files_list->setOnNextItemsLoadHandler(onNextItemsLoad, this);
  _files_list->setOnPrevItemsLoadHandler(onPrevItemsLoad, this);

  _state_handler = &FilesContext::handleNavigationInput;

  setLayout(layout);
}

//-------------------------------------------------------------------------------------------

void FilesContext::addEntryCommands(const FileInfo& entry)
{
  if (entry.isDir())
  {
    addContextMenuItem(ID_ITEM_PLAY_DIR, STR_PLAY);
  }
  else
  {
    if (entry.nameEndsWith(STR_TXT_EXT))
    {
      addContextMenuItem(ID_ITEM_READ, STR_READ);
    }
    else if (entry.nameEndsWith(STR_LUA_EXT))
    {
      addContextMenuItem(ID_ITEM_EXECUTE, STR_EXECUTE);
    }
    else if (isJar(entry.getName()))
    {
      addContextMenuItem(ID_ITEM_JME, STR_EXECUTE);
    }
    else if (entry.nameEndsWith(STR_BMP_EXT))
    {
      const String path = _explorer.getEntryPath(entry.getName());
      FILE* file = _fs.openFile(path.c_str(), STR_READ_MODE);
      if (file)
      {
        BmpLoader::BmpHeader header;
        const bool valid = BmpLoader::checkBmpFile(file, header);
        _fs.closeFile(file);
        if (valid)
          addContextMenuItem(ID_ITEM_SET_WALLPP, STR_SET_WALLPP);
      }
    }
    else if (isImage(entry.getName()))
    {
      addContextMenuItem(ID_ITEM_SET_WALLPP, STR_SET_WALLPP);
    }

    addContextMenuItem(ID_ITEM_COPY, STR_COPY);
  }

  addContextMenuItem(ID_ITEM_RENAME, STR_RENAME);
  addContextMenuItem(ID_ITEM_MOVE, STR_MOVE);
  addContextMenuItem(ID_ITEM_REMOVE, STR_DELETE);
  if (!entry.isDir())
    addContextMenuItem(ID_ITEM_WIPE, STR_WIPE);
}

/**
 * @brief Створює пункт із перемикачем у стилі файлового менеджера.
 *
 * @param id Ідентифікатор пункту.
 * @param enabled Початковий стан перемикача.
 * @return Новий пункт для додавання в меню.
 */
static ToggleItem* createToggleItem(uint16_t id, bool enabled)
{
  ToggleItem* item = new ToggleItem(id);
  item->setBackColor(COLOR_MENU_ITEM);
  item->setFocusBorderColor(THEME_FOCUS_BORDER);
  item->setFocusBackColor(COLOR_FOCUS_BACK);
  item->setChangingBorder(true);
  item->setChangingBack(true);
  ToggleSwitch* toggle = item->getToggle();
  toggle->setLeverColor(THEME_TOGGLE_LEVER);
  toggle->setOnColor(THEME_TOGGLE_ON);
  toggle->setOffColor(THEME_TOGGLE_OFF);
  toggle->setOn(enabled);
  return item;
}

void FilesContext::showContextMenu()
{
  _state_handler = &FilesContext::handleMenuInput;
  _files_list->disable();

  _context_menu = WidgetCreator::getContextMenu(ID_CNTXT_MENU);
  getLayout()->addWidget(_context_menu);

  if (!_source_path.isEmpty())
    addContextMenuItem(ID_ITEM_PASTE, STR_PASTE);

  addContextMenuItem(ID_ITEM_NEW_DIR, STR_NEW_DIR);
  addContextMenuItem(ID_ITEM_NEW_FILE, STR_NEW_FILE);

  const uint16_t id = _files_list->getCurrItemID();
  if (id > 0 && id <= _files.size())
    addEntryCommands(_files[id - 1]);

  addContextMenuItem(ID_ITEM_IMPORT, STR_GET);
  addContextMenuItem(ID_ITEM_EXPORT, STR_SHARE);

  ToggleItem* import_back_item = createToggleItem(ID_ITEM_BACK_IMPORT, _server.isWorking());
  _context_menu->addItem(import_back_item);

  Label* import_back_lbl = WidgetCreator::getItemLabel(STR_BACK_IMPORT, font_9x15);
  import_back_item->setLabel(import_back_lbl);
  import_back_lbl->setHPadding(LABEL_PADDING);
  import_back_lbl->setFullAutoscroll(false);

  ToggleSwitch* import_back_toggle = import_back_item->getToggle();
  import_back_toggle->setWidth(CONTEXT_TOGGLE_WIDTH);
  import_back_toggle->setHeight(CONTEXT_TOGGLE_HEIGHT);
  import_back_toggle->setCornerRadius(CONTEXT_TOGGLE_RADIUS);

  addContextMenuItem(ID_ITEM_USB_STORAGE, _on_usb ? STR_SD_STORAGE : STR_USB_STORAGE);
  if (_usb.isMscHostEnabled())
    addContextMenuItem(ID_ITEM_USB_EJECT, STR_USB_EJECT);

  if (!_server.isWorking() && !_fs.isWorking())
    addContextMenuItem(ID_ITEM_CARD_READER, STR_CARD_READER);

  addContextMenuItem(ID_ITEM_UPDATE, STR_UPDATE);
  addContextMenuItem(ID_ITEM_SETTINGS, STR_PREFERENCES);

  const uint16_t menu_bottom = _file_size_lbl->getYPos() - CONTEXT_MENU_MARGIN;
  const uint16_t available_height = menu_bottom - DISPLAY_CUTOUT;
  const uint16_t max_items = (available_height - MENU_PADDING) / _context_menu->getItemHeight();
  const uint16_t visible_items = _context_menu->getSize() < max_items ? _context_menu->getSize() : max_items;
  const uint16_t menu_height = visible_items * _context_menu->getItemHeight() + MENU_PADDING;
  const uint16_t scrollbar_x = UI_WIDTH - CONTEXT_MENU_MARGIN - CONTEXT_SCROLLBAR_WIDTH;
  const uint16_t menu_y = menu_bottom - menu_height;
  _context_menu->setHeight(menu_height);
  _context_menu->setPos(scrollbar_x - CONTEXT_MENU_MARGIN - _context_menu->getWidth(), menu_y);

  _context_scrollbar = new ScrollBar(ID_CONTEXT_SCROLLBAR);
  _context_scrollbar->setSliderColor(THEME_SCROLLBAR_SLIDER);
  getLayout()->addWidget(_context_scrollbar);
  _context_scrollbar->setWidth(CONTEXT_SCROLLBAR_WIDTH);
  _context_scrollbar->setHeight(menu_height);
  _context_scrollbar->setPos(scrollbar_x, menu_y);
  _context_scrollbar->setBackColor(COLOR_MAIN_BACK);
  _context_scrollbar->setMax(_context_menu->getSize());
  _context_scrollbar->setValue(_context_menu->getCurrFocusPos());
}

void FilesContext::addContextMenuItem(uint16_t id, const char* text)
{
  MenuItem* item = WidgetCreator::getMenuItem(id);
  _context_menu->addItem(item);
  Label* label = WidgetCreator::getItemLabel(text, font_9x15);
  item->setLabel(label);
  label->setHPadding(LABEL_PADDING);
}

void FilesContext::hideContextMenu()
{
  getLayout()->delWidgetByID(ID_CNTXT_MENU);
  getLayout()->delWidgetByID(ID_CONTEXT_SCROLLBAR);
  _context_menu = nullptr;
  _context_scrollbar = nullptr;
  _state_handler = &FilesContext::handleNavigationInput;
  _files_list->enable();
}

void FilesContext::showSettings()
{
  _settings_selected_name = _files_list->getCurrItemText();
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  _settings_menu = new FixedMenu(ID_CNTXT_MENU);
  layout->addWidget(_settings_menu);
  _settings_menu->setBackColor(COLOR_MENU_ITEM);
  _settings_menu->setWidth(UI_WIDTH);
  _settings_menu->setHeight(UI_HEIGHT - DISPLAY_CUTOUT * 2);
  _settings_menu->setPos(0, DISPLAY_CUTOUT);
  _settings_menu->setItemHeight((_settings_menu->getHeight() - UI_GAP) / SETTINGS_ROWS);

  ToggleItem* item = createToggleItem(ID_ITEM_SHOW_HIDDEN, _explorer.isShowingHidden());
  _settings_menu->addItem(item);
  item->setLabel(WidgetCreator::getItemLabel(STR_SHOW_HIDDEN, font_10x20));
  ToggleSwitch* toggle = item->getToggle();
  toggle->setWidth(SETTINGS_TOGGLE_WIDTH);
  toggle->setHeight(SETTINGS_TOGGLE_HEIGHT);
  toggle->setCornerRadius(SETTINGS_TOGGLE_RADIUS);
  _state_handler = &FilesContext::handleSettingsInput;
  setLayout(layout);
}

//-------------------------------------------------------------------------------------------

void FilesContext::showDialog(ItemId command)
{
  IWidgetContainer* layout = WidgetCreator::getEmptyLayout();

  _dialog_txt = new TextBox(ID_DIALOG_TXT);
  _dialog_txt->setHintColor(THEME_INPUT_HINT);
  _dialog_txt->setHPadding(INPUT_MARGIN);
  _dialog_txt->setWidth(UI_WIDTH - 2 * INPUT_MARGIN);
  _dialog_txt->setHeight(INPUT_HEIGHT);
  _dialog_txt->setBackColor(THEME_INPUT_BACK);
  _dialog_txt->setTextColor(THEME_INPUT_TEXT);
  _dialog_txt->setTextSize(LARGE_TEXT_SIZE);
  _dialog_txt->setPos(INPUT_MARGIN, DISPLAY_CUTOUT);
  _dialog_txt->setCornerRadius(INPUT_RADIUS);

  _dialog_command = command;
  if (command == ID_ITEM_RENAME)
  {
    _old_name = _files_list->getCurrItemText();
    _dialog_txt->setText(_old_name);
  }

  _keyboard = _input_keyboard.createDialog(ID_KEYBOARD);
  _keyboard->setPos(0, _dialog_txt->getBottomYPos() + 5);

  layout->addWidget(_dialog_txt);
  layout->addWidget(_keyboard);

  _state_handler = &FilesContext::handleDialogInput;
  setLayout(layout);
}

void FilesContext::handleDialogInput()
{
  const auto action = _input_keyboard.handleDialog(*_keyboard, *_dialog_txt, [](const String&, const String& key)
                                                   { return !strchr(STR_INVALID_FILENAME_CHARS, key[0]); });
  if (action == InputKeyboard::Action::NONE)
    return;

  bool saved = false;
  if (action == InputKeyboard::Action::SUBMIT)
  {
    const String& name = _dialog_txt->getText();
    if (_dialog_command == ID_ITEM_RENAME)
    {
      saved = _explorer.rename(_old_name, name);
    }
    else if (_dialog_command == ID_ITEM_NEW_DIR)
    {
      saved = _explorer.createDir(name);
    }
    else if (_dialog_command == ID_ITEM_NEW_FILE)
    {
      const String path = _explorer.getEntryPath(name);
      if (!path.isEmpty() && !_fs.existsSilently(path.c_str()))
      {
        FILE* file = _fs.openFile(path.c_str(), STR_CREATE_FILE_MODE);
        saved = file && _fs.closeFile(file);
      }
    }

    showResultToast(saved);
  }

  _old_name = emptyString;
  showFilesTmpl();
  if (saved)
    indexCurDir();

  fillFilesTmpl();
}

void FilesContext::pasteFile()
{
  if (_transfer_command == ID_ITEM_MOVE)
  {
    const bool moved = _explorer.move(_source_path, _source_name);
    if (moved)
    {
      indexCurDir();
      fillFilesTmpl();
      hideContextMenu();
    }
    showResultToast(moved);
  }
  else
  {
    startFileTask(ID_ITEM_COPY);
  }

  _source_path = emptyString;
  _source_name = emptyString;
}

void FilesContext::showConfirmRemoveTmpl(ItemId command)
{
  const uint16_t id = _files_list->getCurrItemID();
  if (id == 0 || id > _files.size())
  {
    hideContextMenu();
    return;
  }

  _confirm_command = command;
  _confirm_pos = id - 1;
  _confirm_name = _files[_confirm_pos].getName();
  const bool is_dir = _files[_confirm_pos].isDir();
  const bool wiping = command == ID_ITEM_WIPE;

  const char* title = wiping ? STR_CONFIRM_WIPE_TITLE : STR_CONFIRM_REMOVE_TITLE;
  const char* subtitle = wiping ? STR_CONFIRM_WIPE_FILE : (is_dir ? STR_CONFIRM_REMOVE_DIR : STR_CONFIRM_REMOVE_FILE);
  const char* hint = wiping ? STR_CONFIRM_WIPE_HINT : STR_CONFIRM_REMOVE_HINT;

  _state_handler = &FilesContext::handleConfirmRemoveInput;
  setLayout(WidgetCreator::createStatusCardLayout(title, _confirm_name.c_str(), subtitle, hint, THEME_ERROR));
}

void FilesContext::handleConfirmRemoveInput()
{
  const Action action = readAction();
  if (action == Action::OK)
  {
    startFileTask(_confirm_command);
  }
  else if (action == Action::BACK)
  {
    showFilesTmpl();
    fillFilesTmpl(_confirm_pos);
  }
}

void FilesContext::startFileTask(ItemId command)
{
  const bool copying = command == ID_ITEM_COPY;
  const bool wiping = command == ID_ITEM_WIPE;
  if (_fs.isWorking())
  {
    if (!copying)
    {
      showFilesTmpl();
      fillFilesTmpl(_confirm_pos);
    }
    showResultToast(false);
    return;
  }

  const bool started = copying ? _explorer.startCopyingFile(_source_path, _source_name) :
                                 (wiping ? _explorer.startWiping(_confirm_name) : _explorer.startRemoving(_confirm_name));
  if (!started)
  {
    if (!copying)
    {
      showFilesTmpl();
      fillFilesTmpl(_confirm_pos);
    }
    showResultToast(false);
    return;
  }

  if (copying)
  {
    showCopyingTmpl();
    return;
  }

  _remove_pos = _confirm_pos;
  _removal_pending = true;
  showTaskMessage(wiping ? STR_WIPING : STR_REMOVING);
}

//-------------------------------------------------------------------------------------------

void FilesContext::update()
{
  (this->*_state_handler)();
}

void FilesContext::handleSdErrorInput()
{
  if (_input.isReleased(BtnID::BTN_OK))
  {
    if (_fs.isUsbMounted())
    {
      openUsbStorage();
    }
    else if (_usb.enableMscHost())
    {
      if (_fs.isUsbMounted())
        openUsbStorage();
      else
        showUsbWaitTmpl();
    }
    else
    {
      showResultToast(false);
    }
  }
  else if (_input.isReleased(BtnID::BTN_BACK))
  {
    openContext(new MenuContext());
  }
}

FilesContext::Action FilesContext::readAction() const
{
  if (_input.isPressed(BtnID::BTN_OK))
    return Action::HOLD_OK;

  if (_input.isPressed(BtnID::BTN_BACK))
    return Action::HOLD_BACK;

  if (_input.isHolded(BtnID::BTN_UP))
    return Action::UP;

  if (_input.isHolded(BtnID::BTN_DOWN))
    return Action::DOWN;

  if (_input.isHolded(BtnID::BTN_RIGHT))
    return Action::RIGHT;

  if (_input.isHolded(BtnID::BTN_LEFT))
    return Action::LEFT;

  if (_input.isReleased(BtnID::BTN_OK))
    return Action::OK;

  if (_input.isReleased(BtnID::BTN_BACK))
    return Action::BACK;

  return Action::NONE;
}

void FilesContext::handleTaskInput()
{
  const Action action = readAction();
  if (!_fs.isWorking())
  {
    finishTaskState(_fs.lastTaskResult());
    return;
  }

  if (action == Action::BACK && !_canceling)
  {
    _canceling = true;
    showTaskMessage(STR_CANCELING);
    _fs.cancel();
  }

  if (_task_progress_bar)
  {
    _task_progress_bar->setProgress(_fs.getCopyProgress());
    return;
  }

  if (millis() - _upd_msg_time <= TASK_MESSAGE_INTERVAL_MS)
    return;

  _upd_msg_time = millis();
  _upd_counter = (_upd_counter + 1) % TASK_SUFFIX_COUNT;
  String message = _canceling ? STR_CANCELING : (_confirm_command == ID_ITEM_WIPE ? STR_WIPING : STR_REMOVING);
  message += TASK_SUFFIXES[_upd_counter];
  _msg_lbl->setText(message);
}

void FilesContext::handleNavigationInput()
{
  if (_on_usb && !_fs.isUsbMounted())
  {
    if (FileManager::isUsbPath(_source_path.c_str()))
    {
      _source_path = emptyString;
      _source_name = emptyString;
    }

    openSdStorage();
    showToast(STR_USB_DISCONNECTED, TOAST_LENGTH_SHORT);
    return;
  }

  const Action action = readAction();
  switch (action)
  {
    case Action::HOLD_OK:
      showContextMenu();
      break;
    case Action::HOLD_BACK:
      openContext(new MenuContext());
      break;
    case Action::BACK:
      openParentDirectory();
      break;

    case Action::UP:
    case Action::DOWN:
    {
      const bool moved = action == Action::UP ? _files_list->focusUp() : _files_list->focusDown();
      if (moved)
      {
        updateFileInfo();
        if (action == Action::UP)
          _scrollbar->scrollUp();
        else
          _scrollbar->scrollDown();
      }
      break;
    }

    case Action::OK:
    {
      const uint16_t id = _files_list->getCurrItemID();
      if (!id || id > _files.size())
        return;

      if (!_files[id - 1].isDir())
      {
        openSelectedFile();
        return;
      }

      const FileExplorer::Result open_res = _explorer.openChild(_files[id - 1].getName());
      if (open_res != FileExplorer::OK)
      {
        if (_on_usb && (open_res == FileExplorer::READ_ERROR || open_res == FileExplorer::NOT_MOUNTED))
          ejectUsbStorage();
        else
          showResultToast(false);
        return;
      }

      _dir_positions.push_back(id - 1);
      fillFilesTmpl();
      break;
    }

    default:
      break;
  }
}

void FilesContext::handleMenuInput()
{
  switch (readAction())
  {
    case Action::UP:
      _context_menu->focusUp();
      break;
    case Action::DOWN:
      _context_menu->focusDown();
      break;
    case Action::OK:
      selectMenuItem();
      return;
    case Action::BACK:
      hideContextMenu();
      return;
    default:
      return;
  }

  _context_scrollbar->setValue(_context_menu->getCurrFocusPos());
}

void FilesContext::selectMenuItem()
{
  const ItemId command = static_cast<ItemId>(_context_menu->getCurrItemID());
  switch (command)
  {
    case ID_ITEM_SETTINGS:
      showSettings();
      break;
    case ID_ITEM_REMOVE:
    case ID_ITEM_WIPE:
      showConfirmRemoveTmpl(command);
      break;
    case ID_ITEM_PASTE:
      pasteFile();
      break;
    case ID_ITEM_IMPORT:
      startFileServer(FileServer::SERVER_MODE_RECEIVE);
      break;
    case ID_ITEM_EXPORT:
      startFileServer(FileServer::SERVER_MODE_SEND);
      break;
    case ID_ITEM_EXECUTE:
      executeScript();
      break;
    case ID_ITEM_SET_WALLPP:
      saveWallpaperSettings();
      break;

    case ID_ITEM_UPDATE:
      hideContextMenu();
      indexCurDir();
      fillFilesTmpl();
      break;

    case ID_ITEM_MOVE:
    case ID_ITEM_COPY:
      _transfer_command = command;
      _source_name = _files_list->getCurrItemText();
      _source_path = _explorer.getEntryPath(_source_name);
      if (_source_path.isEmpty())
        showResultToast(false);

      hideContextMenu();
      break;

    case ID_ITEM_NEW_DIR:
    case ID_ITEM_NEW_FILE:
    case ID_ITEM_RENAME:
      showDialog(command);
      break;

    case ID_ITEM_BACK_IMPORT:
      hideContextMenu();
      if (_server.isWorking())
        _server.stop();
      else
        startFileServer(FileServer::SERVER_MODE_RECEIVE, true);
      break;

    case ID_ITEM_READ:
      _keep_usb_host = _on_usb;
      openContext(new ReaderContext(_explorer.getPath(), _files_list->getCurrItemText()));
      break;

    case ID_ITEM_JME:
      openSelectedFile();
      break;

    case ID_ITEM_PLAY_DIR:
      _gui_enabled = false;
      _keep_usb_host = _on_usb;
      openContext(new Mp3Context(_explorer.getEntryPath(_files_list->getCurrItemText())));
      break;

    case ID_ITEM_USB_STORAGE:
      hideContextMenu();
      if (_on_usb)
      {
        openSdStorage();
      }
      else if (_fs.isUsbMounted())
      {
        openUsbStorage();
      }
      else if (_usb.enableMscHost())
      {
        if (_fs.isUsbMounted())
          openUsbStorage();
        else
          showUsbWaitTmpl();
      }
      else
      {
        showResultToast(false);
      }
      break;

    case ID_ITEM_USB_EJECT:
      hideContextMenu();
      ejectUsbStorage();
      break;

    case ID_ITEM_CARD_READER:
      hideContextMenu();
      startCardReader();
      break;

    default:
      break;
  }
}

void FilesContext::handleSettingsInput()
{
  const Action action = readAction();
  if (action == Action::UP)
  {
    _settings_menu->focusUp();
  }
  else if (action == Action::DOWN)
  {
    _settings_menu->focusDown();
  }
  else if (action == Action::OK)
  {
    const bool show_hidden = !_explorer.isShowingHidden();
    if (!SettingsManager::set(STR_PREF_SHOW_HIDDEN, show_hidden ? STR_VALUE_ONE : STR_VALUE_ZERO, STR_FILE_SETTINGS_DIR))
    {
      showToast(STR_FAIL);
      return;
    }

    _explorer.setShowHidden(show_hidden);
    _settings_menu->getCurrItem()->castTo<ToggleItem>()->setOn(show_hidden);
    if (_explorer.refresh() != FileExplorer::OK)
      showToast(STR_FAIL);
  }
  else if (action == Action::BACK)
  {
    const uint16_t file_pos = findEntryPosition(_settings_selected_name, 0);
    _settings_selected_name = emptyString;
    showFilesTmpl();
    fillFilesTmpl(file_pos);
  }
}

void FilesContext::handleNotificationInput()
{
  if (readAction() != Action::OK)
    return;

  hideNotification();
  delete _script_notice;
  _script_notice = nullptr;
  _state_handler = &FilesContext::handleNavigationInput;
}

void FilesContext::handlePreviewInput()
{
  if (readAction() != Action::BACK)
    return;

  showFilesTmpl();
  delete _preview_resource;
  _preview_resource = nullptr;
  fillFilesTmpl(_preview_file_pos);
}

void FilesContext::openSelectedFile()
{
  const String name = _files_list->getCurrItemText();

  if (isImage(name.c_str()))
  {
    showImagePreview(_explorer.getEntryPath(name));
    return;
  }

  if (isPlayable(name.c_str()))
  {
    _gui_enabled = false;
    _keep_usb_host = _on_usb;
    openContext(new Mp3Context(_explorer.getPath(), name));
    return;
  }

  if (isJar(name.c_str()))
  {
    _gui_enabled = false;
    _keep_usb_host = _on_usb;
    openContext(new JmeLauncherContext(_explorer.getPath(), name));
    return;
  }

  if (!isEditable(name.c_str()))
    return;

  const String path = _explorer.getEntryPath(name);
  _editor_context = new EditorContext(path);
  if (!_editor_context->isReady())
  {
    delete _editor_context;
    _editor_context = nullptr;
    showResultToast(false);
  }
}

/**
 * @brief Завантажує зображення для перегляду або перевірки шпалер.
 *
 * @param path Шлях до підтримуваного зображення.
 * @return Ресурс зображення або nullptr у разі помилки.
 */
static ImageResource* loadImage(const char* path)
{
  if (isPng(path))
    return PngLoader().load(path);

  if (endsWith(path, STR_BMP_EXT))
    return BmpLoader().load(path);

  return JpegLoader().load(path);
}

void FilesContext::showImagePreview(const String& path)
{
  _preview_resource = loadImage(path.c_str());
  if (!_preview_resource)
  {
    showResultToast(false);
    return;
  }

  _preview_file_pos = _files_list->getCurrItemID() - 1;

  IWidgetContainer* layout = WidgetCreator::getEmptyLayout();
  Image* image = new Image(CHILD_ID);
  image->setWidth(_preview_resource->getWidth());
  image->setHeight(_preview_resource->getHeight());
  image->setTransparent(isPng(path.c_str()));
  image->setSrc(static_cast<const uint16_t*>(_preview_resource->getData()));
  image->setPos(image->getWidth() < UI_WIDTH ? (UI_WIDTH - image->getWidth()) / 2 : 0,
                image->getHeight() < UI_HEIGHT ? (UI_HEIGHT - image->getHeight()) / 2 : 0);
  layout->addWidget(image);

  _state_handler = &FilesContext::handlePreviewInput;
  setLayout(layout);
}

void FilesContext::updateFileInfo()
{
  const uint16_t id = _files_list->getCurrItemID();
  size_t bytes = 0;
  if (id && id <= _files.size() && !_files[id - 1].isDir())
  {
    const String path = _explorer.getEntryPath(_files_list->getCurrItemText());
    bytes = _fs.getFileSize(path.c_str());
  }

  float size = static_cast<float>(bytes);
  const char* unit = STR_SIZE_BYTES;
  if (bytes >= BYTES_PER_MB)
  {
    size /= BYTES_PER_MB;
    unit = STR_SIZE_MEGABYTES;
  }
  else if (bytes >= BYTES_PER_KB)
  {
    size /= BYTES_PER_KB;
    unit = STR_SIZE_KILOBYTES;
  }

  String size_text(size);
  size_text += unit;
  _file_size_lbl->setText(size_text);
  _file_size_lbl->updateWidthToFit();

  String pos = _on_usb ? STR_USB_PREFIX : STR_POSITION_START;
  pos += id;
  pos += STR_ROOT;
  pos += _files.size();
  pos += STR_POSITION_END;
  _file_pos_lbl->setText(pos);
  _file_pos_lbl->updateWidthToFit();
}

void FilesContext::openParentDirectory()
{
  const String& path = _explorer.getPath();
  if (_on_usb && path == FileManager::USB_MOUNTPOINT)
  {
    if (_fs.isMounted())
      openSdStorage();
    else
      openContext(new MenuContext());
    return;
  }

  if (path == STR_ROOT)
  {
    openContext(new MenuContext());
    return;
  }

  const String previous_dir = path.substring(path.lastIndexOf('/') + 1);
  const FileExplorer::Result parent_res = _explorer.openParent();
  if (parent_res != FileExplorer::OK)
  {
    if (_on_usb && (parent_res == FileExplorer::READ_ERROR || parent_res == FileExplorer::NOT_MOUNTED))
      ejectUsbStorage();
    else
      showResultToast(false);
    return;
  }

  uint16_t file_pos = 0;
  if (!_dir_positions.empty())
  {
    file_pos = _dir_positions.back();
    _dir_positions.pop_back();
  }

  fillFilesTmpl(findEntryPosition(previous_dir, file_pos));
}

uint16_t FilesContext::findEntryPosition(const String& name, uint16_t fallback) const
{
  for (size_t i = 0; i < _files.size() && i < MAX_MENU_ENTRIES; ++i)
    if (name == _files[i].getName())
      return static_cast<uint16_t>(i);

  return fallback;
}

void FilesContext::indexCurDir()
{
  const FileExplorer::Result result = _explorer.refresh();
  if (result != FileExplorer::OK)
  {
    if (_on_usb && (result == FileExplorer::READ_ERROR || result == FileExplorer::NOT_MOUNTED))
      ejectUsbStorage();
    else
      showResultToast(false);
  }
}

void FilesContext::fillFilesTmpl(uint16_t file_pos)
{
  _files_list->delWidgets();

  std::vector<MenuItem*> items;

  if (_files.empty())
    file_pos = 0;
  else if (file_pos >= _files.size())
    file_pos = _files.size() - 1;

  const uint16_t page_size = _files_list->getItemsPerPage();
  const uint16_t page_start = page_size ? (file_pos / page_size) * page_size : 0;
  makeMenuFilesItems(items, page_start, page_size);

  for (MenuItem* item : items)
    _files_list->addItem(item);

  for (uint16_t i = page_start; i < file_pos; ++i)
    _files_list->focusDown();

  _scrollbar->setMax(_files.size() > MAX_MENU_ENTRIES ? MAX_MENU_ENTRIES : _files.size());
  _scrollbar->setValue(file_pos);

  updateFileInfo();
}

void FilesContext::startFileServer(FileServer::ServerMode mode, bool in_back)
{
  if (!_wifi.isConnected())
  {
    const String ssid = SettingsManager::get(STR_PREF_FS_AP_SSID);
    const String pwd = SettingsManager::get(STR_PREF_FS_AP_PWD);
    if (ssid.isEmpty() || pwd.isEmpty())
    {
      showToast(STR_AP_SETTINGS_ERROR);
      return;
    }

    _server.setSSID(ssid.c_str());
    _server.setPWD(pwd.c_str());
  }
  else
  {
    _server.setSSID(nullptr);
    _server.setPWD(nullptr);
  }

  const String& directory = _explorer.getPath();
  const char* server_path = directory == STR_ROOT ? STR_EMPTY : directory.c_str();
  if (!_server.begin(server_path, mode))
  {
    showToast(STR_FAIL);
    return;
  }

  _server.setReplaceFile(in_back);
  if (in_back)
    showToast(STR_SUCCESS);
  else
    showServerTmpl(_server.getAddress());
}

void FilesContext::handleServerInput()
{
  if (readAction() != Action::BACK)
    return;

  _server.stop();

  showFilesTmpl();
  indexCurDir();
  fillFilesTmpl();

  free(_qr_img_buff);
  _qr_img_buff = nullptr;
}

void FilesContext::finishTaskState(bool result)
{
  _task_progress_bar = nullptr;
  _canceling = false;
  showResultToast(result);

  uint16_t file_pos = 0;
  if (_removal_pending)
  {
    file_pos = _remove_pos;
    if (result && file_pos > 0)
      --file_pos;
    _removal_pending = false;
  }

  const bool was_on_usb = _on_usb;
  indexCurDir();
  if (was_on_usb && !_on_usb)
    return;

  showFilesTmpl();
  fillFilesTmpl(file_pos);
}

//-------------------------------------------------------------------------------------------

void FilesContext::makeMenuFilesItems(std::vector<MenuItem*>& items, uint16_t file_pos, uint8_t size)
{
  if (file_pos >= _files.size())
    return;

  const size_t page_end = static_cast<size_t>(file_pos) + size;
  const size_t entry_count = _files.size() > MAX_MENU_ENTRIES ? MAX_MENU_ENTRIES : _files.size();
  const size_t read_to = page_end < entry_count ? page_end : entry_count;

  items.clear();
  items.reserve(read_to - file_pos);

  for (size_t i = file_pos; i < read_to; ++i)
  {
    MenuItem* item = WidgetCreator::getMenuItem(i + 1);
    items.push_back(item);

    Label* lbl = new Label(CHILD_ID);
    lbl->setTextColor(THEME_TEXT);
    item->setLabel(lbl);
    lbl->setAutoscrollInFocus(true);
    lbl->setFont(font_9x15);

    const char* filename = _files[i].getName();
    if (_files[i].isDir())
      item->setImage(_dir_img->clone(CHILD_ID));
    else if (isEditable(filename))
      item->setImage(_ico_txt->clone(CHILD_ID));
    else if (isAudio(filename))
      item->setImage(_ico_audio->clone(CHILD_ID));
    else if (isImage(filename))
      item->setImage(_ico_img->clone(CHILD_ID));
    else if (isJar(filename))
      item->setImage(_ico_jar->clone(CHILD_ID));

    lbl->setText(filename);
  }
}

//-------------------------------------------------------------------------------------------

void FilesContext::onNextItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id, void* arg)
{
  FilesContext* self = static_cast<FilesContext*>(arg);
  if (cur_id)
    self->makeMenuFilesItems(items, cur_id, size);
}

void FilesContext::onPrevItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id, void* arg)
{
  if (cur_id <= 1)
    return;

  FilesContext* self = static_cast<FilesContext*>(arg);
  const uint16_t before = cur_id - 1;
  const uint8_t count = before < size ? before : size;
  self->makeMenuFilesItems(items, before - count, count);
}

void FilesContext::showResultToast(bool result)
{
  if (result)
    showToast(STR_SUCCESS, TOAST_LENGTH_SHORT);
  else
    showToast(STR_FAIL, TOAST_LENGTH_SHORT);
}

void FilesContext::showScriptMessage(const String& message)
{
  _script_notice = new Notification(CHILD_ID);
  _script_notice->setWidth(UI_WIDTH - NOTICE_WIDTH_REDUCTION);
  _script_notice->setHeight(UI_HEIGHT - NOTICE_HEIGHT_REDUCTION);
  _script_notice->setPos(NOTICE_WIDTH_REDUCTION / 2, NOTICE_HEIGHT_REDUCTION / 2);
  _script_notice->setBackColor(THEME_NOTICE_BACK);
  _script_notice->setBorderColor(THEME_CONTEXT_BORDER);

  for (Label* label : {_script_notice->getLeftLbl(), _script_notice->getRightLbl(),
                       _script_notice->getTitleLbl(), _script_notice->getMsgLbl()})
  {
    label->setBackColor(THEME_NOTICE_BACK);
    label->setTextColor(THEME_TEXT);
  }

  _script_notice->setTitleText(STR_NOTIFICATION);
  _script_notice->setRightText(STR_OK);
  _script_notice->setMsgText(message);
  showNotification(_script_notice);
  _state_handler = &FilesContext::handleNotificationInput;
}

void FilesContext::executeScript()
{
  const String file_name = _explorer.getEntryPath(_files_list->getCurrItemText());
  const size_t f_size = _fs.getFileSize(file_name.c_str());

  if (f_size == 0)
  {
    log_e("%s", STR_SCRIPT_EMPTY);
    showResultToast(false);
    return;
  }

  if (f_size == SIZE_MAX)
  {
    log_e("%s", STR_ALLOC_ERROR);
    showResultToast(false);
    return;
  }

  char* text_buf;

  if (psramInit())
    text_buf = static_cast<char*>(ps_malloc(f_size + 1));
  else
    text_buf = static_cast<char*>(malloc(f_size + 1));

  if (!text_buf)
  {
    log_e("%s", STR_ALLOC_ERROR);
    showResultToast(false);
    return;
  }

  if (_fs.readFile(file_name.c_str(), text_buf, f_size) != f_size)
  {
    free(text_buf);
    log_e("%s", STR_SCRIPT_READ_ERROR);
    showResultToast(false);
    return;
  }

  text_buf[f_size] = '\0';
  hideContextMenu();

  _lua_context = new LuaContext();
  const bool started = _lua_context->execScript(text_buf);
  free(text_buf);
  if (!started)
  {
    const String message = _lua_context->getMsg();
    delete _lua_context;
    _lua_context = nullptr;
    showScriptMessage(message);
  }
}

void FilesContext::saveWallpaperSettings()
{
  hideContextMenu();

  const String path = _explorer.getEntryPath(_files_list->getCurrItemText());
  if (path.isEmpty())
  {
    showToast(STR_FAIL);
    return;
  }

  if (!endsWith(path.c_str(), STR_BMP_EXT))
  {
    ImageResource* image = loadImage(path.c_str());
    if (!image)
    {
      showToast(STR_FAIL);
      return;
    }

    delete image;
  }

  if (!SettingsManager::set(STR_WALLPP_FILENAME, path))
    showToast(STR_FAIL);
  else
    showToast(STR_SUCCESS);
}

void FilesContext::showUsbStatusTmpl(const char* title, const char* status, const char* subtitle, const char* hint, uint16_t accent_color, StateHandler handler)
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();

  Label* header = WidgetCreator::getWindowHeader(ID_USB_HEADER_LBL, title);
  header->setFont(font_10x20);
  header->setBackColor(THEME_NOTICE_BACK);
  header->setBorderColor(THEME_CONTEXT_BORDER);
  header->setBorder(true);
  header->setPos(DISPLAY_CUTOUT, DISPLAY_PADDING);
  header->setWidth(UI_WIDTH - DISPLAY_CUTOUT * 2);
  header->setHeight(header->getCharHgt() + USB_HEADER_PADDING);
  layout->addWidget(header);

  _usb_hint_lbl = WidgetCreator::getWindowHeader(ID_USB_HINT_LBL, hint);
  _usb_hint_lbl->setFont(font_6x12);
  const uint16_t hint_height = _usb_hint_lbl->getCharHgt() + USB_HINT_PADDING;
  _usb_hint_lbl->setWidth(UI_WIDTH - DISPLAY_CUTOUT * 2);
  _usb_hint_lbl->setHeight(hint_height);
  _usb_hint_lbl->setPos(DISPLAY_CUTOUT, UI_HEIGHT - hint_height - UI_GAP);
  layout->addWidget(_usb_hint_lbl);

  _msg_lbl = new Label(ID_MSG_LBL);
  _msg_lbl->setFont(font_9x15);
  _msg_lbl->setText(status);
  _msg_lbl->setTextColor(accent_color == THEME_CONTEXT_BORDER ? THEME_TEXT : accent_color);
  _msg_lbl->setBackColor(THEME_NOTICE_BACK);
  _msg_lbl->setBorderColor(accent_color);
  _msg_lbl->setBorder(true);
  _msg_lbl->setCornerRadius(USB_CARD_RADIUS);
  _msg_lbl->setAlign(IWidget::ALIGN_CENTER);
  _msg_lbl->setGravity(IWidget::GRAVITY_CENTER);
  _msg_lbl->setHPadding(USB_CARD_H_PADDING);
  _msg_lbl->setMultiline(true);
  _msg_lbl->setWidth(UI_WIDTH - 2 * USB_CARD_MARGIN);
  _msg_lbl->setHeight(USB_CARD_HEIGHT);
  _msg_lbl->setPos(USB_CARD_MARGIN, header->getBottomYPos() + USB_CARD_TOP_GAP);

  _usb_sub_lbl = WidgetCreator::getWindowHeader(ID_USB_SUB_LBL, subtitle);
  _usb_sub_lbl->setFont(font_6x12);
  _usb_sub_lbl->setTextColor(THEME_TEXT_ACCENT);
  _usb_sub_lbl->setGravity(IWidget::GRAVITY_TOP);
  _usb_sub_lbl->setHPadding(USB_CARD_H_PADDING);
  _usb_sub_lbl->setMultiline(true);
  const uint16_t sub_y = _msg_lbl->getBottomYPos() + USB_SUB_GAP;
  _usb_sub_lbl->setPos(DISPLAY_CUTOUT, sub_y);
  _usb_sub_lbl->setHeight(_usb_hint_lbl->getYPos() - sub_y - UI_GAP);

  layout->addWidget(_msg_lbl);
  layout->addWidget(_usb_sub_lbl);

  _state_handler = handler;
  setLayout(layout);
}

void FilesContext::updateUsbStatus(const char* status, const char* subtitle, const char* hint, uint16_t accent_color)
{
  _msg_lbl->setBorderColor(accent_color);
  _msg_lbl->setTextColor(accent_color == THEME_CONTEXT_BORDER ? THEME_TEXT : accent_color);
  _msg_lbl->setText(status);
  _usb_sub_lbl->setText(subtitle);
  _usb_hint_lbl->setText(hint);
  getLayout()->drawForced();
}

void FilesContext::showUsbWaitTmpl()
{
  showUsbStatusTmpl(STR_USB_STORAGE, STR_USB_WAIT_STATUS, STR_USB_WAIT_SUB,
                    STR_USB_WAIT_HINT, THEME_CONTEXT_BORDER, &FilesContext::handleUsbWaitInput);
}

void FilesContext::handleUsbWaitInput()
{
  if (_fs.isUsbMounted() || (_usb.isMscDeviceConnected() && _usb.mountMsc()))
  {
    openUsbStorage();
    return;
  }

  if (readAction() == Action::BACK)
  {
    _usb.disableMscHost();
    if (_fs.isMounted())
    {
      showFilesTmpl();
      fillFilesTmpl();
    }
    else
    {
      showSDErrTmpl();
    }
  }
}

void FilesContext::openUsbStorage()
{
  _dir_positions.clear();
  if (_explorer.setRoot(FileManager::USB_MOUNTPOINT) != FileExplorer::OK)
  {
    showResultToast(false);
    openSdStorage();
    return;
  }

  _on_usb = true;
  showFilesTmpl();
  fillFilesTmpl();
}

void FilesContext::openSdStorage()
{
  _on_usb = false;
  _dir_positions.clear();
  if (_explorer.setRoot(STR_ROOT) != FileExplorer::OK)
  {
    showSDErrTmpl();
    return;
  }

  showFilesTmpl();
  fillFilesTmpl();
}

void FilesContext::ejectUsbStorage()
{
  if (FileManager::isUsbPath(_source_path.c_str()))
  {
    _source_path = emptyString;
    _source_name = emptyString;
  }

  const bool was_on_usb = _on_usb;
  if (was_on_usb)
    openSdStorage();

  _usb.disableMscHost();
  showToast(STR_USB_DISCONNECTED, TOAST_LENGTH_SHORT);
}

void FilesContext::startCardReader()
{
  if (_server.isWorking() || _fs.isWorking())
  {
    showResultToast(false);
    return;
  }

  if (_usb.isMscHostEnabled())
    _usb.disableMscHost();

  _on_usb = false;
  _source_path = emptyString;
  _source_name = emptyString;

  if (!_usb.startCardReader())
  {
    showResultToast(false);
    return;
  }

  _card_ejected_shown = false;
  _card_exit_confirm = false;
  const bool dirty = _usb.isCardReaderVolumeDirty();
  showUsbStatusTmpl(STR_CARD_READER,
                    dirty ? STR_CARD_READER_DIRTY : STR_CARD_READER_STATUS,
                    dirty ? STR_CARD_READER_DIRTY_SUB : STR_CARD_READER_SUB,
                    STR_CARD_READER_HINT,
                    dirty ? THEME_ERROR : THEME_CONTEXT_BORDER,
                    &FilesContext::handleCardReaderInput);
}

void FilesContext::handleCardReaderInput()
{
  if (!_card_ejected_shown && _usb.isCardReaderEjected())
  {
    _card_ejected_shown = true;
    _card_exit_confirm = false;
    const bool dirty = _usb.refreshCardReaderVolumeDirty();
    updateUsbStatus(STR_CARD_READER_EJECTED,
                    dirty ? STR_CARD_READER_EJECTED_DIRTY_SUB : STR_CARD_READER_EJECTED_SUB,
                    STR_CARD_READER_EXIT_HINT,
                    dirty ? THEME_ERROR : THEME_CONTEXT_BORDER);
  }

  if (readAction() != Action::BACK)
    return;

  if (_usb.isCardReaderConnected() && !_usb.isCardReaderEjected() && !_card_exit_confirm)
  {
    _card_exit_confirm = true;
    updateUsbStatus(STR_CARD_READER_EJECT_WARN, STR_CARD_READER_EJECT_SUB, STR_CARD_READER_FORCE_HINT, THEME_ERROR);
    return;
  }

  _usb.stopCardReader();
  openSdStorage();
}
