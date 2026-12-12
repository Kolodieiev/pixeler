#include "FilesContext.h"

#include "lib/qr/QR_Gen.h"
#include "manager/SettingsManager.h"
#include "manager/res/BmpLoader.h"
#include "manager/res/JpegLoader.h"
//
#include "../WidgetCreator.h"
#include "./res/ico_audio.h"
#include "./res/ico_folder.h"
#include "./res/ico_img.h"
#include "./res/ico_txt.h"
#include "context/editor/EditorContext.h"
#include "context/menu/MenuContext.h"
#include "context/mp3/Mp3Context.h"
#include "context/reader/ReaderContext.h"
#include "util/string_util.h"
#include "widget/menu/item/MenuItem.h"
#include "widget/menu/item/ToggleItem.h"
#include "widget/progress/ProgressBar.h"

static constexpr uint16_t CONTEXT_MENU_MARGIN{2};
static constexpr uint16_t CONTEXT_SCROLLBAR_WIDTH{4};
static constexpr uint16_t CONTEXT_TOGGLE_WIDTH{24};
static constexpr uint16_t CONTEXT_TOGGLE_HEIGHT{12};
static constexpr char FILE_SETTINGS_DIR[] = "files";
static constexpr char SHOW_HIDDEN_SETTING[] = "show_hidden";

#define UPD_TRACK_INF_INTERVAL 1000UL
#define PADDING_BOTT 40
#define MENU_ITEMS_NUM 6

static const char STR_SIZE[] = "File size:";

// Editable
static const char STR_LUA_EXT[] = ".lua";
static const char STR_TXT_EXT[] = ".txt";
static const char STR_CSV_EXT[] = ".csv";
static const char STR_LOG_EXT[] = ".log";
static const char STR_MD_EXT[] = ".md";

// Audio
static const char STR_MP3_EXT[] = ".mp3";
static const char STR_AAC_EXT[] = ".aac";
static const char STR_FLAC_EXT[] = ".flac";
static const char STR_M4A_EXT[] = ".m4a";
static const char STR_OGG_EXT[] = ".ogg";
static const char STR_FM_EXT[] = ".fm";
static const char STR_ASX_EXT[] = ".asx";
static const char STR_PLS_EXT[] = ".pls";

// Image
static const char STR_BMP_EXT[] = ".bmp";
static const char STR_JPEG_EXT[] = ".jpeg";
static const char STR_JPG_EXT[] = ".jpg";

//
static const char STR_SET_WALLPP[] = "На шпалери";
static const char STR_BACK_IMPORT[] = "Отримати у фоні";

static bool isEditable(const char* filename)
{
  if (endsWith(filename, STR_LUA_EXT) ||
      endsWith(filename, STR_TXT_EXT) ||
      endsWith(filename, STR_CSV_EXT) ||
      endsWith(filename, STR_LOG_EXT) ||
      endsWith(filename, STR_MD_EXT))
    return true;

  return false;
}

static bool isAudio(const char* filename)
{
  if (endsWith(filename, STR_MP3_EXT) ||
      endsWith(filename, STR_AAC_EXT) ||
      endsWith(filename, STR_M4A_EXT) ||
      endsWith(filename, STR_ASX_EXT) ||
      endsWith(filename, STR_PLS_EXT) ||
      endsWith(filename, STR_FLAC_EXT) ||
      endsWith(filename, STR_FM_EXT) ||
      endsWith(filename, STR_OGG_EXT))
    return true;

  return false;
}

static bool isPlayable(const char* filename)
{
  return endsWith(filename, STR_MP3_EXT) || endsWith(filename, STR_FLAC_EXT) ||
         endsWith(filename, STR_AAC_EXT) || endsWith(filename, STR_FM_EXT);
}

static bool isImage(const char* filename)
{
  if (endsWith(filename, STR_BMP_EXT) ||
      endsWith(filename, STR_JPEG_EXT) ||
      endsWith(filename, STR_JPG_EXT) ||
      endsWith(filename, ".JPEG") ||
      endsWith(filename, ".JPG"))
    return true;

  return false;
}

bool FilesContext::loop()
{
  if (_mode == MODE_EDITOR)
  {
    if (_editor_context->isReleased())
    {
      delete _editor_context;
      _editor_context = nullptr;
      _mode = MODE_NAVIGATION;
      getLayout()->drawForced();
    }
    else
    {
      _editor_context->tick();
      return false;
    }
  }

  if (_mode == MODE_LUA)
  {
    if (_lua_context->isReleased())
    {
      String msg = _lua_context->getMsg();
      if (!msg.equals(""))
      {
        _mode = MODE_NOTIFICATION;
        _notification->setMsgText(msg);
        showNotification(_notification);
        getLayout()->drawForced();
      }
      else
      {
        _mode = MODE_NAVIGATION;
        getLayout()->drawForced();
      }

      delete _lua_context;
      _lua_context = nullptr;
    }
    else
    {
      _lua_context->tick();
      return false;
    }
  }
  return true;
}

FilesContext::FilesContext()
{
  setCpuFrequency(FREQ_MAX);

  _dir_img = new Image(1);
  _dir_img->setTransparent(true);
  _dir_img->setWidth(16);
  _dir_img->setHeight(16);
  _dir_img->setSrc(FOLDER_IMG);
  _dir_img->setTransparent(true);

  // Для всіх файлів, що відкриваються в текстовому редакторі
  _ico_txt = _dir_img->clone(1);
  _ico_txt->setSrc(ICO_TXT);

  // Для всіх підтримуваних аудіо-файлів
  _ico_audio = _dir_img->clone(1);
  _ico_audio->setSrc(ICO_AUDIO);

  // Для всіх підтримуваних файлів-зображень
  _ico_img = _dir_img->clone(1);
  _ico_img->setSrc(ICO_IMG);

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  if (!_fs.isMounted())
  {
    showSDErrTmpl();
    return;
  }

  createNotificationObj();

  _fs.onTaskDone(taskDoneHandler, this);
  _fs.onCopyProgress(copyProgressHandler, this);

  _show_hidden = SettingsManager::get(SHOW_HIDDEN_SETTING, FILE_SETTINGS_DIR) == "1";
  if (_explorer.setRoot("/") != FileExplorer::OK)
  {
    showSDErrTmpl();
    return;
  }
  showFilesTmpl();
  fillFilesTmpl();
}

FilesContext::~FilesContext()
{
  _fs.onTaskDone(nullptr, nullptr);
  _fs.onCopyProgress(nullptr, nullptr);

  delete _dir_img;
  delete _ico_audio;
  delete _ico_txt;
  delete _ico_img;
  delete _lua_context;
  delete _editor_context;
  delete _notification;
  delete _preview_resource;
}

//-------------------------------------------------------------------------------------------

void FilesContext::showSDErrTmpl()
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();

  _msg_lbl = WidgetCreator::getStatusMsgLable(ID_MSG_LBL, STR_SD_ERR);
  layout->addWidget(_msg_lbl);

  _mode = MODE_SD_UNCONN;

  setLayout(layout);
}

void FilesContext::showServerTmpl()
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();

  String header_str;

  if (_server.getServerMode() == FileServer::SERVER_MODE_SEND)
    header_str = STR_SHARE;
  else
    header_str = STR_GET;

  header_str += ": ";
  header_str += _server.getAddress().c_str();

  _msg_lbl = WidgetCreator::getStatusMsgLable(ID_MSG_LBL, header_str.c_str());
  layout->addWidget(_msg_lbl);
  _msg_lbl->setHeight(_msg_lbl->getCharHgt() + 4);

  if (_qr_img_buff)
  {
    _qr_img = new Image(ID_QR_IMG);
    layout->addWidget(_qr_img);
    _qr_img->setWidth(_qr_width);
    _qr_img->setHeight(_qr_width);
    _qr_img->setSrc(_qr_img_buff);
    _qr_img->setPos((UI_WIDTH - _qr_width) / 2, (UI_HEIGHT - _qr_width) / 2);
  }

  _mode = MODE_FILE_SERVER;
  setLayout(layout);
}

void FilesContext::showCopyingTmpl()
{
  IWidgetContainer* layout = WidgetCreator::getEmptyLayout();

  _msg_lbl = WidgetCreator::getStatusMsgLable(ID_MSG_LBL, STR_COPYING, 2);
  layout->addWidget(_msg_lbl);
  _msg_lbl->setHeight(32);
  _msg_lbl->setPos(0, UI_HEIGHT / 2 - _msg_lbl->getHeight() - 2);

  _task_progress_bar = new ProgressBar(ID_PROGRESS);
  layout->addWidget(_task_progress_bar);
  _task_progress_bar->setBackColor(THEME_PROGRESS_BACK);
  _task_progress_bar->setProgressColor(THEME_PROGRESS_FILL);
  _task_progress_bar->setBorderColor(THEME_PROGRESS_BORDER);
  _task_progress_bar->setMax(100);
  _task_progress_bar->setWidth(UI_WIDTH - 5 * 8);
  _task_progress_bar->setHeight(20);
  _task_progress_bar->setProgress(0);
  _task_progress_bar->setPos((UI_WIDTH - _task_progress_bar->getWidth()) / 2, UI_HEIGHT / 2 + 2);

  _mode = MODE_COPYING;

  setLayout(layout);
}

void FilesContext::showRemovingTmpl()
{
  _mode = MODE_REMOVING;

  IWidgetContainer* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  _msg_lbl = WidgetCreator::getStatusMsgLable(ID_MSG_LBL, STR_REMOVING, 2);
  layout->addWidget(_msg_lbl);
}

void FilesContext::showCancelingTmpl()
{
  IWidgetContainer* layout = WidgetCreator::getEmptyLayout();

  _msg_lbl = WidgetCreator::getStatusMsgLable(ID_MSG_LBL, STR_CANCELING, 2);
  layout->addWidget(_msg_lbl);

  _mode = MODE_CANCELING;
  setLayout(layout);
}

void FilesContext::showFilesTmpl()
{
  IWidgetContainer* layout = WidgetCreator::getEmptyLayout();

  layout->setBackColor(COLOR_MAIN_BACK);

  _scrollbar = new ScrollBar(ID_SCROLLBAR);
  _scrollbar->setSliderColor(THEME_SCROLLBAR_SLIDER);
  layout->addWidget(_scrollbar);
  _scrollbar->setWidth(SCROLLBAR_WIDTH);
  _scrollbar->setHeight(UI_HEIGHT - PADDING_BOTT);
  _scrollbar->setPos(UI_WIDTH - SCROLLBAR_WIDTH, 0);
  _scrollbar->setBackColor(COLOR_MAIN_BACK);

  Label* size_title_lbl = new Label(ID_SIZE_TITLE_LBL);
  layout->addWidget(size_title_lbl);
  size_title_lbl->setText(STR_SIZE);
  size_title_lbl->setTextColor(THEME_TEXT);
  size_title_lbl->setBackColor(COLOR_MAIN_BACK);
  size_title_lbl->initWidthToFit();
  size_title_lbl->setPos(0, UI_HEIGHT - size_title_lbl->getHeight() * 2 - 2);

  _file_size_lbl = new Label(ID_SIZE_LBL);
  layout->addWidget(_file_size_lbl);
  _file_size_lbl->setText("0");
  _file_size_lbl->setTextColor(THEME_TEXT);
  _file_size_lbl->setBackColor(COLOR_MAIN_BACK);
  _file_size_lbl->initWidthToFit();
  _file_size_lbl->setPos(size_title_lbl->getXPos() + size_title_lbl->getWidth() + 2, size_title_lbl->getYPos());

  _file_pos_lbl = new Label(ID_FILE_POS_LBL);
  layout->addWidget(_file_pos_lbl);
  _file_pos_lbl->setText("[0/0]");
  _file_pos_lbl->setTextColor(THEME_TEXT);
  _file_pos_lbl->setBackColor(COLOR_MAIN_BACK);
  _file_pos_lbl->initWidthToFit();
  _file_pos_lbl->setPos(0, UI_HEIGHT - _file_pos_lbl->getHeight() - 2);

  _files_list = WidgetCreator::getDynamicMenu(ID_DYNAMIC_MENU);
  layout->addWidget(_files_list);
  _files_list->setHeight(UI_HEIGHT - (UI_HEIGHT - _file_size_lbl->getYPos()) - 2);
  _files_list->setItemHeight((_files_list->getHeight() - 2) / MENU_ITEMS_NUM);
  _files_list->setWidth(UI_WIDTH - SCROLLBAR_WIDTH);

  _files_list->setOnNextItemsLoadHandler(onNextItemsLoad, this);
  _files_list->setOnPrevItemsLoadHandler(onPrevItemsLoad, this);

  _mode = MODE_NAVIGATION;

  setLayout(layout);
}

//-------------------------------------------------------------------------------------------

String FilesContext::makePathFromBreadcrumbs() const
{
  return _explorer.getPath() == "/" ? String() : _explorer.getPath();
}

void FilesContext::showContextMenu()
{
  _mode = MODE_CONTEXT_MENU;
  _files_list->disable();

  _context_menu = WidgetCreator::getContextMenu(ID_CNTXT_MENU);
  getLayout()->addWidget(_context_menu);

  if (_has_moving_file || _has_copying_file)
  {
    // Якщо є файл для переміщення додати відповідний пункт меню
    MenuItem* paste_item = WidgetCreator::getMenuItem(ID_ITEM_PASTE);
    _context_menu->addItem(paste_item);

    Label* paste_lbl = WidgetCreator::getItemLabel(STR_PASTE, font_9x15);
    paste_item->setLabel(paste_lbl);
    paste_lbl->setHPadding(1);
  }

  // новий каталог
  MenuItem* new_dir_item = WidgetCreator::getMenuItem(ID_ITEM_NEW_DIR);
  _context_menu->addItem(new_dir_item);

  Label* new_dir_lbl = WidgetCreator::getItemLabel(STR_NEW_DIR, font_9x15);
  new_dir_item->setLabel(new_dir_lbl);
  new_dir_lbl->setHPadding(1);

  // контекст для вибраного файлу
  uint16_t id = _files_list->getCurrItemID();

  if (id > 0 && id <= _files.size())
  {
    if (!_files[id - 1].isDir())
    {
      if (_files[id - 1].nameEndsWith(STR_TXT_EXT))
      {
        MenuItem* read_item = WidgetCreator::getMenuItem(ID_ITEM_READ);
        _context_menu->addItem(read_item);
        Label* read_lbl = WidgetCreator::getItemLabel("Читати", font_9x15);
        read_item->setLabel(read_lbl);
        read_lbl->setHPadding(1);
      }
      // Виконати Lua-скрипт
      if (_files[id - 1].nameEndsWith(STR_LUA_EXT))
      {
        MenuItem* exec_item = WidgetCreator::getMenuItem(ID_ITEM_EXECUTE);
        _context_menu->addItem(exec_item);

        Label* exec_lbl = WidgetCreator::getItemLabel(STR_EXECUTE, font_9x15);
        exec_item->setLabel(exec_lbl);
        exec_lbl->setHPadding(1);
      }
      else if (_files[id - 1].nameEndsWith(STR_BMP_EXT))
      {
        String path_to_bmp = makePathFromBreadcrumbs();
        path_to_bmp += "/";
        path_to_bmp += _files[id - 1].getName();

        FILE* bmp_file = _fs.openFile(path_to_bmp.c_str(), "rb");
        if (bmp_file)
        {
          BmpLoader::BmpHeader bmp_header;
          if (BmpLoader::checkBmpFile(bmp_file, bmp_header))
          {
            MenuItem* set_wall_item = WidgetCreator::getMenuItem(ID_ITEM_SET_WALLPP);
            _context_menu->addItem(set_wall_item);

            Label* set_wall_lbl = WidgetCreator::getItemLabel(STR_SET_WALLPP, font_9x15);
            set_wall_item->setLabel(set_wall_lbl);
            set_wall_lbl->setHPadding(1);
          }
          _fs.closeFile(bmp_file);
        }
      }
      else if (isImage(_files[id - 1].getName()))
      {
        MenuItem* set_wall_item = WidgetCreator::getMenuItem(ID_ITEM_SET_WALLPP);
        _context_menu->addItem(set_wall_item);

        Label* set_wall_lbl = WidgetCreator::getItemLabel(STR_SET_WALLPP, font_9x15);
        set_wall_item->setLabel(set_wall_lbl);
        set_wall_lbl->setHPadding(1);
      }

      // копіювати
      MenuItem* copy_item = WidgetCreator::getMenuItem(ID_ITEM_COPY);
      _context_menu->addItem(copy_item);

      Label* copy_lbl = WidgetCreator::getItemLabel(STR_COPY, font_9x15);
      copy_item->setLabel(copy_lbl);
      copy_lbl->setHPadding(1);
    }
    else
    {
      MenuItem* play_item = WidgetCreator::getMenuItem(ID_ITEM_PLAY_DIR);
      _context_menu->addItem(play_item);
      Label* play_lbl = WidgetCreator::getItemLabel("Відтворити", font_9x15);
      play_item->setLabel(play_lbl);
      play_lbl->setHPadding(1);
    }

    // перейменувати
    MenuItem* rename_item = WidgetCreator::getMenuItem(ID_ITEM_RENAME);
    _context_menu->addItem(rename_item);

    Label* rename_lbl = WidgetCreator::getItemLabel(STR_RENAME, font_9x15);
    rename_item->setLabel(rename_lbl);
    rename_lbl->setHPadding(1);

    // перемістити
    MenuItem* move_item = WidgetCreator::getMenuItem(ID_ITEM_MOVE);
    _context_menu->addItem(move_item);

    Label* move_lbl = WidgetCreator::getItemLabel(STR_MOVE, font_9x15);
    move_item->setLabel(move_lbl);
    move_lbl->setHPadding(1);

    // видалити
    MenuItem* delete_item = WidgetCreator::getMenuItem(ID_ITEM_REMOVE);
    _context_menu->addItem(delete_item);

    Label* delete_lbl = WidgetCreator::getItemLabel(STR_DELETE, font_9x15);
    delete_item->setLabel(delete_lbl);
    delete_lbl->setHPadding(1);
  }

  // імпорт
  MenuItem* import_item = WidgetCreator::getMenuItem(ID_ITEM_IMPORT);
  _context_menu->addItem(import_item);

  Label* import_lbl = WidgetCreator::getItemLabel(STR_GET, font_9x15);
  import_item->setLabel(import_lbl);
  import_lbl->setHPadding(1);

  // експорт
  MenuItem* export_item = WidgetCreator::getMenuItem(ID_ITEM_EXPORT);
  _context_menu->addItem(export_item);

  Label* export_lbl = WidgetCreator::getItemLabel(STR_SHARE, font_9x15);
  export_item->setLabel(export_lbl);
  export_lbl->setHPadding(1);

  // Фоновий сервер
  ToggleItem* import_back_item = new ToggleItem(ID_ITEM_BACK_IMPORT);
  _context_menu->addItem(import_back_item);
  import_back_item->setFocusBorderColor(THEME_FOCUS_BORDER);
  import_back_item->setFocusBackColor(COLOR_FOCUS_BACK);
  import_back_item->setBackColor(COLOR_MENU_ITEM);
  import_back_item->setChangingBorder(true);
  import_back_item->setChangingBack(true);

  Label* import_back_lbl = WidgetCreator::getItemLabel(STR_BACK_IMPORT, font_9x15);
  import_back_item->setLabel(import_back_lbl);
  import_back_lbl->setHPadding(1);
  import_back_lbl->setFullAutoscroll(false);

  ToggleSwitch* import_back_toggle = new ToggleSwitch(1);
  import_back_toggle->setLeverColor(THEME_TOGGLE_LEVER);
  import_back_toggle->setOnColor(THEME_TOGGLE_ON);
  import_back_toggle->setOffColor(THEME_TOGGLE_OFF);
  import_back_item->setToggle(import_back_toggle);
  import_back_toggle->setWidth(CONTEXT_TOGGLE_WIDTH);
  import_back_toggle->setHeight(CONTEXT_TOGGLE_HEIGHT);
  import_back_toggle->setCornerRadius(4);
  import_back_toggle->setOn(_server.isWorking());

  // оновити
  MenuItem* upd_item = WidgetCreator::getMenuItem(ID_ITEM_UPDATE);
  _context_menu->addItem(upd_item);

  Label* upd_lbl = WidgetCreator::getItemLabel(STR_UPDATE, font_9x15);
  upd_item->setLabel(upd_lbl);
  upd_lbl->setHPadding(1);

  MenuItem* settings_item = WidgetCreator::getMenuItem(ID_ITEM_SETTINGS);
  _context_menu->addItem(settings_item);
  Label* settings_lbl = WidgetCreator::getItemLabel("Налаштування", font_9x15);
  settings_item->setLabel(settings_lbl);
  settings_lbl->setHPadding(1);

  //
  const uint16_t menu_bottom = _file_size_lbl->getYPos() - CONTEXT_MENU_MARGIN;
  const uint16_t available_height = menu_bottom - CONTEXT_MENU_MARGIN;
  const uint16_t max_items = (available_height - 4) / _context_menu->getItemHeight();
  const uint16_t visible_items = _context_menu->getSize() < max_items ? _context_menu->getSize() : max_items;
  const uint16_t menu_height = visible_items * _context_menu->getItemHeight() + 4;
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

void FilesContext::hideContextMenu()
{
  getLayout()->delWidgetByID(ID_CNTXT_MENU);
  getLayout()->delWidgetByID(ID_CONTEXT_SCROLLBAR);
  _context_menu = nullptr;
  _context_scrollbar = nullptr;
  _mode = MODE_NAVIGATION;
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
  _settings_menu->setHeight(UI_HEIGHT);
  _settings_menu->setItemHeight((UI_HEIGHT - 2) / 5);

  ToggleItem* item = new ToggleItem(ID_ITEM_SHOW_HIDDEN);
  item->setBackColor(COLOR_MENU_ITEM);
  item->getToggle()->setLeverColor(THEME_TOGGLE_LEVER);
  item->getToggle()->setOnColor(THEME_TOGGLE_ON);
  item->getToggle()->setOffColor(THEME_TOGGLE_OFF);
  _settings_menu->addItem(item);
  item->setFocusBorderColor(THEME_FOCUS_BORDER);
  item->setFocusBackColor(COLOR_FOCUS_BACK);
  item->setChangingBorder(true);
  item->setChangingBack(true);
  item->setLabel(WidgetCreator::getItemLabel("Показувати приховані", font_10x20));
  item->getToggle()->setWidth(40);
  item->getToggle()->setHeight(20);
  item->getToggle()->setCornerRadius(7);
  item->setOn(_show_hidden);
  _mode = MODE_SETTINGS;
  setLayout(layout);
}

//-------------------------------------------------------------------------------------------

void FilesContext::showDialog(Mode mode)
{
  IWidgetContainer* layout = WidgetCreator::getEmptyLayout();

  _dialog_txt = new TextBox(ID_DIALOG_TXT);
  _dialog_txt->setHintColor(THEME_INPUT_HINT);
  _dialog_txt->setHPadding(5);
  _dialog_txt->setWidth(UI_WIDTH - 10);
  _dialog_txt->setHeight(40);
  _dialog_txt->setBackColor(THEME_INPUT_BACK);
  _dialog_txt->setTextColor(THEME_INPUT_TEXT);
  _dialog_txt->setTextSize(2);
  _dialog_txt->setPos(5, 0);
  _dialog_txt->setCornerRadius(3);

  _mode = mode;
  if (_mode == MODE_RENAME_DIALOG)
  {
    _old_name = _files_list->getCurrItemText();
    _dialog_txt->setText(_old_name);
  }

  _keyboard = WidgetCreator::getStandardEnKeyboard(ID_KEYBOARD);

  layout->setBackColor(COLOR_MAIN_BACK);
  layout->addWidget(_dialog_txt);
  layout->addWidget(_keyboard);

  setLayout(layout);
}

void FilesContext::hideDialog()
{
  showFilesTmpl();
  if (_dialog_success_res)
    indexCurDir();
  fillFilesTmpl();
}

void FilesContext::saveDialogResult()
{
  if (_mode == MODE_NEW_DIR_DIALOG)
  {
    _dialog_success_res = _explorer.createDir(_dialog_txt->getText());
    showResultToast(_dialog_success_res);
  }
  else if (_mode == MODE_RENAME_DIALOG)
  {
    _dialog_success_res = _explorer.rename(_old_name, _dialog_txt->getText());
    _old_name = "";
    showResultToast(_dialog_success_res);
  }

  hideDialog();
}

void FilesContext::keyboardClickHandler()
{
  // uint16_t id = _keyboard->getCurrBtnID();
  // if (id ==)
  // {
  // }

  // Можна оброблювати по ID кнопки, але в даному випадку зручніше оброблювати текст,
  // Тому що ніякі керуючі кнопки не використовуються.

  _dialog_txt->addChars(_keyboard->getCurrBtnTxt().c_str());
}

//-------------------------------------------------------------------------------------------

void FilesContext::prepareFileMoving()
{
  _path_from = makePathFromBreadcrumbs();
  _name_from = _files_list->getCurrItemText();

  _has_moving_file = true;
  _has_copying_file = false;

  hideContextMenu();
}

void FilesContext::prepareFileCopying()
{
  _path_from = makePathFromBreadcrumbs();
  _name_from = _files_list->getCurrItemText();

  _has_moving_file = false;
  _has_copying_file = true;

  hideContextMenu();
}

void FilesContext::pasteFile()
{
  String old_file_path = _path_from;
  old_file_path += "/";
  old_file_path += _name_from;

  if (_has_moving_file)
  {
    if (_explorer.move(old_file_path, _name_from))
    {
      indexCurDir();
      fillFilesTmpl();
      hideContextMenu();
      showResultToast(true);
    }
    else
    {
      showResultToast(false);
    }
  }
  else if (_has_copying_file)
  {
    if (!_explorer.startCopyingFile(old_file_path, _name_from))
      showResultToast(false);
    else
      showCopyingTmpl();
  }

  _has_moving_file = false;
  _has_copying_file = false;

  _path_from = "";
  _name_from = "";
}

void FilesContext::removeFile()
{
  if (!_explorer.startRemoving(_files_list->getCurrItemText()))
    showResultToast(false);
  else
  {
    _remove_pos = _files_list->getCurrItemID() - 1;
    _removal_pending = true;
    showRemovingTmpl();
  }
}

//-------------------------------------------------------------------------------------------

void FilesContext::update()
{
  if (_mode == MODE_SD_UNCONN)
  {
    if (_input.isReleased(BtnID::BTN_BACK))
    {
      openContext(new MenuContext());
    }

    return;
  }

  if (_input.isPressed(BtnID::BTN_OK))
  {
    if (_mode == MODE_NAVIGATION)
      showContextMenu();
    else if (_mode == MODE_NEW_DIR_DIALOG || _mode == MODE_RENAME_DIALOG)
      saveDialogResult();
  }
  else if (_input.isPressed(BtnID::BTN_BACK))
  {
    if (_mode == MODE_NAVIGATION)
      openContext(new MenuContext());
    else if (_mode == MODE_NEW_DIR_DIALOG || _mode == MODE_RENAME_DIALOG)
      hideDialog();
  }
  else if (_input.isHolded(BtnID::BTN_UP))
  {
    up();
  }
  else if (_input.isHolded(BtnID::BTN_DOWN))
  {
    down();
  }
  else if (_input.isHolded(BtnID::BTN_RIGHT))
  {
    if (_mode == MODE_NEW_DIR_DIALOG || _mode == MODE_RENAME_DIALOG)
      _keyboard->focusRight();
  }
  else if (_input.isHolded(BtnID::BTN_LEFT))
  {
    if (_mode == MODE_NEW_DIR_DIALOG || _mode == MODE_RENAME_DIALOG)
      _keyboard->focusLeft();
  }
  else if (_input.isReleased(BtnID::BTN_OK))
  {
    ok();
  }
  else if (_input.isReleased(BtnID::BTN_BACK))
  {
    back();
  }

  if (_fs.isWorking())
  {
    if ((millis() - _upd_msg_time) > UPD_TRACK_INF_INTERVAL)
    {
      String upd_txt;
      String upd_progress;

      if (_upd_counter > 2)
        _upd_counter = 0;
      else
        ++_upd_counter;

      for (uint8_t i{0}; i < _upd_counter; ++i)
        upd_progress += ".";

      if (_mode == MODE_CANCELING)
      {
        upd_txt = STR_CANCELING;
        upd_txt += upd_progress;
        _msg_lbl->setText(upd_txt);
      }
      else if (_mode == MODE_REMOVING)
      {
        upd_txt = STR_REMOVING;
        upd_txt += upd_progress;
        _msg_lbl->setText(upd_txt);
      }

      _upd_msg_time = millis();
    }
  }
}

void FilesContext::ok()
{
  if (_mode == MODE_NAVIGATION)
  {
    const uint16_t id = _files_list->getCurrItemID();
    if (id == 0 || id > _files.size() || _files[id - 1].isDir())
      openNextLevel();
    else
      openSelectedFile();
  }
  else if (_mode == MODE_CONTEXT_MENU)
  {
    uint16_t id = _context_menu->getCurrItemID();

    if (id == ID_ITEM_SETTINGS)
    {
      showSettings();
    }
    else if (id == ID_ITEM_UPDATE)
    {
      hideContextMenu();
      indexCurDir();
      fillFilesTmpl();
    }
    else if (id == ID_ITEM_REMOVE)
    {
      removeFile();
    }
    else if (id == ID_ITEM_MOVE)
    {
      prepareFileMoving();
    }
    else if (id == ID_ITEM_COPY)
    {
      prepareFileCopying();
    }
    else if (id == ID_ITEM_PASTE)
    {
      pasteFile();
    }
    else if (id == ID_ITEM_NEW_DIR)
    {
      showDialog(MODE_NEW_DIR_DIALOG);
    }
    else if (id == ID_ITEM_RENAME)
    {
      showDialog(MODE_RENAME_DIALOG);
    }
    else if (id == ID_ITEM_IMPORT)
    {
      startFileServer(FileServer::SERVER_MODE_RECEIVE);
    }
    else if (id == ID_ITEM_EXPORT)
    {
      startFileServer(FileServer::SERVER_MODE_SEND);
    }
    else if (id == ID_ITEM_EXECUTE)
    {
      executeScript();
    }
    else if (id == ID_ITEM_BACK_IMPORT)
    {
      runServerInBg();
    }
    else if (id == ID_ITEM_SET_WALLPP)
    {
      saveWallppSettings();
    }
    else if (id == ID_ITEM_READ)
    {
      openContext(new ReaderContext(_explorer.getPath(), _files_list->getCurrItemText()));
    }
    else if (id == ID_ITEM_PLAY_DIR)
    {
      const String path = _explorer.getEntryPath(_files_list->getCurrItemText());
      openContext(new Mp3Context(path));
    }
  }
  else if (_mode == MODE_SETTINGS)
  {
    const bool show_hidden = !_show_hidden;
    if (SettingsManager::set(SHOW_HIDDEN_SETTING, show_hidden ? "1" : "0", FILE_SETTINGS_DIR))
    {
      _show_hidden = show_hidden;
      _settings_menu->getCurrItem()->castTo<ToggleItem>()->setOn(show_hidden);
      if (_explorer.refresh() != FileExplorer::OK)
        showToast(STR_FAIL);
    }
    else
    {
      showToast(STR_FAIL);
    }
  }
  else if (_mode == MODE_NEW_DIR_DIALOG || _mode == MODE_RENAME_DIALOG)
  {
    keyboardClickHandler();
  }
  else if (_mode == MODE_NOTIFICATION)
  {
    hideNotification();
    _mode = MODE_NAVIGATION;
    getLayout()->drawForced();
  }
}

void FilesContext::back()
{
  if (_mode == MODE_IMAGE_PREVIEW)
  {
    showFilesTmpl();
    delete _preview_resource;
    _preview_resource = nullptr;
    fillFilesTmpl(_preview_file_pos);
  }
  else if (_fs.isWorking() && _mode != MODE_CANCELING)
  {
    showCancelingTmpl();
    _fs.cancel();
  }
  else if (_mode == MODE_CONTEXT_MENU)
  {
    hideContextMenu();
  }
  else if (_mode == MODE_SETTINGS)
  {
    uint16_t file_pos = 0;
    for (size_t i = 0; i < _files.size(); ++i)
      if (_settings_selected_name == _files[i].getName())
      {
        file_pos = i;
        break;
      }
    _settings_selected_name = "";
    showFilesTmpl();
    fillFilesTmpl(file_pos);
  }
  else if (_mode == MODE_NAVIGATION)
  {
    openPrevlevel();
  }
  else if (_mode == MODE_NEW_DIR_DIALOG || _mode == MODE_RENAME_DIALOG)
  {
    _dialog_txt->removeLastChar();
  }
  else if (_mode == MODE_FILE_SERVER)
  {
    stopFileServer();
  }
}

void FilesContext::openSelectedFile()
{
  const String name = _files_list->getCurrItemText();

  if (isImage(name.c_str()))
  {
    showImagePreview();
    return;
  }

  if (isPlayable(name.c_str()))
  {
    openContext(new Mp3Context(_explorer.getPath(), name));
    return;
  }

  if (!isEditable(name.c_str()))
    return;

  String path = makePathFromBreadcrumbs();
  path += "/";
  path += name;

  _editor_context = new EditorContext(path);
  if (!_editor_context->isReady())
  {
    delete _editor_context;
    _editor_context = nullptr;
    showResultToast(false);
    return;
  }

  _mode = MODE_EDITOR;
}

void FilesContext::showImagePreview()
{
  String path = makePathFromBreadcrumbs();
  path += "/";
  path += _files_list->getCurrItemText();

  if (endsWith(path.c_str(), STR_BMP_EXT))
  {
    BmpLoader loader;
    _preview_resource = loader.load(path.c_str());
  }
  else
  {
    JpegLoader loader;
    _preview_resource = loader.load(path.c_str());
  }
  if (!_preview_resource)
  {
    showResultToast(false);
    return;
  }

  _preview_file_pos = _files_list->getCurrItemID() - 1;

  IWidgetContainer* layout = WidgetCreator::getEmptyLayout();
  layout->setBackColor(COLOR_MAIN_BACK);

  Image* image = new Image(1);
  image->setWidth(_preview_resource->getWidth());
  image->setHeight(_preview_resource->getHeight());
  image->setSrc(static_cast<const uint16_t*>(_preview_resource->getData()));
  image->setPos(image->getWidth() < UI_WIDTH ? (UI_WIDTH - image->getWidth()) / 2 : 0,
                image->getHeight() < UI_HEIGHT ? (UI_HEIGHT - image->getHeight()) / 2 : 0);
  layout->addWidget(image);

  _mode = MODE_IMAGE_PREVIEW;
  setLayout(layout);
}

void FilesContext::up()
{
  if (_mode == MODE_NAVIGATION)
  {
    if (_files_list->focusUp())
    {
      updateFileInfo();
      _scrollbar->scrollUp();
    }
  }
  else if (_mode == MODE_CONTEXT_MENU)
  {
    _context_menu->focusUp();
    _context_scrollbar->setValue(_context_menu->getCurrFocusPos());
  }
  else if (_mode == MODE_SETTINGS)
  {
    _settings_menu->focusUp();
  }
  else if (_mode == MODE_NEW_DIR_DIALOG || _mode == MODE_RENAME_DIALOG)
  {
    _keyboard->focusUp();
  }
}

void FilesContext::down()
{
  if (_mode == MODE_NAVIGATION)
  {
    if (_files_list->focusDown())
    {
      updateFileInfo();
      _scrollbar->scrollDown();
    }
  }
  else if (_mode == MODE_CONTEXT_MENU)
  {
    _context_menu->focusDown();
    _context_scrollbar->setValue(_context_menu->getCurrFocusPos());
  }
  else if (_mode == MODE_SETTINGS)
  {
    _settings_menu->focusDown();
  }
  else if (_mode == MODE_NEW_DIR_DIALOG || _mode == MODE_RENAME_DIALOG)
  {
    _keyboard->focusDown();
  }
}

void FilesContext::updateFileInfo()
{
  String filename = makePathFromBreadcrumbs();
  filename += "/";
  filename += _files_list->getCurrItemText();

  String str_size;
  double f_size = _fs.getFileSize(filename.c_str());

  if (f_size < 1024)
  {
    str_size = String(f_size);
    str_size += "b";
  }
  else if (f_size < 1024 * 1024)
  {
    str_size = String(f_size / 1024.0);
    str_size += "kb";
  }
  else
  {
    str_size = String(f_size * 9.53674316e-7);  // 1 / (1024 * 1024)
    str_size += "mb";
  }

  _file_size_lbl->setText(str_size.c_str());
  _file_size_lbl->updateWidthToFit();

  String pos = "[";
  pos += String(_files_list->getCurrItemID());
  pos += "/";
  pos += String(_files.size());
  pos += "]";
  _file_pos_lbl->setText(pos.c_str());
  _file_pos_lbl->updateWidthToFit();
}

void FilesContext::openNextLevel()
{
  const uint16_t id = _files_list->getCurrItemID();
  if (!id || id > _files.size() || !_files[id - 1].isDir())
    return;

  if (_explorer.openChild(_files[id - 1].getName()) != FileExplorer::OK)
  {
    showResultToast(false);
    return;
  }

  _dir_positions.push_back(id - 1);
  fillFilesTmpl();
}

void FilesContext::openPrevlevel()
{
  if (_explorer.getPath() != "/")
  {
    const String path = _explorer.getPath();
    const String previous_dir = path.substring(path.lastIndexOf('/') + 1);
    uint16_t file_pos = _dir_positions.empty() ? 0 : _dir_positions.back();
    if (_explorer.openParent() != FileExplorer::OK)
    {
      showResultToast(false);
      return;
    }
    if (!_dir_positions.empty())
      _dir_positions.pop_back();
    for (size_t i = 0; i < _files.size(); ++i)
    {
      if (_files[i].isDir() && previous_dir == _files[i].getName())
      {
        file_pos = i;
        break;
      }
    }
    fillFilesTmpl(file_pos);
  }
  else
  {
    openContext(new MenuContext());
  }
}

void FilesContext::indexCurDir()
{
  if (_explorer.refresh() != FileExplorer::OK)
    showResultToast(false);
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

  for (size_t i = 0; i < items.size(); ++i)
    _files_list->addItem(items[i]);

  for (uint16_t i = page_start; i < file_pos; ++i)
    _files_list->focusDown();

  _scrollbar->setMax(_files.size());
  _scrollbar->setValue(file_pos);

  updateFileInfo();
}

void FilesContext::startFileServer(FileServer::ServerMode mode, bool in_back)
{
  String ssid = SettingsManager::get(STR_PREF_FS_AP_SSID);
  String pwd = SettingsManager::get(STR_PREF_FS_AP_PWD);

  if (ssid.isEmpty())
    ssid = STR_DEF_SSID;
  if (pwd.isEmpty())
    pwd = STR_DEF_PWD;

  _server.setSSID(ssid.c_str());
  _server.setPWD(pwd.c_str());
  //
  String cur_path = makePathFromBreadcrumbs();
  if (_server.begin(cur_path.c_str(), mode))
  {
    if (!in_back)
    {
      _server.setReplaceFile(false);
      QR_Gen gen;
      String addr = _server.getAddress();
      _qr_img_buff = gen.generateQR(addr.c_str(), 3);
      _qr_width = gen.getImageWidth();

      showServerTmpl();
    }
    else
    {
      _server.setReplaceFile(true);
      showToast(STR_SUCCESS);
    }
  }
}

void FilesContext::stopFileServer()
{
  _server.stop();

  showFilesTmpl();
  indexCurDir();
  fillFilesTmpl();

  free(_qr_img_buff);
}

void FilesContext::finishTaskState(bool result)
{
  showResultToast(result);

  uint16_t file_pos = 0;
  if (_removal_pending)
  {
    file_pos = _remove_pos;
    if (result && file_pos > 0)
      --file_pos;
    _removal_pending = false;
  }

  indexCurDir();
  showFilesTmpl();
  fillFilesTmpl(file_pos);
}

void FilesContext::taskDoneHandler(bool result, void* arg)
{
  FilesContext* self = static_cast<FilesContext*>(arg);

  self->post([self, result]()
             { self->finishTaskState(result); }, 500);
}

void FilesContext::updCopyProgress(uint8_t progress)
{
  _task_progress_bar->setProgress(progress);
}

void FilesContext::copyProgressHandler(uint8_t progress, void* arg)
{
  FilesContext* self = static_cast<FilesContext*>(arg);
  self->post([self, progress]()
             { self->updCopyProgress(progress); }, 0);
}

//-------------------------------------------------------------------------------------------

void FilesContext::makeMenuFilesItems(std::vector<MenuItem*>& items, uint16_t file_pos, uint8_t size)
{
  if (file_pos >= _files.size())
    return;

  uint16_t read_to = file_pos + size;

  if (read_to > _files.size())
    read_to = _files.size();

  items.clear();
  items.reserve(read_to - file_pos);

  for (uint16_t i = file_pos; i < read_to; ++i)
  {
    ++file_pos;

    MenuItem* item = WidgetCreator::getMenuItem(file_pos);
    items.push_back(item);

    Label* lbl = new Label(1);
    lbl->setTextColor(THEME_TEXT);
    item->setLabel(lbl);
    lbl->setAutoscrollInFocus(true);
    lbl->setFont(font_9x15);

    const char* filename = _files[i].getName();
    if (_files[i].isDir())
      item->setImage(_dir_img->clone(1));
    else if (isEditable(filename))
      item->setImage(_ico_txt->clone(1));
    else if (isAudio(filename))
      item->setImage(_ico_audio->clone(1));
    else if (isImage(filename))
      item->setImage(_ico_img->clone(1));

    lbl->setText(filename);
  }
}

//-------------------------------------------------------------------------------------------

void FilesContext::handleNextItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id)
{
  if (!cur_id)
    return;

  makeMenuFilesItems(items, cur_id, size);
}

void FilesContext::onNextItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id, void* arg)
{
  FilesContext* self = static_cast<FilesContext*>(arg);
  self->handleNextItemsLoad(items, size, cur_id);
}

//

void FilesContext::handlePrevItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id)
{
  // Не отримали ID
  if (!cur_id)
    return;

  uint16_t item_pos = cur_id - 1;

  // Вже перший елемент
  if (!item_pos)
    return;

  // Вирахувати першу позицію звідки потрібно читати список.
  if (cur_id > size)
    item_pos = cur_id - size - 1;
  else
  {
    item_pos = 0;
    // Вирівняти скролбар, якщо меню було завантажене не з першого елемента
    _scrollbar->setValue(cur_id);
  }

  makeMenuFilesItems(items, item_pos, size);
}

void FilesContext::onPrevItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id, void* arg)
{
  FilesContext* self = static_cast<FilesContext*>(arg);
  self->handlePrevItemsLoad(items, size, cur_id);
}

void FilesContext::showResultToast(bool result)
{
  if (result)
    showToast(STR_SUCCESS, TOAST_LENGTH_SHORT);
  else
    showToast(STR_FAIL, TOAST_LENGTH_SHORT);
}

void FilesContext::createNotificationObj()
{
  const uint8_t V_MARGIN{40};
  const uint8_t H_MARGIN{100};

  _notification = new Notification(1);
  _notification->setWidth(UI_WIDTH - V_MARGIN);
  _notification->setHeight(UI_HEIGHT - H_MARGIN);
  _notification->setPos((UI_WIDTH - _notification->getWidth()) / 2, (UI_HEIGHT - _notification->getHeight()) / 2);
  _notification->setBackColor(THEME_NOTICE_BACK);
  _notification->setBorderColor(THEME_CONTEXT_BORDER);

  _notification->getLeftLbl()->setBackColor(THEME_NOTICE_BACK);
  _notification->getRightLbl()->setBackColor(THEME_NOTICE_BACK);
  _notification->getTitleLbl()->setBackColor(THEME_NOTICE_BACK);
  _notification->getMsgLbl()->setBackColor(THEME_NOTICE_BACK);
  _notification->getLeftLbl()->setTextColor(THEME_TEXT);
  _notification->getRightLbl()->setTextColor(THEME_TEXT);
  _notification->getTitleLbl()->setTextColor(THEME_TEXT);
  _notification->getMsgLbl()->setTextColor(THEME_TEXT);

  _notification->setTitleText(STR_NOTIFICATION);
  _notification->setRightText(STR_OK);
}

void FilesContext::runServerInBg()
{
  hideContextMenu();

  if (_server.isWorking())
    _server.stop();
  else
    startFileServer(FileServer::SERVER_MODE_RECEIVE, true);
}

void FilesContext::executeScript()
{
  String file_name = makePathFromBreadcrumbs();
  file_name += "/";
  file_name += _files_list->getCurrItemText();

  size_t f_size = _fs.getFileSize(file_name.c_str());

  if (f_size == 0)
  {
    log_e("Скрипт порожній");
    return;
  }

  char* text_buf;

  if (psramInit())
    text_buf = static_cast<char*>(ps_malloc(f_size + 1));
  else
    text_buf = static_cast<char*>(malloc(f_size + 1));

  if (!text_buf)
  {
    log_e("Помилка виділення пам'яті");
    return;
  }

  hideContextMenu();

  _fs.readFile(file_name.c_str(), text_buf, f_size);
  text_buf[f_size] = '\0';

  _lua_context = new LuaContext();
  if (!_lua_context->execScript(text_buf))
  {
    String msg = _lua_context->getMsg();
    _notification->setMsgText(msg);
    _mode = MODE_NOTIFICATION;
    showNotification(_notification);
    delete _lua_context;
    _lua_context = nullptr;
  }
  else
  {
    _mode = MODE_LUA;
  }

  free(text_buf);
}

void FilesContext::saveWallppSettings()
{
  hideContextMenu();

  String path_to_bmp = makePathFromBreadcrumbs();
  path_to_bmp += "/";
  path_to_bmp += _files_list->getCurrItemText();

  if (!endsWith(path_to_bmp.c_str(), STR_BMP_EXT))
  {
    JpegLoader loader;
    ImageResource* image = loader.load(path_to_bmp.c_str());
    if (!image)
    {
      showToast(STR_FAIL);
      return;
    }
    delete image;
  }

  if (!SettingsManager::set(STR_WALLPP_FILENAME, path_to_bmp))
    showToast(STR_FAIL);
  else
    showToast(STR_SUCCESS);
}
