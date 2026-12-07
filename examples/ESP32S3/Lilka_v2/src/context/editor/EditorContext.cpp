#include "EditorContext.h"

#include <cstring>

#include "../WidgetCreator.h"
#include "context/menu/MenuContext.h"
#include "manager/FileManager.h"
#include "widget/layout/EmptyLayout.h"

static constexpr uint8_t MOD_CTRL_MASK{0x01u | 0x10u};
static constexpr uint8_t MOD_SHIFT_MASK{0x02u | 0x20u};
static constexpr uint8_t MOD_ALT_MASK{0x04u | 0x40u};

static constexpr uint8_t ASCII_PRINTABLE_MIN{0x20u};
static constexpr uint8_t ASCII_DEL{0x7Fu};
static constexpr uint16_t CURSOR_BLINK_MS{450u};
static constexpr uint16_t KEYBOARD_HEIGHT{100};
static constexpr uint16_t ID_EDITOR_CONTAINER{4};
static constexpr uint8_t CHORD_BACK{1u};
static constexpr uint8_t CHORD_LEFT{2u};
static constexpr uint8_t CHORD_DOWN{4u};
static constexpr uint8_t CHORD_UP{8u};
static constexpr uint8_t CHORD_RIGHT{16u};

EditorContext::EditorContext()
{
  setCpuFrequency(FREQ_MIN);

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  _editor_container = new EmptyLayout(ID_EDITOR_CONTAINER);
  _editor_container->setWidth(UI_WIDTH);
  _editor_container->setHeight(UI_HEIGHT);
  _editor_container->setBackColor(COLOR_MAIN_BACK);
  layout->addWidget(_editor_container);

  _editor = new TextArea(ID_TEXTAREA);
  _editor_container->addWidget(_editor);
  _editor->setPos(0, 0);
  _editor->setWidth(UI_WIDTH);
  _editor->setHeight(UI_HEIGHT);
  _editor->setBackColor(COLOR_MAIN_BACK);
  _editor->setTextColor(COLOR_WHITE);
  _editor->setFont(font_6x12);
  _editor->setCursorColor(COLOR_WHITE);
  _editor->setCursorBlinkDelay(CURSOR_BLINK_MS);
  _editor->setShowLineNumbers(true);

#if defined(KEYBOARD_SUPPORT) && !defined(CONFIG_IDF_TARGET_ESP32)
  _input.onKeyPressed(keyPressedHandler, this);
  _input.setKeyboardLayout(ESP_USB_HOST_KEYBOARD_LAYOUT_EN_US);
#endif
}

EditorContext::EditorContext(const String& path) : EditorContext()
{
  _path = path;
  _ready = false;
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

bool EditorContext::isReady() const
{
  return _ready;
}

EditorContext::~EditorContext()
{
  delete _shortcuts;
#if defined(KEYBOARD_SUPPORT) && !defined(CONFIG_IDF_TARGET_ESP32)
  _input.onKeyPressed(nullptr, nullptr);
#endif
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
  const bool chord_mode = ok_held && !_menu;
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
      if (_keyboard)
        showKeyboard();
    }
  }
  else if (ok_released)
  {
    if (_shortcut_used)
    {
      _shortcut_used = false;
    }
    else if (_menu)
    {
      const uint16_t id = _menu->getCurrItemID();
      if (id == 1)
      {
        if (save())
        {
          if (_exiting)
            exitToMenu();
          else
            hideMenu();
        }
      }
      else if (id == 2)
        exitToMenu();
      else if (id == 3)
        hideMenu();
      else if (id == 4 && save())
        hideMenu();
      else if (id == 5)
        showShortcuts();
    }
    else if (_keyboard)
      keyboardClick();
    else
      showKeyboard();
  }
  else if (chord_mode)
    return;
  else if (_input.isHolded(BtnID::BTN_UP))
  {
    if (_menu)
      _menu->focusUp();
    else if (_keyboard)
      _keyboard->focusUp();
    else
      _editor->moveCursorUp();
  }
  else if (_input.isHolded(BtnID::BTN_DOWN))
  {
    if (_menu)
      _menu->focusDown();
    else if (_keyboard)
      _keyboard->focusDown();
    else
      _editor->moveCursorDown();
  }
  else if (left_held && !ok_held && (left_pressed || millis() - _left_move_time >= HOLD_LOCK_TIME_MS))
  {
    _left_move_time = millis();
    if (_keyboard)
      _keyboard->focusLeft();
    else if (!_menu)
      _editor->moveCursorLeft();
  }
  else if (_input.isHolded(BtnID::BTN_RIGHT))
  {
    if (_keyboard)
      _keyboard->focusRight();
    else if (!_menu)
      _editor->moveCursorRight();
  }
  else if (!_suppress_back && _input.isReleased(BtnID::BTN_BACK))
  {
    if (_menu)
      hideMenu();
    else if (_keyboard)
    {
      getLayout()->delWidgetByID(ID_KEYBOARD);
      _keyboard = nullptr;
      _editor->setHeight(UI_HEIGHT);
      getLayout()->drawForced();
    }
    else if (_dirty && !_path.isEmpty())
      showMenu(true);
    else
      exitToMenu();
  }

#ifdef TOUCHSCREEN_SUPPORT
  if (_input.isReleased())
    _editor->setCursorByPos(_input.getTouchX(), _input.getTouchY());
#endif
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
  _keyboard = WidgetCreator::getEditorKeyboard(ID_KEYBOARD, _keyboard_ua, _uppercase, _symbols);
  _keyboard->setFocusPos(x, y);
  getLayout()->addWidget(_keyboard);
  _editor->setHeight(UI_HEIGHT - KEYBOARD_HEIGHT);
  getLayout()->drawForced();
}

void EditorContext::keyboardClick()
{
  const uint16_t row = _keyboard->getFocusYPos();
  const uint16_t id = _keyboard->getCurrBtnID();
  if (row == 4)
  {
    if (id == 1)
      _keyboard_ua = !_keyboard_ua;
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

void EditorContext::showMenu(bool exiting)
{
  _exiting = exiting;
  _editor_container->disable();
  _menu = WidgetCreator::getContextMenu(ID_MENU);
  _menu->setWidth(UI_WIDTH - 20);
  _menu->setHeight(5 * _menu->getItemHeight() + 4);
  _menu->setPos(10, (UI_HEIGHT - _menu->getHeight()) / 2);
  const char* labels[] = {"Зберегти без виходу", "Зберегти", "Не зберігати", "Комбінації клавіш", "Скасувати"};
  const uint16_t ids[] = {4, 1, 2, 5, 3};
  for (uint16_t i = 0; i < 5; ++i)
  {
    MenuItem* item = WidgetCreator::getMenuItem(ids[i]);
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

void EditorContext::handleCursorMove(const CursorAction action, const bool select)
{
  if (select)
    _editor->setSelectionMode(true);
  else
    _editor->clearSelection();

  switch (action)
  {
    case CUR_LEFT:
      _editor->moveCursorLeft();
      break;
    case CUR_RIGHT:
      _editor->moveCursorRight();
      break;
    case CUR_UP:
      _editor->moveCursorUp();
      break;
    case CUR_DOWN:
      _editor->moveCursorDown();
      break;
    case CUR_START:
      _editor->setCursorToStart();
      break;
    case CUR_END:
      _editor->setCursorToEnd();
      break;
  }
}

void EditorContext::toggleKeyboardLayout()
{
#if defined(KEYBOARD_SUPPORT) && !defined(CONFIG_IDF_TARGET_ESP32)
  _is_ua_layout = !_is_ua_layout;
  _input.setKeyboardLayout(_is_ua_layout ? ESP_USB_HOST_KEYBOARD_LAYOUT_UK_UA : ESP_USB_HOST_KEYBOARD_LAYOUT_EN_US);
#endif
}

void EditorContext::selectAll()
{
  _editor->clearSelection();
  _editor->setCursorToStart();
  _editor->setSelectionMode(true);
  _editor->setCursorToEnd();
}

void EditorContext::exitToMenu()
{
#if defined(KEYBOARD_SUPPORT) && !defined(CONFIG_IDF_TARGET_ESP32)
  _input.onKeyPressed(nullptr, nullptr);
  _input.onKeyReleased(nullptr, nullptr);
#endif
  if (_path.isEmpty())
    openContext(new MenuContext());
  else
    releaseContext();
}

#if defined(KEYBOARD_SUPPORT) && !defined(CONFIG_IDF_TARGET_ESP32)
void EditorContext::keyPressedHandler(const EspUsbHostKeyboardEvent& event, void* arg)
{
  EditorContext* self = static_cast<EditorContext*>(arg);

  const bool ctrl = (event.modifiers & MOD_CTRL_MASK) != 0u;
  const bool shift = (event.modifiers & MOD_SHIFT_MASK) != 0u;
  const bool alt = (event.modifiers & MOD_ALT_MASK) != 0u;

  if (ctrl)
  {
    switch (event.keycode)
    {
      case HID_KEY_SPACE:
        self->post([self]()
                   { self->toggleKeyboardLayout(); });
        return;

      case HID_KEY_C:
        self->post([self]()
                   { self->_editor->copySelected(); });
        return;

      case HID_KEY_V:
        self->post([self]()
                   { if (self->_editor->paste()) self->_dirty = true; });
        return;

      case HID_KEY_D:
        self->post([self]()
                   {
          if (self->_editor->hasSelection())
            self->_dirty |= self->_editor->duplicateSelected();
          else
            self->_dirty |= self->_editor->duplicateLine(); });
        return;

      case HID_KEY_Z:
        self->post([self]()
                   { if (self->_editor->undo()) self->_dirty = true; });
        return;

      case HID_KEY_A:
        self->post([self]()
                   { self->selectAll(); });
        return;

      case HID_KEY_L:
        self->post([self]()
                   { self->_editor->setShowLineNumbers(!self->_editor->hasLineNumbers()); });
        return;

      case HID_KEY_X:
        self->post([self]()
                   {
          if (self->_editor->hasSelection())
            self->_dirty |= self->_editor->cutSelected();
          else
            self->_dirty |= self->_editor->cutLine(); });
        return;

      default:
        return;
    }
  }

  switch (event.keycode)
  {
    case Input::KEY_LEFT_ARROW:
      self->post([self, shift]()
                 { self->handleCursorMove(CUR_LEFT, shift); });
      return;

    case Input::KEY_RIGHT_ARROW:
      self->post([self, shift]()
                 { self->handleCursorMove(CUR_RIGHT, shift); });
      return;

    case Input::KEY_UP_ARROW:
      self->post([self, shift]()
                 { self->handleCursorMove(CUR_UP, shift); });
      return;

    case Input::KEY_DOWN_ARROW:
      self->post([self, shift]()
                 { self->handleCursorMove(CUR_DOWN, shift); });
      return;

    case HID_KEY_HOME:
      self->post([self, shift]()
                 { self->handleCursorMove(CUR_START, shift); });
      return;

    case HID_KEY_END:
      self->post([self, shift]()
                 { self->handleCursorMove(CUR_END, shift); });
      return;

    case Input::KEY_BACKSPACE:
      self->post([self]()
                 { if (self->_editor->rmChar()) self->_dirty = true; });
      return;

    case HID_KEY_DELETE:
      self->post([self]()
                 { if (self->_editor->delChar()) self->_dirty = true; });
      return;

    case Input::KEY_ENTER:
    case Input::KEY_ENTER_KP:
      self->post([self]()
                 { if (self->_editor->addChar('\n')) self->_dirty = true; });
      return;

    case Input::KEY_TAB:
      self->post([self]()
                 { if (self->_editor->addChar('\t')) self->_dirty = true; });
      return;

    case Input::KEY_ESCAPE:
      self->post([self]()
                 {
        if (self->_shortcuts)
          self->hideShortcuts();
        else if (self->_menu)
          self->hideMenu();
        else if (self->_keyboard)
        {
          self->getLayout()->delWidgetByID(ID_KEYBOARD);
          self->_keyboard = nullptr;
          self->_editor->setHeight(UI_HEIGHT);
          self->getLayout()->drawForced();
        }
        else if (self->_editor->hasSelection())
          self->_editor->clearSelection();
        else if (self->_dirty && !self->_path.isEmpty())
          self->showMenu(true);
        else
          self->exitToMenu(); });
      return;

    default:
      break;
  }

  if (alt)
    return;

  if (event.utf8[0] != '\0')
  {
    const uint8_t first = static_cast<uint8_t>(event.utf8[0]);
    if (first >= ASCII_PRINTABLE_MIN && first != ASCII_DEL)
    {
      Utf8Char ch{};
      memcpy(ch.bytes, event.utf8, sizeof(event.utf8));
      ch.bytes[sizeof(event.utf8)] = '\0';
      self->post([self, ch]()
                   { if (self->_editor->addChar(ch.bytes)) self->_dirty = true; });
    }
    return;
  }

  if (event.ascii >= ASCII_PRINTABLE_MIN && event.ascii < ASCII_DEL)
  {
    const char ascii_ch = static_cast<char>(event.ascii);
    self->post([self, ascii_ch]()
               { if (self->_editor->addChar(ascii_ch)) self->_dirty = true; });
  }
}

#endif
