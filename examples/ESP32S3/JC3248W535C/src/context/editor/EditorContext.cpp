#include "EditorContext.h"

#include <cstring>

#include "../WidgetCreator.h"
#include "manager/FileManager.h"

static constexpr uint16_t ID_EDITOR{1};
static constexpr uint16_t ID_KEYBOARD{2};
static constexpr uint16_t ID_MENU{3};
static constexpr uint16_t ID_TOGGLE_KEYBOARD{4};
static constexpr uint16_t ID_SAVE{5};
static constexpr uint16_t ID_EXIT{6};
static constexpr uint16_t ID_EDITOR_CONTAINER{7};
static constexpr uint16_t ID_UNDO{8};
static constexpr uint16_t TOOLBAR_HEIGHT{32};
static constexpr uint16_t KEYBOARD_HEIGHT{150};

EditorContext::EditorContext(const String& path) : _path{path}
{
  setCpuFrequency(FREQ_MAX);
  IWidgetContainer* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  const char* labels[] = {"Клавіатура", "Скасувати", "Зберегти", "Вихід"};
  const uint16_t ids[] = {ID_TOGGLE_KEYBOARD, ID_UNDO, ID_SAVE, ID_EXIT};
  for (uint16_t i = 0; i < 4; ++i)
  {
    Label* button = new Label(ids[i]);
    button->setText(labels[i]);
    button->setFont(font_6x12);
    button->setPos(i * (UI_WIDTH / 4), 0);
    button->setWidth(UI_WIDTH / 4 - 2);
    button->setHeight(TOOLBAR_HEIGHT);
    button->setBackColor(COLOR_BTN_BACK);
    button->setTextColor(COLOR_WHITE);
    button->setGravity(IWidget::GRAVITY_CENTER);
    button->setAlign(IWidget::ALIGN_CENTER);
    button->setTouchable(true);
    layout->addWidget(button);
  }

  _editor_container = new EmptyLayout(ID_EDITOR_CONTAINER);
  _editor_container->setPos(0, TOOLBAR_HEIGHT);
  _editor_container->setWidth(UI_WIDTH);
  _editor_container->setHeight(UI_HEIGHT - TOOLBAR_HEIGHT);
  _editor_container->setBackColor(COLOR_MAIN_BACK);
  layout->addWidget(_editor_container);

  _editor = new TextArea(ID_EDITOR);
  _editor->setWidth(UI_WIDTH);
  _editor->setHeight(UI_HEIGHT - TOOLBAR_HEIGHT);
  _editor->setFont(font_6x12);
  _editor->setBackColor(COLOR_MAIN_BACK);
  _editor->setTextColor(COLOR_WHITE);
  _editor->setCursorColor(COLOR_WHITE);
  _editor->setShowLineNumbers(true);
  _editor_container->addWidget(_editor);

  struct stat file_stat;
  if (!_fs.readStat(file_stat, _path.c_str()) || file_stat.st_size < 0)
    return;

  FILE* file = _fs.openFile(_path.c_str(), "rb");
  if (!file)
    return;

  const size_t size = static_cast<size_t>(file_stat.st_size);
  if (size == 0)
    _ready = true;
  else
  {
    char* buffer = psramInit() ? static_cast<char*>(ps_malloc(size)) : static_cast<char*>(malloc(size));
    if (buffer)
    {
      if (_fs.readFromFileExact(file, buffer, size) && !memchr(buffer, '\0', size))
      {
        bool has_crlf = false;
        bool has_lf = false;
        bool valid = true;
        for (size_t i = 0; i < size; ++i)
        {
          if (buffer[i] == '\r')
          {
            if (i + 1 >= size || buffer[i + 1] != '\n')
            {
              valid = false;
              break;
            }
            has_crlf = true;
            ++i;
          }
          else if (buffer[i] == '\n')
            has_lf = true;
        }
        if (valid && !(has_crlf && has_lf))
        {
          _crlf = has_crlf;
          _ready = _editor->paste(buffer, size);
        }
      }
      free(buffer);
    }
  }
  _fs.closeFile(file);
  if (_ready)
  {
    _editor->clearUndoHistory();
    _editor->setCursorToStart();
  }
}

EditorContext::~EditorContext() {}

bool EditorContext::isReady() const
{
  return _ready;
}

bool EditorContext::loop()
{
  return true;
}

void EditorContext::update()
{
  const ITouchscreen::Swipe swipe = _input.getSwipe();
  const uint16_t x = _input.getTouchX();
  const uint16_t y = _input.getTouchY();

  if (swipe != ITouchscreen::SWIPE_NONE)
  {
    if (!_menu && y >= TOOLBAR_HEIGHT && y < TOOLBAR_HEIGHT + _editor->getHeight())
    {
      // Драйвер називає свайп за напрямком зміщення вмісту, а не пальця.
      if (swipe == ITouchscreen::SWIPE_R)
        _editor->moveCursorLeft();
      else if (swipe == ITouchscreen::SWIPE_L)
        _editor->moveCursorRight();
      else if (swipe == ITouchscreen::SWIPE_D)
        _editor->moveCursorUp();
      else if (swipe == ITouchscreen::SWIPE_U)
        _editor->moveCursorDown();
    }
    return;
  }

  if (!_input.isReleased())
    return;

  if (_menu)
  {
    IWidget* item = _menu->findTouchableAt(x, y);
    if (!item)
      return;

    if (item->getID() == 1)
    {
      if (save())
        releaseContext();
    }
    else if (item->getID() == 2)
      releaseContext();
    else if (item->getID() == 3)
      hideMenu();
    return;
  }

  if (y < TOOLBAR_HEIGHT)
  {
    IWidget* button = getLayout()->findTouchableAt(x, y);
    if (!button)
      return;

    if (button->getID() == ID_TOGGLE_KEYBOARD)
    {
      if (_keyboard)
      {
        getLayout()->delWidgetByID(ID_KEYBOARD);
        _keyboard = nullptr;
        _editor->setHeight(UI_HEIGHT - TOOLBAR_HEIGHT);
        getLayout()->drawForced();
      }
      else
        showKeyboard();
    }
    else if (button->getID() == ID_UNDO)
    {
      if (_editor->undo())
        _dirty = true;
      else if (_editor->canUndo())
        showToast(STR_FAIL);
    }
    else if (button->getID() == ID_SAVE)
      save();
    else if (button->getID() == ID_EXIT)
    {
      if (_dirty)
        showExitMenu();
      else
        releaseContext();
    }
  }
  else if (_keyboard && y >= UI_HEIGHT - KEYBOARD_HEIGHT)
  {
    IWidget* key = _keyboard->findTouchableAt(x, y);
    if (!key || !key->getParent())
      return;

    const uint16_t row = key->getParent()->getID();
    _keyboard->setFocusPos(key->getID() - 1, row - 1);
    keyboardClick();
  }
  else if (y < TOOLBAR_HEIGHT + _editor->getHeight())
    _editor->setCursorByPos(x, y);
}

void EditorContext::showKeyboard()
{
  if (_keyboard)
    getLayout()->delWidgetByID(ID_KEYBOARD);
  _keyboard = WidgetCreator::getEditorKeyboard(ID_KEYBOARD, _ukrainian, _uppercase, _symbols);
  getLayout()->addWidget(_keyboard);
  _editor->setHeight(UI_HEIGHT - TOOLBAR_HEIGHT - KEYBOARD_HEIGHT);
  getLayout()->drawForced();
}

void EditorContext::keyboardClick()
{
  const uint16_t row = _keyboard->getFocusYPos();
  const uint16_t id = _keyboard->getCurrBtnID();
  if (row == 4)
  {
    if (id == 1)
      _ukrainian = !_ukrainian;
    else if (id == 2)
      _uppercase = !_uppercase;
    else if (id == 3)
      _symbols = !_symbols;
    else if (id == 6)
      _dirty |= _editor->rmChar();
    else
    {
      const char ch = id == 4 ? ' ' : (id == 5 ? '\n' : '\t');
      if (_editor->addChar(ch))
        _dirty = true;
      else
        showToast(STR_FAIL);
    }
    if (id <= 3)
      showKeyboard();
    return;
  }

  const String text = _keyboard->getCurrBtnTxt();
  if (_editor->addChar(text.c_str()))
    _dirty = true;
  else
    showToast(STR_FAIL);
}

void EditorContext::showExitMenu()
{
  _editor_container->disable();
  _menu = new FixedMenu(ID_MENU);
  _menu->setTouchSupport(true);
  _menu->setTouchable(true);
  _menu->setBackColor(COLOR_MAIN_BACK);
  _menu->setBorder(true);
  _menu->setBorderColor(COLOR_ORANGE);
  _menu->setItemHeight(36);
  _menu->setWidth(UI_WIDTH - 20);
  _menu->setHeight(3 * _menu->getItemHeight() + 4);
  _menu->setPos(10, (UI_HEIGHT - _menu->getHeight()) / 2);
  const char* labels[] = {"Зберегти", "Не зберігати", "Скасувати"};
  for (uint16_t i = 0; i < 3; ++i)
  {
    MenuItem* item = WidgetCreator::getMenuItem(i + 1);
    item->setLabel(WidgetCreator::getItemLabel(labels[i]));
    _menu->addItem(item);
  }
  getLayout()->addWidget(_menu);
}

void EditorContext::hideMenu()
{
  getLayout()->delWidgetByID(ID_MENU);
  _menu = nullptr;
  _editor_container->enable();
  getLayout()->drawForced();
}

bool EditorContext::save()
{
  String temp_path;
  String backup_path;
  bool available = false;
  for (uint16_t i = 0; i < 100; ++i)
  {
    temp_path = _path + ".pixeler-" + String(i) + ".tmp";
    backup_path = _path + ".pixeler-" + String(i) + ".bak";
    if (!_fs.existsSilently(temp_path.c_str()) && !_fs.existsSilently(backup_path.c_str()))
    {
      available = true;
      break;
    }
  }
  if (!available)
  {
    showToast(STR_FAIL);
    return false;
  }

  FILE* file = _fs.openFile(temp_path.c_str(), "wb");
  if (!file)
  {
    showToast(STR_FAIL);
    return false;
  }
  const size_t len = _editor->getByteLen();
  const char* text = _editor->getText();
  bool success = true;
  if (!_crlf)
    success = len == 0 || _fs.writeToFile(file, text, len) == len;
  else
  {
    char buffer[256];
    size_t used = 0;
    for (size_t i = 0; i < len; ++i)
    {
      if (used + 2 > sizeof(buffer))
      {
        if (_fs.writeToFile(file, buffer, used) != used)
        {
          success = false;
          break;
        }
        used = 0;
      }
      if (text[i] == '\n')
        buffer[used++] = '\r';
      buffer[used++] = text[i];
    }
    if (success && used > 0)
      success = _fs.writeToFile(file, buffer, used) == used;
  }
  _fs.closeFile(file);
  if (!success || !_fs.rename(_path.c_str(), backup_path.c_str()))
  {
    if (!_fs.rmFile(temp_path.c_str()))
      log_e("Не вдалося видалити тимчасовий файл %s", temp_path.c_str());
    showToast(STR_FAIL);
    return false;
  }
  if (!_fs.rename(temp_path.c_str(), _path.c_str()))
  {
    if (!_fs.rename(backup_path.c_str(), _path.c_str()))
    {
      String message = "Резервна копія: ";
      message += backup_path;
      showToast(message.c_str(), TOAST_LENGTH_LONG);
      return false;
    }
    showToast(STR_FAIL);
    return false;
  }
  if (!_fs.rmFile(backup_path.c_str()))
    log_e("Не вдалося видалити резервний файл %s", backup_path.c_str());
  _dirty = false;
  showToast(STR_SUCCESS);
  return true;
}
