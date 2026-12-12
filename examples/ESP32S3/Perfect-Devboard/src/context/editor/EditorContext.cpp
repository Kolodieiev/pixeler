#include "EditorContext.h"

#include <cstdio>
#include <cstring>
#include <cstdlib>

#include "../WidgetCreator.h"
#include "manager/FileManager.h"
#include "manager/SettingsManager.h"

static constexpr uint16_t ID_EDITOR{1};
static constexpr uint16_t ID_KEYBOARD{2};
static constexpr uint16_t ID_MENU{3};
static constexpr uint16_t ID_EDITOR_CONTAINER{4};
static constexpr uint16_t ID_SAVE{1};
static constexpr uint16_t ID_DISCARD{2};
static constexpr uint16_t ID_SAVE_KEEP{4};
static constexpr uint16_t ID_SHORTCUTS{5};
static constexpr uint16_t ID_COLORS{6};
static constexpr uint16_t ID_COLOR_BACK{100};
static constexpr uint16_t KEYBOARD_HEIGHT{100};
static constexpr uint8_t CHORD_BACK{1u};
static constexpr uint8_t CHORD_LEFT{2u};
static constexpr uint8_t CHORD_DOWN{4u};
static constexpr uint8_t CHORD_UP{8u};
static constexpr uint8_t CHORD_RIGHT{16u};
static constexpr char EDITOR_SETTINGS_DIR[]{"editor"};
static constexpr const char* COLOR_KEYS[]{"text", "line_number", "line_background",
    "lua_keyword", "lua_function", "lua_string", "lua_comment"};
static constexpr const char* COLOR_LABELS[]{"Основний текст", "Номери рядків", "Фон номерів рядків",
    "Ключові слова", "Функції", "Рядки", "Коментарі"};

struct PaletteColor
{
  const char* name;
  uint16_t color;
};

static constexpr PaletteColor COLOR_PALETTE[]{
    {"Чорний", EDITOR_PALETTE_BLACK}, {"Білий", EDITOR_PALETTE_WHITE},
    {"Сірий", EDITOR_PALETTE_GREY}, {"Червоний", EDITOR_PALETTE_RED},
    {"Рожевий", EDITOR_PALETTE_PINK}, {"Помаранчевий", EDITOR_PALETTE_ORANGE},
    {"Жовтий", EDITOR_PALETTE_YELLOW}, {"Зелений", EDITOR_PALETTE_GREEN},
    {"Світло-зелений", EDITOR_PALETTE_LIGHT_GREEN}, {"Бірюзовий", EDITOR_PALETTE_CYAN},
    {"Блакитний", EDITOR_PALETTE_LIGHT_BLUE}, {"Синій", EDITOR_PALETTE_BLUE},
    {"Фіолетовий", EDITOR_PALETTE_PURPLE}, {"Золотистий", EDITOR_PALETTE_GOLD},
    {"Блакитно-синій", EDITOR_PALETTE_AZURE}, {"Темно-сірий", EDITOR_PALETTE_DARK_GREY}};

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
  _editor->setTextColor(THEME_TEXT);
  _editor->setCursorColor(THEME_TEXT);
  _editor->setLineNumTextColor(THEME_EDITOR_LINE_TEXT);
  _editor->setLineNumBackColor(THEME_EDITOR_LINE_BACK);
  _editor->setLineNumBorderColor(THEME_EDITOR_LINE_BORDER);
  _editor->setLuaKeywordColor(THEME_EDITOR_KEYWORD);
  _editor->setLuaFunctionColor(THEME_EDITOR_FUNCTION);
  _editor->setLuaStringColor(THEME_EDITOR_STRING);
  _editor->setLuaCommentColor(THEME_EDITOR_COMMENT);
  _editor->setHintColor(THEME_EDITOR_HINT);
  _editor->setSelectionBackColor(THEME_EDITOR_SELECTION_BACK);
  _editor->setSelectionTextColor(THEME_EDITOR_SELECTION_TEXT);
  _editor->setShowLineNumbers(true);
  _editor->setLuaSyntaxHighlighting(_path.endsWith(".lua"));
  loadSyntaxColors();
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
      _dirty |= _editor->rmChar();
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
      if (_menu_page == MENU_COLORS)
      {
        if (id == ID_COLOR_BACK)
          showMenu(_exiting);
        else
          showColorPalette(static_cast<uint8_t>(id - 1u));
      }
      else if (_menu_page == MENU_PALETTE)
      {
        if (id == ID_COLOR_BACK)
        {
          showColorMenu();
        }
        else
        {
          const uint16_t color = COLOR_PALETTE[id - 1u].color;
          char value[5];
          snprintf(value, sizeof(value), "%04X", static_cast<unsigned>(color));
          if (SettingsManager::set(COLOR_KEYS[_color_index], value, EDITOR_SETTINGS_DIR))
          {
            applySyntaxColor(_color_index, color);
            showColorMenu();
          }
          else
          {
            showToast(STR_FAIL);
          }
        }
      }
      else if (id == ID_SAVE)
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
      else if (id == ID_SAVE_KEEP && save())
        hideMenu();
      else if (id == ID_SHORTCUTS)
        showShortcuts();
      else if (id == ID_COLORS)
        showColorMenu();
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
    {
      if (_menu_page == MENU_PALETTE)
        showColorMenu();
      else if (_menu_page == MENU_COLORS)
        showMenu(_exiting);
      else
        hideMenu();
    }
    else
      showMenu(true);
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
  if (_menu)
    getLayout()->delWidgetByID(ID_MENU);

  _editor_container->disable();
  _menu = WidgetCreator::getContextMenu(ID_MENU);
  _menu->setWidth(UI_WIDTH - 20);
  _menu->setHeight(5 * _menu->getItemHeight() + 4);
  _menu->setPos(10, (UI_HEIGHT - _menu->getHeight()) / 2);
  const char* labels[] = {"Зберегти без виходу", "Зберегти і вийти", _dirty ? "Вийти без збереження" : "Вийти з редактора", "Кольори редактора", "Комбінації клавіш"};
  const uint16_t ids[] = {ID_SAVE_KEEP, ID_SAVE, ID_DISCARD, ID_COLORS, ID_SHORTCUTS};
  for (uint16_t i = 0; i < 5; ++i)
  {
    MenuItem* item = WidgetCreator::getMenuItem(ids[i]);
    item->setLabel(WidgetCreator::getItemLabel(labels[i]));
    _menu->addItem(item);
  }
  getLayout()->addWidget(_menu);
  _menu_page = MENU_MAIN;
  _mode = MODE_MENU;
  getLayout()->drawForced();
}

void EditorContext::hideMenu()
{
  getLayout()->delWidgetByID(ID_MENU);
  _menu = nullptr;
  _editor_container->enable();
  _mode = MODE_CURSOR;
  getLayout()->drawForced();
}

void EditorContext::loadSyntaxColors()
{
  for (uint8_t i = 0; i < sizeof(COLOR_KEYS) / sizeof(COLOR_KEYS[0]); ++i)
  {
    const String value = SettingsManager::get(COLOR_KEYS[i], EDITOR_SETTINGS_DIR);
    if (value.length() != 4)
      continue;

    char* end = nullptr;
    const unsigned long color = strtoul(value.c_str(), &end, 16);
    if (end == value.c_str() + 4 && color <= 0xFFFFu)
      applySyntaxColor(i, static_cast<uint16_t>(color));
  }
}

void EditorContext::applySyntaxColor(uint8_t index, uint16_t color)
{
  switch (index)
  {
    case 0: _editor->setTextColor(color); break;
    case 1: _editor->setLineNumTextColor(color); break;
    case 2: _editor->setLineNumBackColor(color); break;
    case 3: _editor->setLuaKeywordColor(color); break;
    case 4: _editor->setLuaFunctionColor(color); break;
    case 5: _editor->setLuaStringColor(color); break;
    case 6: _editor->setLuaCommentColor(color); break;
  }
}

void EditorContext::showColorMenu()
{
  getLayout()->delWidgetByID(ID_MENU);
  _menu = WidgetCreator::getContextMenu(ID_MENU);
  _menu->setWidth(UI_WIDTH - 20);
  _menu->setHeight(5 * _menu->getItemHeight() + 4);
  _menu->setPos(10, (UI_HEIGHT - _menu->getHeight()) / 2);

  const uint16_t colors[]{_editor->getTextColor(), _editor->getLineNumTextColor(), _editor->getLineNumBackColor(),
      _editor->getLuaKeywordColor(), _editor->getLuaFunctionColor(),
      _editor->getLuaStringColor(), _editor->getLuaCommentColor()};
  for (uint8_t i = 0; i < sizeof(colors) / sizeof(colors[0]); ++i)
  {
    MenuItem* item = WidgetCreator::getMenuItem(i + 1u);
    if (colors[i] == COLOR_BLACK)
    {
      item->setBackColor(THEME_PALETTE_CONTRAST);
      item->setFocusBackColor(THEME_PALETTE_CONTRAST);
    }

    Label* label = WidgetCreator::getItemLabel(COLOR_LABELS[i]);
    label->setTextColor(colors[i]);
    item->setLabel(label);
    _menu->addItem(item);
  }

  MenuItem* back = WidgetCreator::getMenuItem(ID_COLOR_BACK);
  back->setLabel(WidgetCreator::getItemLabel("Назад"));
  _menu->addItem(back);
  getLayout()->addWidget(_menu);
  _menu_page = MENU_COLORS;
  _menu->setCurrFocusPos(_color_index);
  getLayout()->drawForced();
}

void EditorContext::showColorPalette(uint8_t index)
{
  _color_index = index;
  getLayout()->delWidgetByID(ID_MENU);
  _menu = WidgetCreator::getContextMenu(ID_MENU);
  _menu->setWidth(UI_WIDTH - 20);
  _menu->setHeight(5 * _menu->getItemHeight() + 4);
  _menu->setPos(10, (UI_HEIGHT - _menu->getHeight()) / 2);

  for (uint8_t i = 0; i < sizeof(COLOR_PALETTE) / sizeof(COLOR_PALETTE[0]); ++i)
  {
    MenuItem* item = WidgetCreator::getMenuItem(i + 1u);
    if (COLOR_PALETTE[i].color == COLOR_BLACK)
    {
      item->setBackColor(THEME_PALETTE_CONTRAST);
      item->setFocusBackColor(THEME_PALETTE_CONTRAST);
    }

    Label* label = WidgetCreator::getItemLabel(COLOR_PALETTE[i].name);
    label->setTextColor(COLOR_PALETTE[i].color);
    item->setLabel(label);
    _menu->addItem(item);
  }

  MenuItem* back = WidgetCreator::getMenuItem(ID_COLOR_BACK);
  back->setLabel(WidgetCreator::getItemLabel("Назад"));
  _menu->addItem(back);
  getLayout()->addWidget(_menu);
  _menu_page = MENU_PALETTE;
  getLayout()->drawForced();
}

void EditorContext::showShortcuts()
{
  _menu->disable();
  _shortcuts = new Notification(1);
  _shortcuts->setWidth(UI_WIDTH - 20);
  _shortcuts->setHeight(150);
  _shortcuts->setPos(10, (UI_HEIGHT - _shortcuts->getHeight()) / 2);
  _shortcuts->setBackColor(THEME_NOTICE_BACK);
  _shortcuts->setBorderColor(THEME_CONTEXT_BORDER);
  _shortcuts->getTitleLbl()->setBackColor(THEME_NOTICE_BACK);
  _shortcuts->getMsgLbl()->setBackColor(THEME_NOTICE_BACK);
  _shortcuts->getLeftLbl()->setBackColor(THEME_NOTICE_BACK);
  _shortcuts->getRightLbl()->setBackColor(THEME_NOTICE_BACK);
  _shortcuts->getTitleLbl()->setTextColor(THEME_TEXT);
  _shortcuts->getMsgLbl()->setTextColor(THEME_TEXT);
  _shortcuts->getLeftLbl()->setTextColor(THEME_TEXT);
  _shortcuts->getRightLbl()->setTextColor(THEME_TEXT);
  _shortcuts->getMsgLbl()->setFont(font_6x12);
  _shortcuts->getMsgLbl()->setAlign(IWidget::ALIGN_START);
  _shortcuts->getMsgLbl()->setGravity(IWidget::GRAVITY_TOP);
  _shortcuts->setTitleText("Комбінації клавіш");
  _shortcuts->setMsgText("Утримуйте OK та відпустіть:\nBACK - скасувати дію\nLEFT - видалити зліва\nDOWN - новий рядок\nUP - регістр\nRIGHT - пробіл");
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
