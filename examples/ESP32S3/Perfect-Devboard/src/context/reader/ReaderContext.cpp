#include "ReaderContext.h"

#include <algorithm>
#include <cstdlib>

#include "../WidgetCreator.h"
#include "context/menu/MenuContext.h"
#include "manager/UsbManager.h"

static const char STR_BOOK_DIR_PREF[] = "book_dir";
static const char STR_BOOK_NAME_PREF[] = "book_name";
static const char STR_READ_BOOK_PAGE[] = "book_page";
static const char STR_BOOK_BRIGHT_PREF[] = "book_bright";
static const char STR_BOOK_NOT_FOUND[] = "Книгу не знайдено";
static const char STR_BOOK_DIR_OPEN_FAILED[] = "Не вдалося відкрити каталог книг";
static const char STR_BOOK_DIR_REFRESH_FAILED[] = "Файл видалено, але не вдалося оновити каталог";
static constexpr char STR_READER_TITLE[] = "Читалка";
static const char STR_INITIAL_PROGRESS[] = "0000/0000";
static const char BOOK_TASK_NAME[] = "cbpt";
static constexpr uint8_t BOOKS_ITEMS_NUM = 7;
static constexpr uint16_t BOOK_ROWS_PER_PAGE = 18;
static constexpr uint16_t BOOK_CHARS_PER_LINE = 28;
static constexpr size_t BOOK_READ_SIZE = BOOK_ROWS_PER_PAGE * BOOK_CHARS_PER_LINE * 2;

bool ReaderContext::loop()
{
  return true;
}

void ReaderContext::savePref()
{
  bool saved = SettingsManager::set(STR_BOOK_DIR_PREF, _dirname);
  saved = SettingsManager::set(STR_BOOK_NAME_PREF, _book_name) && saved;
  saved = SettingsManager::set(STR_READ_BOOK_PAGE, String(_cur_book_page)) && saved;
  saved = SettingsManager::set(STR_BOOK_BRIGHT_PREF, String(_brightness)) && saved;
  if (!saved)
    showToast(STR_FAIL);
}

//-------------------------------------------------------------------------------------------

void ReaderContext::showContextMenuTmpl()
{
  const uint16_t selected = _books_list_menu->getCurrItemID();
  const bool can_delete = selected && selected <= _books.size() && !_books[selected - 1].isDir();
  const bool can_continue = !_book_name.isEmpty() && !_dirname.isEmpty() &&
      _fs.fileExistSilently(getBookPath(_dirname.c_str(), _book_name.c_str()).c_str());
  if (!can_delete && !can_continue)
    return;

  IWidgetContainer* layout = getLayout();
  layout->disable();

  _books_list_menu->disable();

  _context_menu = WidgetCreator::getContextMenu(ID_BOOK_MENU);
  layout->addWidget(_context_menu);

  if (can_continue)
  {
    MenuItem* item = WidgetCreator::getMenuItem(ID_CONT_ITEM);
    item->setLabel(WidgetCreator::getItemLabel(STR_CONTINUE, font_9x15));
    _context_menu->addItem(item);
  }

  if (can_delete)
  {
    MenuItem* del_item = WidgetCreator::getMenuItem(ID_ITEM_DEL);
    _context_menu->addItem(del_item);

    Label* upd_lbl = WidgetCreator::getItemLabel(STR_DELETE, font_9x15);
    del_item->setLabel(upd_lbl);
  }

  _context_menu->setHeight(_context_menu->getItemHeight() * _context_menu->getSize() + 4);
  _context_menu->setPos(UI_WIDTH - _context_menu->getWidth(), UI_HEIGHT - _context_menu->getHeight());

  _state_handler = &ReaderContext::handleMenu;
  layout->enable();
}

void ReaderContext::hideContextMenu()
{
  getLayout()->delWidgetByID(ID_BOOK_MENU);
  _books_list_menu->enable();
  _state_handler = &ReaderContext::handleBooks;
}

void ReaderContext::showRootBooks()
{
  indexDirs();
  showBooksListTmpl();
  fillBooks();
}

void ReaderContext::showBooksListTmpl()
{
  _state_handler = &ReaderContext::handleBooks;

  IWidgetContainer* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  _books_list_menu = WidgetCreator::getDynamicMenu(ID_D_MENU);
  layout->addWidget(_books_list_menu);
  _books_list_menu->setWidth(UI_WIDTH - SCROLLBAR_WIDTH);
  _books_list_menu->setHeight(UI_HEIGHT);
  _books_list_menu->setItemHeight((_books_list_menu->getHeight() - 2) / BOOKS_ITEMS_NUM);

  _books_list_menu->setOnNextItemsLoadHandler(onNextItemsLoad, this);
  _books_list_menu->setOnPrevItemsLoadHandler(onPrevItemsLoad, this);

  _scrollbar = new ScrollBar(ID_SCROLL);
  _scrollbar->setSliderColor(THEME_SCROLLBAR_SLIDER);
  layout->addWidget(_scrollbar);
  _scrollbar->setWidth(SCROLLBAR_WIDTH);
  _scrollbar->setHeight(UI_HEIGHT);
  _scrollbar->setPos(UI_WIDTH - SCROLLBAR_WIDTH, 0);
}

void ReaderContext::fillBooks(uint16_t pos)
{
  _books_list_menu->delWidgets();

  const size_t book_count = std::min<size_t>(_books.size(), UINT16_MAX);
  if (!book_count)
    pos = 0;
  else if (pos >= book_count)
    pos = book_count - 1;

  std::vector<MenuItem*> items;
  makeBooksItems(items, pos, _books_list_menu->getItemsPerPage());

  for (MenuItem* item : items)
    _books_list_menu->addItem(item);

  _scrollbar->setMax(book_count);
  _scrollbar->setValue(pos);
}

void ReaderContext::makeBooksItems(std::vector<MenuItem*>& items, uint16_t file_pos, uint8_t size)
{
  if (file_pos >= _books.size())
    return;

  const size_t end = std::min<size_t>(_books.size(), UINT16_MAX);
  const size_t read_to = std::min<size_t>(file_pos + size, end);

  items.clear();
  items.reserve(read_to - file_pos);

  for (size_t i = file_pos; i < read_to; ++i)
  {
    MenuItem* item = WidgetCreator::getMenuItem(i + 1);
    items.push_back(item);

    Label* lbl = new Label(1);
    lbl->setTextColor(THEME_TEXT);
    item->setLabel(lbl);
    lbl->setAutoscrollInFocus(true);
    lbl->setFont(font_9x15);
    if (_books[i].isDir())
      item->setImage(WidgetCreator::getFolderIcon());
    lbl->setText(_books[i].getName());
  }
}

void ReaderContext::showReadTmpl()
{
  _state_handler = &ReaderContext::handleReading;

  IWidgetContainer* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  layout->setBackColor(THEME_READER_BACK);

  _progress_lbl = new Label(ID_PROGRESS_LBL);
  layout->addWidget(_progress_lbl);
  _progress_lbl->setText(STR_INITIAL_PROGRESS);
  _progress_lbl->setTextColor(THEME_TEXT);
  _progress_lbl->setBackColor(THEME_READER_BACK);
  _progress_lbl->initWidthToFit(5);
  _progress_lbl->setPos(0, UI_HEIGHT - _progress_lbl->getHeight());

  _page = new Label(ID_PAGE_LBL);
  layout->addWidget(_page);
  _page->setMultiline(true);
  _page->setWidth(UI_WIDTH - 10);
  _page->setHeight(UI_HEIGHT - _progress_lbl->getHeight() - 5);
  _page->setPos(5, 0);
  _page->setBackColor(THEME_READER_BACK);
  _page->setTextColor(THEME_TEXT);

  _display.setBrightness(_brightness);
}

const char* ReaderContext::storageRoot() const
{
  return _on_usb ? FileManager::USB_MOUNTPOINT : STR_ROOT;
}

void ReaderContext::showSDErrTmpl()
{
  _state_handler = &ReaderContext::handleStorageError;
  setLayout(WidgetCreator::createNoSdCardLayout(STR_READER_TITLE));
}

void ReaderContext::showUsbWaitTmpl()
{
  _state_handler = &ReaderContext::handleUsbWait;
  setLayout(WidgetCreator::createUsbWaitLayout());
}

void ReaderContext::indexDirs()
{
  if (_explorer.setRoot(storageRoot()) != FileExplorer::OK)
    showToast(STR_FAIL);
}

bool ReaderContext::indexBooks()
{
  if (_explorer.open(_dirname) != FileExplorer::OK)
  {
    showToast(STR_FAIL);
    return false;
  }

  return true;
}

void ReaderContext::handleNextItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id)
{
  if (!cur_id)
    return;

  makeBooksItems(items, cur_id, size);
}

void ReaderContext::handlePrevItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id)
{
  if (!cur_id)
    return;

  uint16_t item_pos = cur_id - 1;

  if (!item_pos)
    return;

  if (cur_id > size)
    item_pos = cur_id - size - 1;
  else
  {
    item_pos = 0;
    _scrollbar->setValue(cur_id);
  }

  makeBooksItems(items, item_pos, size);
}

void ReaderContext::onNextItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id, void* arg)
{
  ReaderContext* self = static_cast<ReaderContext*>(arg);
  self->handleNextItemsLoad(items, size, cur_id);
}

void ReaderContext::onPrevItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id, void* arg)
{
  ReaderContext* self = static_cast<ReaderContext*>(arg);
  self->handlePrevItemsLoad(items, size, cur_id);
}

void ReaderContext::showLoadBookTmpl()
{
  _state_handler = &ReaderContext::handleLoading;

  IWidgetContainer* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);
  layout->setBackColor(COLOR_MAIN_BACK);

  Label* load_msg = new Label(1);
  load_msg->setTextColor(THEME_TEXT);
  load_msg->setBackColor(COLOR_MAIN_BACK);
  layout->addWidget(load_msg);
  load_msg->setText(STR_LOADING);
  load_msg->setWidth(UI_WIDTH);
  load_msg->setFont(font_10x20);
  load_msg->setTextSize(2);
  load_msg->setAlign(IWidget::ALIGN_CENTER);
  load_msg->setGravity(IWidget::GRAVITY_CENTER);
  load_msg->setPos(0, getCenterY(load_msg));
}

void ReaderContext::openBook(bool continue_reading)
{
  if (!_bytes_buff)
  {
    showToast(STR_FAIL);
    return;
  }

  if (continue_reading)
  {
    if ((_dirname.isEmpty() || _book_name.isEmpty()))
      return;
  }
  else
  {
    _book_name = _books_list_menu->getCurrItemText();
    _book_pos = _books_list_menu->getCurrItemID() - 1;
    _cur_book_page = 0;
  }

  portENTER_CRITICAL(&_book_task_lock);
  _need_load_book = true;
  _is_book_loading = true;
  portEXIT_CRITICAL(&_book_task_lock);

  if (xTaskCreatePinnedToCore(createBookPagesTask, BOOK_TASK_NAME, 5 * 512, this, 10, NULL, 0) != pdPASS)
  {
    portENTER_CRITICAL(&_book_task_lock);
    _is_book_loading = false;
    _need_load_book = false;
    portEXIT_CRITICAL(&_book_task_lock);
    showToast(STR_FAIL);
    return;
  }

  showLoadBookTmpl();
}

String ReaderContext::getBookPath(const char* dirname, const char* book_name)
{
  String book_path = dirname;
  if (book_path != STR_ROOT)
    book_path += STR_ROOT;
  book_path += book_name;
  return book_path;
}

//-------------------------------------------------------------------------------------------

ReaderContext::ReaderContext(const String& directory, const String& book)
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  if (!_fs.isMounted() && !_fs.isUsbMounted())
  {
    showSDErrTmpl();
    return;
  }

  _on_usb = !_fs.isMounted();
  initStorage(directory, book);
}

void ReaderContext::initStorage(const String& directory, const String& book)
{
  if (!_bytes_buff)
  {
    if (psramInit())
      _bytes_buff = static_cast<char*>(ps_malloc(BOOK_READ_SIZE + 1));

    if (!_bytes_buff)
      _bytes_buff = static_cast<char*>(malloc(BOOK_READ_SIZE + 1));
  }

  _old_brightness = _display.getBrightness();

  const String book_brightness = SettingsManager::get(STR_BOOK_BRIGHT_PREF);

  if (book_brightness.isEmpty())
    _brightness = _old_brightness;
  else
    _brightness = atoi(book_brightness.c_str());

  _dirname = SettingsManager::get(STR_BOOK_DIR_PREF);
  _book_name = SettingsManager::get(STR_BOOK_NAME_PREF);
  _cur_book_page = atoi(SettingsManager::get(STR_READ_BOOK_PAGE).c_str());

  _explorer.setShowHidden(SettingsManager::get(STR_PREF_SHOW_HIDDEN, STR_FILE_SETTINGS_DIR) == STR_VALUE_ONE);
  _explorer.setExtensions({STR_TXT_EXT});
  showBooksListTmpl();
  indexDirs();
  fillBooks();
  if (!directory.isEmpty() && !book.isEmpty())
  {
    if (_explorer.open(directory) != FileExplorer::OK ||
        !_fs.fileExistSilently(_explorer.getEntryPath(book).c_str()))
    {
      indexDirs();
      showToast(STR_BOOK_NOT_FOUND);
      return;
    }
    _dirname = _explorer.getPath();
    _book_name = book;
    _cur_book_page = 0;
    showBooksListTmpl();
    fillBooks();
    openBook(true);
  }
  else if (!_on_usb && directory.isEmpty() && !_dirname.isEmpty() && _dirname != STR_ROOT)
  {
    const FileExplorer::Result result = _explorer.open(_dirname);
    if (result == FileExplorer::OK)
    {
      showBooksListTmpl();
      fillBooks();
    }
    else if (result != FileExplorer::NOT_FOUND)
    {
      showToast(STR_BOOK_DIR_OPEN_FAILED);
    }
  }
}

ReaderContext::~ReaderContext()
{
  portENTER_CRITICAL(&_book_task_lock);
  _need_load_book = false;
  portEXIT_CRITICAL(&_book_task_lock);

  while (isBookLoading())
    delay(1);

  free(_bytes_buff);
}

bool ReaderContext::isBookLoading()
{
  portENTER_CRITICAL(&_book_task_lock);
  const bool is_loading = _is_book_loading;
  portEXIT_CRITICAL(&_book_task_lock);
  return is_loading;
}

ReaderContext::Action ReaderContext::readAction()
{
  if (_input.isReleased(BtnID::BTN_R_DOWN))
    return Action::OPEN_MENU;
  if (_input.isPressed(BtnID::BTN_BACK))
    return Action::EXIT;
  if (_input.isHolded(BtnID::BTN_UP))
    return Action::UP;
  if (_input.isHolded(BtnID::BTN_DOWN))
    return Action::DOWN;
  if (_input.isReleased(BtnID::BTN_RIGHT))
    return Action::NEXT;
  if (_input.isReleased(BtnID::BTN_LEFT))
    return Action::PREVIOUS;
  if (_input.isReleased(BtnID::BTN_OK))
    return Action::SELECT;
  if (_input.isReleased(BtnID::BTN_BACK))
    return Action::BACK;

  return Action::NONE;
}

void ReaderContext::update()
{
  (this->*_state_handler)();
}

void ReaderContext::selectBook()
{
  const uint16_t id = _books_list_menu->getCurrItemID();
  if (id && id <= _books.size())
  {
    if (_books[id - 1].isDir())
    {
      if (_explorer.openChild(_books[id - 1].getName()) == FileExplorer::OK)
        fillBooks();
      else
        showToast(STR_FAIL);
    }
    else
    {
      _dirname = _explorer.getPath();
      openBook(false);
    }
  }
}

void ReaderContext::selectMenuItem()
{
  const uint16_t id = _context_menu->getCurrItemID();

  if (id == ID_ITEM_DEL)
  {
    const String selected_name = _books_list_menu->getCurrItemText();
    if (selected_name.isEmpty())
      return;

    if (_explorer.removeFile(selected_name))
    {
      const uint16_t selected = _books_list_menu->getCurrItemID();
      _book_pos = selected > 1 ? selected - 2 : 0;

      hideContextMenu();
      if (_explorer.refresh() != FileExplorer::OK)
        showToast(STR_BOOK_DIR_REFRESH_FAILED);
      updateBookPos();
      fillBooks(_book_pos);
    }
    else
    {
      showToast(STR_FAIL);
    }
  }
  else if (id == ID_CONT_ITEM)
  {
    if (!_fs.fileExistSilently(getBookPath(_dirname.c_str(), _book_name.c_str()).c_str()) ||
        _explorer.open(_dirname) != FileExplorer::OK)
    {
      showToast(STR_BOOK_NOT_FOUND);
      return;
    }
    showBooksListTmpl();
    fillBooks();
    openBook(true);
  }
}

void ReaderContext::toggleBrightnessEdit()
{
  _brightness_edit_en = !_brightness_edit_en;

  if (_brightness_edit_en)
  {
    _input.enableBtn(BtnID::BTN_UP);
    _input.enableBtn(BtnID::BTN_DOWN);
    _input.enableBtn(BtnID::BTN_BACK);
    _progress_lbl->setVisibility(IWidget::VISIBLE);
  }
  else
  {
    _input.disableBtn(BtnID::BTN_UP);
    _input.disableBtn(BtnID::BTN_DOWN);
    _input.disableBtn(BtnID::BTN_BACK);
    _progress_lbl->setVisibility(IWidget::INVISIBLE);
  }
}

void ReaderContext::leaveBook()
{
  if (!_brightness_edit_en)
  {
    _input.enableBtn(BtnID::BTN_UP);
    _input.enableBtn(BtnID::BTN_DOWN);
    _input.enableBtn(BtnID::BTN_BACK);
    _brightness_edit_en = true;
  }

  _display.setBrightness(_old_brightness);

  savePref();
  if (!indexBooks())
  {
    showRootBooks();
    return;
  }

  showBooksListTmpl();
  for (size_t i = 0; i < _books.size(); ++i)
    if (_book_name == _books[i].getName())
    {
      _book_pos = i;
      break;
    }
  fillBooks(_book_pos);
}

void ReaderContext::openParent()
{
  const char* root = storageRoot();
  if (_explorer.getPath() == root)
  {
    openContext(new MenuContext());
  }
  else if (_explorer.openParent() != FileExplorer::OK)
  {
    showToast(STR_FAIL);
  }
  else if (_explorer.getPath() == root)
  {
    showBooksListTmpl();
    fillBooks();
  }
  else
  {
    fillBooks();
  }
}

void ReaderContext::handleMenu()
{
  switch (readAction())
  {
    case Action::UP:
      _context_menu->focusUp();
      break;
    case Action::DOWN:
      _context_menu->focusDown();
      break;
    case Action::SELECT:
      selectMenuItem();
      break;
    case Action::BACK:
      hideContextMenu();
      break;
    default:
      break;
  }
}

void ReaderContext::handleBooks()
{
  switch (readAction())
  {
    case Action::OPEN_MENU:
      showContextMenuTmpl();
      break;
    case Action::UP:
      _books_list_menu->focusUp();
      _scrollbar->scrollUp();
      break;
    case Action::DOWN:
      _books_list_menu->focusDown();
      _scrollbar->scrollDown();
      break;
    case Action::SELECT:
      selectBook();
      break;
    case Action::BACK:
      openParent();
      break;
    default:
      break;
  }
}

void ReaderContext::handleReading()
{
  switch (readAction())
  {
    case Action::EXIT:
      leaveBook();
      break;
    case Action::UP:
      if (_brightness_edit_en && _brightness + 5 < 255)
      {
        _brightness += 5;
        _display.setBrightness(_brightness);
      }
      break;
    case Action::DOWN:
      if (_brightness_edit_en && _brightness > 10)
      {
        _brightness -= 5;
        _display.setBrightness(_brightness);
      }
      break;
    case Action::PREVIOUS:
      loadBookPage(true);
      break;
    case Action::NEXT:
      loadBookPage();
      break;
    case Action::SELECT:
      toggleBrightnessEdit();
      break;
    default:
      break;
  }
}

void ReaderContext::handleLoading()
{
  if (_input.isReleased(BtnID::BTN_BACK))
  {
    _state_handler = &ReaderContext::handleCanceling;
    portENTER_CRITICAL(&_book_task_lock);
    _need_load_book = false;
    portEXIT_CRITICAL(&_book_task_lock);
  }
  else if (!isBookLoading())
  {
    if (_pages.empty())
    {
      showToast(STR_FAIL);
      if (indexBooks())
      {
        showBooksListTmpl();
        fillBooks();
      }
      else
      {
        showRootBooks();
      }
      return;
    }
    if (_cur_book_page >= _pages.size())
      _cur_book_page = _pages.size() - 1;
    showReadTmpl();
    loadBookPage(false, true);
  }
}

void ReaderContext::handleCanceling()
{
  if (!isBookLoading())
    cancelBookLoad();
}

void ReaderContext::handleStorageError()
{
  if (_input.isReleased(BtnID::BTN_OK))
  {
    if (_fs.isUsbMounted())
    {
      _on_usb = true;
      initStorage();
    }
    else if (_usb.enableMscHost())
    {
      if (_fs.isUsbMounted())
      {
        _on_usb = true;
        initStorage();
      }
      else
      {
        showUsbWaitTmpl();
      }
    }
    else
    {
      showToast(STR_FAIL);
    }
  }
  else if (_input.isReleased(BtnID::BTN_BACK))
  {
    openContext(new MenuContext());
  }
}

void ReaderContext::handleUsbWait()
{
  if (_fs.isUsbMounted() || (_usb.isMscDeviceConnected() && _usb.mountMsc()))
  {
    _on_usb = true;
    initStorage();
    return;
  }

  if (_input.isReleased(BtnID::BTN_BACK))
  {
    _usb.disableMscHost();
    showSDErrTmpl();
  }
}

void ReaderContext::updateBookPos()
{
  if (_books.empty())
    _book_pos = 0;
  else if (_book_pos >= _books.size())
    _book_pos = _books.size() - 1;
}

void ReaderContext::updateReadProgress()
{
  String prog_txt;
  prog_txt += _cur_book_page + 1;
  prog_txt += STR_ROOT;
  prog_txt += _pages.size();

  _progress_lbl->setText(prog_txt);
  _progress_lbl->updateWidthToFit();
}

//------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void ReaderContext::loadBookPage(bool is_back_read, bool is_first_read)
{
  size_t next = _cur_book_page;
  if (is_back_read)
  {
    if (!next)
      return;

    --next;
  }
  else if (!is_first_read)
  {
    if (++next >= _pages.size())
      return;
  }

  setCpuFrequency(FREQ_MAX);
  const String book_path = getBookPath(_dirname.c_str(), _book_name.c_str());
  const BookPage& page = _pages[next];
  const size_t bytes_read = _fs.readFile(book_path.c_str(), _bytes_buff, page.bytes_to_read, page.start_seek_pos);
  if (bytes_read != page.bytes_to_read)
  {
    setCpuFrequency(FREQ_MIN);
    if (is_first_read)
    {
      _display.setBrightness(_old_brightness);
      showBooksListTmpl();
      fillBooks(_book_pos);
    }
    showToast(STR_FAIL);
    return;
  }

  _cur_book_page = next;
  _bytes_buff[bytes_read] = '\0';

  _page->setText(_bytes_buff);
  updateReadProgress();
  setCpuFrequency(FREQ_MIN);
}

void ReaderContext::createBookPagesTask(void* params)
{
  ReaderContext* self = static_cast<ReaderContext*>(params);
  self->setCpuFrequency(FREQ_MAX);

  self->_pages.clear();
  self->_pages.reserve(200);

  // vTaskDelete не викликає деструктори локальних об'єктів.
  {
    const String book_path = getBookPath(self->_dirname.c_str(), self->_book_name.c_str());
    size_t seek_pos = 0;
    unsigned long ts = millis();
    FILE* file = _fs.openFile(book_path.c_str(), STR_READ_MODE);

    while (file)
    {
      portENTER_CRITICAL(&self->_book_task_lock);
      const bool need_load_book = self->_need_load_book;
      portEXIT_CRITICAL(&self->_book_task_lock);
      if (!need_load_book)
        break;

      const size_t bytes_read = _fs.readFromFile(file, self->_bytes_buff, BOOK_READ_SIZE, seek_pos);
      if (bytes_read == 0)
        break;

      self->_bytes_buff[bytes_read] = '\0';
      const size_t bytes_placed = self->placeUniMultiline(self->_bytes_buff, BOOK_ROWS_PER_PAGE, BOOK_CHARS_PER_LINE);
      if (!bytes_placed)
        break;

      self->_pages.push_back({seek_pos, bytes_placed});
      seek_pos += bytes_placed;

      if (millis() - ts > WDT_GUARD_TIME)
      {
        delay(1);
        ts = millis();
      }
    }

    if (file)
    {
      if (ferror(file))
        self->_pages.clear();
      _fs.closeFile(file);
    }
  }

  self->_pages.shrink_to_fit();

  self->setCpuFrequency(FREQ_MIN);
  portENTER_CRITICAL(&self->_book_task_lock);
  self->_is_book_loading = false;
  portEXIT_CRITICAL(&self->_book_task_lock);
  vTaskDelete(NULL);
}

size_t ReaderContext::placeUniMultiline(const char* str, uint16_t rows, uint16_t chars_per_line)
{
  size_t placed_bytes = 0;
  uint16_t current_row = 1;
  uint16_t current_col = 0;

  const unsigned char* p = reinterpret_cast<const unsigned char*>(str);
  size_t char_len{0};

  while (*p && current_row <= rows)
  {
    if ((*p & 0xE0) == 0xC0)
    {
      if (!p[1])
        break;

      char_len = 2;
    }
    else
    {
      char_len = 1;
    }

    if (*p == '\n')
    {
      if (current_row < rows)
      {
        placed_bytes += 1;
        ++p;
        ++current_row;
        current_col = 0;
        continue;
      }
      else
      {
        break;
      }
    }

    if (current_col >= chars_per_line)
    {
      ++current_row;
      current_col = 0;
      if (current_row > rows)
        break;
    }

    placed_bytes += char_len;
    p += char_len;
    ++current_col;
  }
  return placed_bytes;
}

void ReaderContext::cancelBookLoad()
{
  if (indexBooks())
  {
    showBooksListTmpl();
    fillBooks(_book_pos);
  }
  else
  {
    showRootBooks();
  }
}
