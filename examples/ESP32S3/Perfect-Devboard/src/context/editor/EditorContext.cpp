#include "EditorContext.h"

#include <cstring>

#include "../WidgetCreator.h"
#include "manager/FileManager.h"

static constexpr uint16_t ID_EDITOR{1};
static constexpr uint16_t ID_KEYBOARD{2};
static constexpr uint16_t ID_MENU{3};
static constexpr uint16_t ID_EDITOR_CONTAINER{4};
static constexpr uint16_t ID_SAVE{1};
static constexpr uint16_t ID_DISCARD{2};
static constexpr uint16_t ID_CANCEL{3};
static constexpr uint16_t ID_SAVE_KEEP{4};
static constexpr uint16_t ID_SHORTCUTS{5};
static constexpr uint16_t KEYBOARD_HEIGHT{100};
static constexpr uint8_t CHORD_BACK{1u};
static constexpr uint8_t CHORD_LEFT{2u};
static constexpr uint8_t CHORD_DOWN{4u};
static constexpr uint8_t CHORD_UP{8u};
static constexpr uint8_t CHORD_RIGHT{16u};

EditorContext::EditorContext(const String& path) : _path{path}
{
  setCpuFrequency(FREQ_MAX);
  IWidgetContainer* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  _editor_container = new EmptyLayout(ID_EDITOR_CONTAINER);
  _editor_container->setWidth(UI_WIDTH);
  _editor_container->setHeight(UI_HEIGHT);
  _editor_container->setBackColor(COLOR_MAIN_BACK);
  layout->addWidget(_editor_container);

  _editor = new TextArea(ID_EDITOR);
  _editor->setWidth(UI_WIDTH);
  _editor->setHeight(UI_HEIGHT);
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
  {
    _fs.closeFile(file);
    _ready = true;
    return;
  }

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

  _fs.closeFile(file);
  if (_ready)
  {
    _editor->clearUndoHistory();
    _editor->setCursorToStart();
  }
}

EditorContext::~EditorContext()
{
  delete _shortcuts;
}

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
  if (_shortcuts)
  {
    if (_input.isReleased(BtnID::BTN_BACK))
      hideShortcuts();

    return;
  }

  // Зчитуємо комбінації без блокування кнопок драйвером.
  _input.setHoldLockTime(0);
  const bool left_held = _input.isHolded(BtnID::BTN_LEFT);
  const bool ok_held = _input.isHolded(BtnID::BTN_OK);
  const bool chord_mode = ok_held && _mode != MODE_MENU;
  uint8_t held_buttons = 0;
  bool back_held = false;
  if (chord_mode || _suppress_back || (!ok_held && _ok_active && (_chord_buttons & CHORD_BACK)))
    back_held = _input.isHolded(BtnID::BTN_BACK);
  if (chord_mode)
  {
    if (back_held)
      held_buttons |= CHORD_BACK;
    if (left_held)
      held_buttons |= CHORD_LEFT;
    if (_input.isHolded(BtnID::BTN_DOWN))
      held_buttons |= CHORD_DOWN;
    if (_input.isHolded(BtnID::BTN_UP))
      held_buttons |= CHORD_UP;
    if (_input.isHolded(BtnID::BTN_RIGHT))
      held_buttons |= CHORD_RIGHT;
  }
  _input.setHoldLockTime(HOLD_LOCK_TIME_MS);
  const bool left_pressed = left_held && !_left_active;
  const bool ok_released = !ok_held && _ok_active;
  const uint8_t released_buttons = chord_mode ? (_chord_buttons & ~held_buttons) : 0;
  if (chord_mode && held_buttons)
    _shortcut_used = true;
  if (ok_released && (_chord_buttons & CHORD_BACK))
    _suppress_back = back_held;
  if (_suppress_back && !back_held)
    _suppress_back = false;
  _chord_buttons = chord_mode ? held_buttons : 0;
  _left_active = left_held;
  _ok_active = ok_held;

  if (released_buttons)
  {
    if (released_buttons & CHORD_BACK)
    {
      const bool can_undo = _editor->canUndo();
      if (_editor->undo())
        _dirty = true;
      else if (can_undo)
        showToast(STR_FAIL);
    }
    else if (released_buttons & CHORD_LEFT)
      _dirty |= _editor->delChar();
    else if (released_buttons & (CHORD_DOWN | CHORD_RIGHT))
    {
      const char ch = (released_buttons & CHORD_DOWN) ? '\n' : ' ';
      if (_editor->addChar(ch))
        _dirty = true;
      else
        showToast(STR_FAIL);
    }
    else if (released_buttons & CHORD_UP)
    {
      _uppercase = !_uppercase;
      if (_mode == MODE_KEYBOARD)
        showKeyboard();
    }
  }
  else if (ok_released)
  {
    if (_shortcut_used)
    {
      _shortcut_used = false;
    }
    else if (_mode == MODE_CURSOR)
      showKeyboard();
    else if (_mode == MODE_KEYBOARD)
      keyboardClick();
    else
    {
      const uint16_t id = _menu->getCurrItemID();
      if (id == ID_SAVE)
      {
        if (save())
        {
          if (_exiting)
            releaseContext();
          else
            hideMenu();
        }
      }
      else if (id == ID_DISCARD)
        releaseContext();
      else if (id == ID_CANCEL)
        hideMenu();
      else if (id == ID_SAVE_KEEP && save())
        hideMenu();
      else if (id == ID_SHORTCUTS)
        showShortcuts();
    }
  }
  else if (chord_mode)
    return;
  else if (_input.isHolded(BtnID::BTN_UP))
  {
    if (_mode == MODE_CURSOR)
      _editor->moveCursorUp();
    else if (_mode == MODE_KEYBOARD)
      _keyboard->focusUp();
    else
      _menu->focusUp();
  }
  else if (_input.isHolded(BtnID::BTN_DOWN))
  {
    if (_mode == MODE_CURSOR)
      _editor->moveCursorDown();
    else if (_mode == MODE_KEYBOARD)
      _keyboard->focusDown();
    else
      _menu->focusDown();
  }
  else if (left_held && !ok_held && (left_pressed || millis() - _left_move_time >= HOLD_LOCK_TIME_MS))
  {
    _left_move_time = millis();
    if (_mode == MODE_CURSOR)
      _editor->moveCursorLeft();
    else if (_mode == MODE_KEYBOARD)
      _keyboard->focusLeft();
  }
  else if (_input.isHolded(BtnID::BTN_RIGHT))
  {
    if (_mode == MODE_CURSOR)
      _editor->moveCursorRight();
    else if (_mode == MODE_KEYBOARD)
      _keyboard->focusRight();
  }
  else if (!_suppress_back && _input.isReleased(BtnID::BTN_BACK))
  {
    if (_mode == MODE_KEYBOARD)
    {
      getLayout()->delWidgetByID(ID_KEYBOARD);
      _keyboard = nullptr;
      _editor->setHeight(UI_HEIGHT);
      _mode = MODE_CURSOR;
      getLayout()->drawForced();
    }
    else if (_mode == MODE_MENU)
      hideMenu();
    else if (_dirty)
      showMenu(true);
    else
      releaseContext();
  }
}

void EditorContext::showKeyboard()
{
  uint16_t x = 0;
  uint16_t y = 0;
  if (_keyboard)
  {
    x = _keyboard->getFocusXPos();
    y = _keyboard->getFocusYPos();
    getLayout()->delWidgetByID(ID_KEYBOARD);
  }

  _keyboard = WidgetCreator::getEditorKeyboard(ID_KEYBOARD, _ukrainian, _uppercase, _symbols);
  _keyboard->setFocusPos(x, y);
  getLayout()->addWidget(_keyboard);
  _editor->setHeight(UI_HEIGHT - KEYBOARD_HEIGHT);
  _mode = MODE_KEYBOARD;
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
    else if (id == 4)
    {
      if (_editor->addChar(' '))
        _dirty = true;
      else
        showToast(STR_FAIL);
    }
    else if (id == 5)
    {
      if (_editor->addChar('\n'))
        _dirty = true;
      else
        showToast(STR_FAIL);
    }
    else if (id == 6 && _editor->rmChar())
      _dirty = true;
    else if (id == 7)
    {
      if (_editor->addChar('\t'))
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

void EditorContext::showMenu(bool exiting)
{
  _exiting = exiting;
  _editor_container->disable();
  _menu = WidgetCreator::getContextMenu(ID_MENU);
  _menu->setWidth(UI_WIDTH - 20);
  _menu->setHeight(5 * _menu->getItemHeight() + 4);
  _menu->setPos(10, (UI_HEIGHT - _menu->getHeight()) / 2);
  const char* labels[] = {"Зберегти без виходу", "Зберегти", "Не зберігати", "Комбінації клавіш", "Скасувати"};
  const uint16_t ids[] = {ID_SAVE_KEEP, ID_SAVE, ID_DISCARD, ID_SHORTCUTS, ID_CANCEL};
  for (uint16_t i = 0; i < 5; ++i)
  {
    MenuItem* item = WidgetCreator::getMenuItem(ids[i]);
    item->setLabel(WidgetCreator::getItemLabel(labels[i]));
    _menu->addItem(item);
  }
  getLayout()->addWidget(_menu);
  _mode = MODE_MENU;
}

void EditorContext::hideMenu()
{
  getLayout()->delWidgetByID(ID_MENU);
  _menu = nullptr;
  _editor_container->enable();
  _mode = MODE_CURSOR;
  getLayout()->drawForced();
}

void EditorContext::showShortcuts()
{
  _menu->disable();
  _shortcuts = new Notification(1);
  _shortcuts->setWidth(UI_WIDTH - 20);
  _shortcuts->setHeight(150);
  _shortcuts->setPos(10, (UI_HEIGHT - _shortcuts->getHeight()) / 2);
  _shortcuts->setBackColor(COLOR_DARKCYAN);
  _shortcuts->getTitleLbl()->setBackColor(COLOR_DARKCYAN);
  _shortcuts->getMsgLbl()->setBackColor(COLOR_DARKCYAN);
  _shortcuts->getLeftLbl()->setBackColor(COLOR_DARKCYAN);
  _shortcuts->getRightLbl()->setBackColor(COLOR_DARKCYAN);
  _shortcuts->getMsgLbl()->setFont(font_6x12);
  _shortcuts->getMsgLbl()->setAlign(IWidget::ALIGN_START);
  _shortcuts->getMsgLbl()->setGravity(IWidget::GRAVITY_TOP);
  _shortcuts->setTitleText("Комбінації клавіш");
  _shortcuts->setMsgText("Утримуйте OK та відпустіть:\nBACK - скасувати дію\nLEFT - видалити справа\nDOWN - новий рядок\nUP - регістр\nRIGHT - пробіл");
  _shortcuts->setRightText("BACK");
  showNotification(_shortcuts);
}

void EditorContext::hideShortcuts()
{
  _menu->enable();
  hideNotification();
  delete _shortcuts;
  _shortcuts = nullptr;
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
  if (!success)
  {
    if (!_fs.rmFile(temp_path.c_str()))
      log_e("Не вдалося видалити тимчасовий файл %s", temp_path.c_str());
    showToast(STR_FAIL);
    return false;
  }

  if (!_fs.rename(_path.c_str(), backup_path.c_str()))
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
      log_e("Не вдалося відновити файл з %s", backup_path.c_str());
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
