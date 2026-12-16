#include "FilesContext.h"

#include "lib/qr/QR_Gen.h"
#include "manager/SettingsManager.h"
#include "manager/res/BmpLoader.h"
#include "manager/res/JpegLoader.h"
//
#include "../WidgetCreator.h"
#include "./res/folder.h"
#include "./res/ico_audio.h"
#include "./res/ico_img.h"
#include "./res/ico_txt.h"
#include "context/editor/EditorContext.h"
#include "context/menu/MenuContext.h"
#include "context/mp3/Mp3Context.h"
#include "context/reader/ReaderContext.h"
#include "widget/menu/item/MenuItem.h"
#include "widget/menu/item/ToggleItem.h"
#include "widget/progress/ProgressBar.h"

static constexpr uint16_t CONTEXT_MENU_MARGIN{2};
static constexpr uint16_t CONTEXT_MENU_GAP{1};
static constexpr uint16_t CONTEXT_SCROLLBAR_WIDTH{4};
static constexpr uint16_t CONTEXT_TOGGLE_WIDTH{24};
static constexpr uint16_t CONTEXT_TOGGLE_HEIGHT{12};
static constexpr char FILE_SETTINGS_DIR[] = "files";
static constexpr char SHOW_HIDDEN_SETTING[] = "show_hidden";

static const char STR_JPG_EXT[] = ".jpg";
static const char STR_JPEG_EXT[] = ".jpeg";

#define UPD_TRACK_INF_INTERVAL 1000UL
#define PADDING_BOTT 45

const char STR_SIZE[] = "File size:";
const char STR_LUA_EXT[] = ".lua";
const char STR_BMP_EXT[] = ".bmp";
const char STR_SET_WALLPP[] = "На шпалери";
const char STR_BACK_IMPORT[] = "Отримати у фоні";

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

  _ico_txt = _dir_img->clone(1);
  _ico_txt->setSrc(ICO_TXT);
  _ico_audio = _dir_img->clone(1);
  _ico_audio->setSrc(ICO_AUDIO);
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

  _fs.onTaskDone(taskDone, this);

  _explorer.setShowHidden(SettingsManager::get(SHOW_HIDDEN_SETTING, FILE_SETTINGS_DIR) == "1");
  if (_explorer.setRoot("/") != FileExplorer::OK)
  {
    showSDErrTmpl();
    return;
  }
  showFilesTmpl();
  fillFilesTmpl();

  // _input.onKeyPressed(keyPressedHandler, this);
  // _input.setKeyboardLayout(ESP_USB_HOST_KEYBOARD_LAYOUT_EN_US);
}

FilesContext::~FilesContext()
{
  delete _dir_img;
  delete _ico_txt;
  delete _ico_audio;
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
  _msg_lbl->setWidth(UI_WIDTH - DISPLAY_CUTOUT * 2);
  _msg_lbl->setPos(DISPLAY_CUTOUT, DISPLAY_PADDING);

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

  _task_progress = new ProgressBar(ID_PROGRESS);
  layout->addWidget(_task_progress);
  _task_progress->setBackColor(THEME_PROGRESS_BACK);
  _task_progress->setProgressColor(THEME_PROGRESS_FILL);
  _task_progress->setBorderColor(THEME_PROGRESS_BORDER);
  _task_progress->setMax(100);
  _task_progress->setWidth(UI_WIDTH - 5 * 8);
  _task_progress->setHeight(20);
  _task_progress->setProgress(0);
  _task_progress->setPos((UI_WIDTH - _task_progress->getWidth()) / 2, UI_HEIGHT / 2 + 2);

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
  _scrollbar->setHeight(UI_HEIGHT - PADDING_BOTT - DISPLAY_CUTOUT);
  _scrollbar->setPos(UI_WIDTH - SCROLLBAR_WIDTH, DISPLAY_CUTOUT);
  _scrollbar->setBackColor(COLOR_MAIN_BACK);

  Label* size_title_lbl = new Label(ID_SIZE_TITLE_LBL);
  layout->addWidget(size_title_lbl);
  size_title_lbl->setText(STR_SIZE);
  size_title_lbl->setTextColor(THEME_TEXT);
  size_title_lbl->setBackColor(COLOR_MAIN_BACK);
  size_title_lbl->initWidthToFit();
  size_title_lbl->setPos(DISPLAY_CUTOUT, UI_HEIGHT - size_title_lbl->getHeight() * 2 - 2);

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
  _file_pos_lbl->setPos(DISPLAY_CUTOUT, UI_HEIGHT - _file_pos_lbl->getHeight() - 2);

  _files_list = WidgetCreator::getDynamicMenu(ID_DYNAMIC_MENU);
  layout->addWidget(_files_list);
  _files_list->setHeight(UI_HEIGHT - DISPLAY_CUTOUT - (UI_HEIGHT - _file_size_lbl->getYPos()) - 2);
  _files_list->setPos(0, DISPLAY_CUTOUT);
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

  _context_menu = new FixedMenu(ID_CNTXT_MENU);
  getLayout()->addWidget(_context_menu);
  _context_menu->setItemHeight(18);
  _context_menu->setWidth((float)UI_WIDTH / 2.2);
  _context_menu->setBackColor(COLOR_MAIN_BACK);
  _context_menu->setBorder(true);
  _context_menu->setBorderColor(THEME_CONTEXT_BORDER);
  _context_menu->setLooped(true);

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
      const String filename = _files[id - 1].getName();
      const int32_t dot = filename.lastIndexOf('.');
      String extension = dot >= 0 ? filename.substring(dot) : String();
      extension.toLowerCase();

      if (filename.endsWith(".txt"))
      {
        MenuItem* read_item = WidgetCreator::getMenuItem(ID_ITEM_READ);
        _context_menu->addItem(read_item);
        read_item->setLabel(WidgetCreator::getItemLabel("Читати", font_9x15));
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
      else if (extension == STR_JPG_EXT || extension == STR_JPEG_EXT)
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
      play_item->setLabel(WidgetCreator::getItemLabel("Відтворити", font_9x15));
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
  const uint16_t available_height = menu_bottom - DISPLAY_CUTOUT;
  const uint16_t max_items = (available_height - 4) / _context_menu->getItemHeight();
  const uint16_t visible_items = _context_menu->getSize() < max_items ? _context_menu->getSize() : max_items;
  const uint16_t menu_height = visible_items * _context_menu->getItemHeight() + 4;
  const uint16_t scrollbar_x = _scrollbar->getXPos() - CONTEXT_SCROLLBAR_WIDTH - CONTEXT_MENU_GAP;
  const uint16_t menu_y = menu_bottom - menu_height;
  _context_menu->setHeight(menu_height);
  _context_menu->setPos(scrollbar_x - CONTEXT_MENU_GAP - _context_menu->getWidth(), menu_y);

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
  _settings_menu->setHeight(UI_HEIGHT - DISPLAY_CUTOUT);
  _settings_menu->setPos(0, DISPLAY_CUTOUT);
  _settings_menu->setItemHeight((UI_HEIGHT - DISPLAY_CUTOUT - 2) / 5);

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
  item->setLabel(WidgetCreator::getItemLabel("Показувати приховані", font_9x15));
  item->getToggle()->setWidth(40);
  item->getToggle()->setHeight(20);
  item->getToggle()->setCornerRadius(7);
  item->setOn(_explorer.isShowingHidden());
  _mode = MODE_SETTINGS;
  setLayout(layout);
}

//-------------------------------------------------------------------------------------------

void FilesContext::showDialog(Mode mode)
{
  IWidgetContainer* layout = WidgetCreator::getEmptyLayout();
  layout->setBackColor(COLOR_MAIN_BACK);

  _dialog_txt = new TextBox(ID_DIALOG_TXT);
  _dialog_txt->setHintColor(THEME_INPUT_HINT);
  layout->addWidget(_dialog_txt);

  _dialog_txt->setHPadding(5);
  _dialog_txt->setWidth(UI_WIDTH - 10);
  _dialog_txt->setHeight(40);
  _dialog_txt->setBackColor(THEME_INPUT_BACK);
  _dialog_txt->setTextColor(THEME_INPUT_TEXT);
  _dialog_txt->setTextSize(2);
  _dialog_txt->setPos(5, DISPLAY_CUTOUT);
  _dialog_txt->setCornerRadius(3);

  _mode = mode;
  if (_mode == MODE_RENAME_DIALOG)
  {
    _old_name = _files_list->getCurrItemText();
    _dialog_txt->setText(_old_name);
  }

  setLayout(layout);  // Не переносити на початок метода

  _keyboard = WidgetCreator::getStandardEnKeyboard(ID_KEYBOARD);
  layout->addWidget(_keyboard);

  _keyboard->setPos(0, _dialog_txt->getBottomYPos() + 5);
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
    {
      showResultToast(false);
    }
    else
    {
      showCopyingTmpl();
      _task_runnning = true;
    }
  }

  _has_moving_file = false;
  _has_copying_file = false;

  _path_from = "";
  _name_from = "";
}

void FilesContext::removeFile()
{
  if (!_explorer.startRemoving(_files_list->getCurrItemText()))
  {
    showResultToast(false);
  }
  else
  {
    _remove_pos = _files_list->getCurrItemID() - 1;
    _removal_pending = true;
    showRemovingTmpl();
    _task_runnning = true;
  }
}

//-------------------------------------------------------------------------------------------

void FilesContext::update()
{
  if (_mode == MODE_SD_UNCONN)
  {
    if (_input.isReleased(BtnID::BTN_BACK))
      exit();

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
      exit();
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
      else if (_mode == MODE_COPYING)
      {
        _task_progress->setProgress(_fs.getCopyProgress());
        _upd_msg_time = millis();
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
  else if (_task_runnning && _task_done)
  {
    _task_runnning = false;
    _task_done = false;

    showResultToast(_task_done_result);

    uint16_t file_pos = 0;
    if (_removal_pending)
    {
      file_pos = _remove_pos;
      if (_task_done_result && file_pos > 0)
        --file_pos;
      _removal_pending = false;
    }

    indexCurDir();
    showFilesTmpl();
    fillFilesTmpl(file_pos);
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
    const bool show_hidden = !_explorer.isShowingHidden();
    if (SettingsManager::set(SHOW_HIDDEN_SETTING, show_hidden ? "1" : "0", FILE_SETTINGS_DIR))
    {
      _explorer.setShowHidden(show_hidden);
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
  const int32_t dot = name.lastIndexOf('.');
  String extension = dot >= 0 ? name.substring(dot) : String();
  extension.toLowerCase();
  if (name.endsWith(".mp3") || name.endsWith(".flac") || name.endsWith(".aac") || name.endsWith(".fm"))
  {
    openContext(new Mp3Context(_explorer.getPath(), name));
    return;
  }
  if (extension == STR_BMP_EXT || extension == STR_JPG_EXT || extension == STR_JPEG_EXT)
  {
    showImagePreview();
    return;
  }

  const char* text_extensions[] = {".txt", ".csv", ".lua", ".log"};
  bool is_text = dot < 0;
  for (const char* text_extension : text_extensions)
  {
    if (extension == text_extension)
    {
      is_text = true;
      break;
    }
  }
  if (!is_text)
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

  const int32_t dot = path.lastIndexOf('.');
  String extension = dot >= 0 ? path.substring(dot) : String();
  extension.toLowerCase();
  if (extension == STR_BMP_EXT)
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

void FilesContext::exit()
{
  // _input.onKeyPressed(nullptr, nullptr);
  openContext(new MenuContext());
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
    exit();
  }
}

void FilesContext::indexCurDir()
{
  if (_explorer.refresh() != FileExplorer::OK)
    showToast(STR_FAIL);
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

void FilesContext::taskDoneHandler(bool result)
{
  _task_done = true;
  _task_done_result = result;
}

void FilesContext::taskDone(bool result, void* arg)
{
  FilesContext* self = static_cast<FilesContext*>(arg);
  self->taskDoneHandler(result);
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
    else
    {
      const String name = filename;
      const int32_t dot = name.lastIndexOf('.');
      String extension = dot >= 0 ? name.substring(dot) : String();
      extension.toLowerCase();
      if (extension == ".lua" || extension == ".txt" || extension == ".csv" || extension == ".log" || extension == ".md")
        item->setImage(_ico_txt->clone(1));
      else if (extension == ".mp3" || extension == ".aac" || extension == ".flac" || extension == ".m4a" ||
               extension == ".ogg" || extension == ".asx" || extension == ".pls" || extension == ".fm")
        item->setImage(_ico_audio->clone(1));
      else if (extension == STR_BMP_EXT || extension == STR_JPG_EXT || extension == STR_JPEG_EXT)
        item->setImage(_ico_img->clone(1));
    }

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
  const uint8_t H_MARGIN{20};
  const uint8_t V_MARGIN{35};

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

  String path_to_image = makePathFromBreadcrumbs();
  path_to_image += "/";
  path_to_image += _files_list->getCurrItemText();

  const int32_t dot = path_to_image.lastIndexOf('.');
  String extension = dot >= 0 ? path_to_image.substring(dot) : String();
  extension.toLowerCase();
  if (extension == STR_JPG_EXT || extension == STR_JPEG_EXT)
  {
    JpegLoader loader;
    ImageResource* image = loader.load(path_to_image.c_str());
    if (!image)
    {
      showToast(STR_FAIL);
      return;
    }

    delete image;
  }

  if (!SettingsManager::set(STR_WALLPP_FILENAME, path_to_image))
    showToast(STR_FAIL);
  else
    showToast(STR_SUCCESS);
}

// void FilesContext::keyPressedHandler(const EspUsbHostKeyboardEvent& event, void* arg)
// {
//   FilesContext* self = static_cast<FilesContext*>(arg);

//   switch (event.keycode)
//   {
//     case Input::KEY_UP_ARROW:
//       self->post([self]()
//                  { self->up(); });
//       return;

//     case Input::KEY_DOWN_ARROW:
//       self->post([self]()
//                  { self->down(); });
//       return;

//     case Input::KEY_ESCAPE:
//     case Input::KEY_BACKSPACE:
//       self->post([self]()
//                  { self->back(); });
//       return;
//     case Input::KEY_ENTER:
//       self->post([self]()
//                  { self->ok(); });
//       return;
//   }

//   if (self->_mode == MODE_NEW_DIR_DIALOG || self->_mode == MODE_RENAME_DIALOG)
//   {
//     if (event.ascii >= 0x20 && event.ascii != 0x7F)
//     {
//       char single_char = (char)event.ascii;
//       self->post([self, single_char]()
//                  { self->_dialog_txt->addChar(single_char); });
//     }
//     else
//     {
//       log_e("Невідомий код клавіші: 0x%02X\n", event.keycode);
//     }
//   }
// }
