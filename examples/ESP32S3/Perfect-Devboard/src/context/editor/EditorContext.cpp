#include "EditorContext.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "../WidgetCreator.h"
#include "manager/FileManager.h"
#include "manager/SettingsManager.h"

static constexpr uint16_t ID_EDITOR{1};
static constexpr uint16_t ID_KEYBOARD{2};
static constexpr uint16_t ID_MENU{3};
static constexpr uint16_t ID_EDITOR_CONTAINER{4};
static constexpr uint16_t ID_SHORTCUTS_NOTICE{1};
static constexpr uint16_t DIALOG_MARGIN{10};
static constexpr uint16_t SHORTCUTS_HEIGHT{210};
static constexpr uint8_t MENU_VISIBLE_ITEMS{5};
static constexpr uint8_t MENU_VERTICAL_PADDING{4};
static constexpr uint8_t COLOR_DIGITS{4};
static constexpr uint8_t COLOR_BASE{16};
static constexpr uint16_t SAVE_PATH_ATTEMPTS{100};
static constexpr size_t WRITE_BUFFER_SIZE{256};
static constexpr uint16_t ID_SAVE{1};
static constexpr uint16_t ID_DISCARD{2};
static constexpr uint16_t ID_SAVE_KEEP{4};
static constexpr uint16_t ID_SHORTCUTS{5};
static constexpr uint16_t ID_COLORS{6};
static constexpr uint16_t ID_COLOR_BACK{100};
static constexpr char EDITOR_SETTINGS_DIR[]{"editor"};
static constexpr char SHORTCUTS_TITLE[]{"Комбінації клавіш"};
static constexpr char SHORTCUTS_MESSAGE[]{
    "OK + < / >: стерти / пробіл\n"
    "OK + v / ^: Enter / Tab\n"
    "BACK + < / >: Undo / Del\n"
    "BACK + ^ / v: початок / кінець\n"
    "R_UP: клавіатура\n"
    "R_UP + ^ / <: регістр / мова\n"
    "R_UP + > / v: символи / дубль\n"
    "R_DN: меню редактора\n"
    "R_DN + ^ / >: виділ. / копіюв.\n"
    "R_DN + < / v: виріз. / встав."};
static constexpr char BACK_BUTTON[]{"BACK"};
static constexpr char SAVE_KEEP_LABEL[]{"Зберегти без виходу"};
static constexpr char SAVE_EXIT_LABEL[]{"Зберегти і вийти"};
static constexpr char DISCARD_LABEL[]{"Вийти без збереження"};
static constexpr char EXIT_LABEL[]{"Вийти з редактора"};
static constexpr char COLORS_LABEL[]{"Кольори редактора"};
static constexpr char WRITE_MODE[]{"wb"};
static constexpr char COLOR_FORMAT[]{"%04X"};
static constexpr char TEMP_FILE_PREFIX[]{".pixeler-"};
static constexpr char TEMP_FILE_SUFFIX[]{".tmp"};
static constexpr char BACKUP_FILE_SUFFIX[]{".bak"};
static constexpr char BACKUP_MESSAGE[]{"Резервна копія: "};
static constexpr char TEMP_REMOVE_ERROR[]{"Не вдалося видалити тимчасовий файл "};
static constexpr char BACKUP_RESTORE_ERROR[]{"Не вдалося відновити файл з "};
static constexpr char BACKUP_REMOVE_ERROR[]{"Не вдалося видалити резервний файл "};
#if defined(KEYBOARD_SUPPORT) && !defined(CONFIG_IDF_TARGET_ESP32)
static constexpr uint8_t HID_MOD_CTRL_MASK{0x11};
static constexpr uint8_t HID_MOD_SHIFT_MASK{0x22};
static constexpr uint8_t HID_MOD_LEFT_ALT{0x04};
static constexpr uint8_t HID_MOD_GUI_MASK{0x88};
static constexpr char LAYOUT_EN_LABEL[]{"EN"};
static constexpr char LAYOUT_UA_LABEL[]{"UA"};
#endif

struct EditorCommand
{
  const char* label;
  uint16_t id;
};

static constexpr EditorCommand MAIN_MENU[]{
    {SAVE_KEEP_LABEL, ID_SAVE_KEEP},
    {SAVE_EXIT_LABEL, ID_SAVE},
    {DISCARD_LABEL, ID_DISCARD},
    {COLORS_LABEL, ID_COLORS},
    {SHORTCUTS_TITLE, ID_SHORTCUTS}};

struct SyntaxColor
{
  const char* key;
  const char* label;
};

static constexpr SyntaxColor SYNTAX_COLORS[]{
    {"text", "Основний текст"},
    {"line_number", "Номери рядків"},
    {"line_background", "Фон номерів рядків"},
    {"lua_keyword", "Ключові слова"},
    {"lua_function", "Функції"},
    {"lua_string", "Рядки"},
    {"lua_comment", "Коментарі"}};
static constexpr size_t SYNTAX_COLOR_COUNT = sizeof(SYNTAX_COLORS) / sizeof(SYNTAX_COLORS[0]);

struct PaletteColor
{
  const char* name;
  uint16_t color;
};

static constexpr PaletteColor COLOR_PALETTE[]{
    {"Чорний", EDITOR_PALETTE_BLACK},
    {"Білий", EDITOR_PALETTE_WHITE},
    {"Сірий", EDITOR_PALETTE_GREY},
    {"Червоний", EDITOR_PALETTE_RED},
    {"Рожевий", EDITOR_PALETTE_PINK},
    {"Помаранчевий", EDITOR_PALETTE_ORANGE},
    {"Жовтий", EDITOR_PALETTE_YELLOW},
    {"Зелений", EDITOR_PALETTE_GREEN},
    {"Світло-зелений", EDITOR_PALETTE_LIGHT_GREEN},
    {"Бірюзовий", EDITOR_PALETTE_CYAN},
    {"Блакитний", EDITOR_PALETTE_LIGHT_BLUE},
    {"Синій", EDITOR_PALETTE_BLUE},
    {"Фіолетовий", EDITOR_PALETTE_PURPLE},
    {"Золотистий", EDITOR_PALETTE_GOLD},
    {"Блакитно-синій", EDITOR_PALETTE_AZURE},
    {"Темно-сірий", EDITOR_PALETTE_DARK_GREY}};

EditorContext::EditorContext(const String& path) : _PATH{path}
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
  _editor->setLuaSyntaxHighlighting(_PATH.endsWith(STR_LUA_EXT));
  loadSyntaxColors();
  _editor_container->addWidget(_editor);

  loadFile();

#if defined(KEYBOARD_SUPPORT) && !defined(CONFIG_IDF_TARGET_ESP32)
  if (_ready)
  {
    _input.setKeyboardLayout(_kb_layout);
    _input.onKeyPressed(onUsbKeyPressed, this);
  }
#endif
}

/**
 * @brief Перевіряє, що текст має однорідні закінчення рядків LF або CRLF.
 *
 * @param text Буфер без завершального нуля.
 * @param size Кількість байтів у буфері.
 * @param[out] crlf Чи потрібно відновлювати CRLF під час запису.
 * @return true для підтримуваного тексту, false для NUL, окремого CR або змішаних закінчень.
 */
static bool detectLineEndings(const char* text, size_t size, bool& crlf)
{
  if (memchr(text, '\0', size))
    return false;

  bool has_lf = false;
  crlf = false;
  for (size_t i = 0; i < size; ++i)
  {
    if (text[i] == '\r')
    {
      if (++i == size || text[i] != '\n')
        return false;

      crlf = true;
    }
    else if (text[i] == '\n')
    {
      has_lf = true;
    }
  }

  return !(crlf && has_lf);
}

void EditorContext::loadFile()
{
  struct stat file_stat;
  if (_PATH.isEmpty() || !_fs.readStat(file_stat, _PATH.c_str()) || file_stat.st_size < 0)
    return;

  FILE* file = _fs.openFile(_PATH.c_str(), STR_READ_MODE);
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
  const bool read_ok = buffer && _fs.readFromFileExact(file, buffer, size);
  _fs.closeFile(file);

  if (read_ok && detectLineEndings(buffer, size, _crlf))
    _ready = _editor->paste(buffer, size);

  free(buffer);
  if (_ready)
  {
    _editor->clearUndoHistory();
    _editor->setCursorToStart();
  }
}

EditorContext::~EditorContext()
{
#if defined(KEYBOARD_SUPPORT) && !defined(CONFIG_IDF_TARGET_ESP32)
  _input.onKeyPressed(nullptr, nullptr);
#endif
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
  (this->*_state_handler)();
}

void EditorContext::handleEditingInput()
{
#if defined(KEYBOARD_SUPPORT) && !defined(CONFIG_IDF_TARGET_ESP32)
  processUsbKeyboard();
  if (_state_handler != &EditorContext::handleEditingInput)
    return;
#endif

  using Action = InputKeyboard::Action;
  const Action action = _input_keyboard.readAction(_keyboard);
  switch (action)
  {
    case Action::CONFIRM:
      if (_keyboard)
        keyboardClick();
      else
        showKeyboard();
      break;
    case Action::UP:
      _editor->moveCursorUp();
      break;
    case Action::DOWN:
      _editor->moveCursorDown();
      break;
    case Action::LEFT:
      _editor->moveCursorLeft();
      break;
    case Action::RIGHT:
      _editor->moveCursorRight();
      break;
    case Action::UNDO:
    {
      const bool can_undo = _editor->canUndo();
      if (_editor->undo())
        _dirty = true;
      else if (can_undo)
        showToast(STR_FAIL);
      break;
    }
    case Action::ERASE:
      _dirty |= _editor->rmChar();
      break;
    case Action::DEL:
      _dirty |= _editor->delChar();
      break;
    case Action::ENTER:
    case Action::SPACE:
    case Action::TAB:
    {
      const char ch = action == Action::ENTER ? '\n' : (action == Action::SPACE ? ' ' : '\t');
      if (_editor->addChar(ch))
        _dirty = true;
      else
        showToast(STR_FAIL);
      break;
    }
    case Action::HOME:
      _editor->setCursorToStart();
      break;
    case Action::END:
      _editor->setCursorToEnd();
      break;
    case Action::DUPLICATE:
    {
      const bool ok = _editor->hasSelection() ? _editor->duplicateSelected() : _editor->duplicateLine();
      if (ok)
        _dirty = true;
      else
        showToast(STR_FAIL);
      break;
    }
    case Action::SELECT_MODE:
      if (_editor->isSelectionMode())
        _editor->clearSelection();
      else
        _editor->setSelectionMode(true);
      break;
    case Action::COPY:
      if (_editor->hasSelection() && !_editor->copySelected())
        showToast(STR_FAIL);
      break;
    case Action::CUT:
    {
      const bool ok = _editor->hasSelection() ? _editor->cutSelected() : _editor->cutLine();
      if (ok)
        _dirty = true;
      else if (!_editor->isEmpty())
        showToast(STR_FAIL);
      break;
    }
    case Action::PASTE:
      if (_editor->hasClipboard())
      {
        if (_editor->paste())
          _dirty = true;
        else
          showToast(STR_FAIL);
      }
      break;
    case Action::TOGGLE_KEYBOARD:
      if (_keyboard)
        hideKeyboard();
      else
        showKeyboard();
      break;
    case Action::MENU:
      if (_keyboard)
        hideKeyboard();
      showMenu();
      break;
    case Action::BACK:
      if (_keyboard)
        hideKeyboard();
      else if (_editor->isSelectionMode())
        _editor->clearSelection();
      break;
    default:
      break;
  }
}

#if defined(KEYBOARD_SUPPORT) && !defined(CONFIG_IDF_TARGET_ESP32)
void EditorContext::onUsbKeyPressed(const UsbKeyboardEvent& event, void* arg)
{
  EditorContext* self = static_cast<EditorContext*>(arg);
  if (!self)
    return;

  portENTER_CRITICAL(&self->_kb_lock);
  const uint8_t next_head = static_cast<uint8_t>((self->_kb_head + 1u) % USB_KEY_QUEUE_SIZE);
  if (next_head != self->_kb_tail)
  {
    PendingKey& slot = self->_kb_queue[self->_kb_head];
    memcpy(slot.utf8, event.utf8, sizeof(slot.utf8));
    slot.keycode = event.keycode;
    slot.modifiers = event.modifiers;
    self->_kb_head = next_head;
  }
  portEXIT_CRITICAL(&self->_kb_lock);
}

void EditorContext::processUsbKeyboard()
{
  while (true)
  {
    PendingKey key{};
    bool has_key = false;

    portENTER_CRITICAL(&_kb_lock);
    if (_kb_tail != _kb_head)
    {
      key = _kb_queue[_kb_tail];
      _kb_tail = static_cast<uint8_t>((_kb_tail + 1u) % USB_KEY_QUEUE_SIZE);
      has_key = true;
    }
    portEXIT_CRITICAL(&_kb_lock);

    if (!has_key)
      break;

    const bool ctrl = (key.modifiers & HID_MOD_CTRL_MASK) != 0;
    const bool shift = (key.modifiers & HID_MOD_SHIFT_MASK) != 0;
    const bool left_alt = (key.modifiers & HID_MOD_LEFT_ALT) != 0;
    const bool gui = (key.modifiers & HID_MOD_GUI_MASK) != 0;

    if ((ctrl || left_alt) && key.keycode == HID_KEY_SPACE)
    {
      _kb_layout = _kb_layout == USB_KEYBOARD_LAYOUT_EN_US ? USB_KEYBOARD_LAYOUT_UK_UA : USB_KEYBOARD_LAYOUT_EN_US;
      _input.setKeyboardLayout(_kb_layout);
      showToast(_kb_layout == USB_KEYBOARD_LAYOUT_UK_UA ? LAYOUT_UA_LABEL : LAYOUT_EN_LABEL, TOAST_LENGTH_SHORT);
      continue;
    }

    if (ctrl)
    {
      if (key.keycode == HID_KEY_S)
      {
        save();
      }
      else if (key.keycode == HID_KEY_Z)
      {
        const bool can_undo = _editor->canUndo();
        if (_editor->undo())
          _dirty = true;
        else if (can_undo)
          showToast(STR_FAIL);
      }
      else if (key.keycode == HID_KEY_C)
      {
        if (_editor->hasSelection() && !_editor->copySelected())
          showToast(STR_FAIL);
      }
      else if (key.keycode == HID_KEY_X)
      {
        const bool ok = _editor->hasSelection() ? _editor->cutSelected() : _editor->cutLine();
        if (ok)
          _dirty = true;
        else if (!_editor->isEmpty())
          showToast(STR_FAIL);
      }
      else if (key.keycode == HID_KEY_V)
      {
        if (_editor->hasClipboard())
        {
          if (_editor->paste())
            _dirty = true;
          else
            showToast(STR_FAIL);
        }
      }
      else if (key.keycode == HID_KEY_D)
      {
        const bool ok = _editor->hasSelection() ? _editor->duplicateSelected() : _editor->duplicateLine();
        if (ok)
          _dirty = true;
        else
          showToast(STR_FAIL);
      }
      continue;
    }

    switch (key.keycode)
    {
      case HID_KEY_ENTER:
      case HID_KEY_KEYPAD_ENTER:
        if (_editor->addChar('\n'))
          _dirty = true;
        else
          showToast(STR_FAIL);
        break;

      case HID_KEY_BACKSPACE:
        _dirty |= _editor->rmChar();
        break;

      case HID_KEY_DELETE:
        _dirty |= _editor->delChar();
        break;

      case HID_KEY_TAB:
        if (_editor->addChar('\t'))
          _dirty = true;
        else
          showToast(STR_FAIL);
        break;

      case HID_KEY_ARROW_LEFT:
      case HID_KEY_ARROW_RIGHT:
      case HID_KEY_ARROW_UP:
      case HID_KEY_ARROW_DOWN:
      case HID_KEY_HOME:
      case HID_KEY_END:
        if (shift && !_editor->isSelectionMode())
          _editor->setSelectionMode(true);
        else if (!shift && _editor->isSelectionMode())
          _editor->clearSelection();

        if (key.keycode == HID_KEY_ARROW_LEFT)
          _editor->moveCursorLeft();
        else if (key.keycode == HID_KEY_ARROW_RIGHT)
          _editor->moveCursorRight();
        else if (key.keycode == HID_KEY_ARROW_UP)
          _editor->moveCursorUp();
        else if (key.keycode == HID_KEY_ARROW_DOWN)
          _editor->moveCursorDown();
        else if (key.keycode == HID_KEY_HOME)
          _editor->setCursorToStart();
        else
          _editor->setCursorToEnd();
        break;

      case HID_KEY_ESCAPE:
        if (_keyboard)
        {
          hideKeyboard();
        }
        else
        {
          showMenu();
          return;
        }
        break;

      default:
        if (!ctrl && !left_alt && !gui && key.utf8[0] != '\0')
        {
          if (_editor->addChar(key.utf8))
            _dirty = true;
          else
            showToast(STR_FAIL);
        }
        break;
    }
  }
}
#endif

void EditorContext::handleMenuInput()
{
  if (_input.isReleased(BtnID::BTN_OK))
    selectMenuItem();
  else if (_input.isHolded(BtnID::BTN_UP))
    _menu->focusUp();
  else if (_input.isHolded(BtnID::BTN_DOWN))
    _menu->focusDown();
  else if (_input.isReleased(BtnID::BTN_BACK))
    goBackInMenu();
}

void EditorContext::showKeyboard()
{
  _keyboard = _input_keyboard.createEditor(ID_KEYBOARD);
  getLayout()->addWidget(_keyboard);
  _editor->setHeight(_keyboard->getYPosLoc());
  getLayout()->drawForced();
}

void EditorContext::hideKeyboard()
{
  getLayout()->delWidgetByID(ID_KEYBOARD);
  _keyboard = nullptr;
  _editor->setHeight(UI_HEIGHT);
  getLayout()->drawForced();
}

void EditorContext::keyboardClick()
{
  const String key = _input_keyboard.readKey(*_keyboard);
  if (key.isEmpty())
    return;

  if (key[0] == '\b')
    _dirty |= _editor->rmChar();
  else if (_editor->addChar(key.c_str()))
    _dirty = true;
  else
    showToast(STR_FAIL);
}

void EditorContext::selectMenuItem()
{
  const uint16_t id = _menu->getCurrItemID();
  if (id == ID_COLOR_BACK)
  {
    goBackInMenu();
    return;
  }

  if (_menu_page == MENU_COLORS)
  {
    showColorPalette(static_cast<uint8_t>(id - 1u));
    return;
  }

  if (_menu_page == MENU_PALETTE)
  {
    const uint16_t color = COLOR_PALETTE[id - 1u].color;
    char value[COLOR_DIGITS + 1];
    const int length = snprintf(value, sizeof(value), COLOR_FORMAT, static_cast<unsigned>(color));
    if (length != COLOR_DIGITS || !SettingsManager::set(SYNTAX_COLORS[_color_index].key, value, EDITOR_SETTINGS_DIR))
    {
      showToast(STR_FAIL);
      return;
    }

    applySyntaxColor(_color_index, color);
    showColorMenu();
    return;
  }

  switch (id)
  {
    case ID_SAVE:
      if (save())
        releaseContext();
      break;

    case ID_SAVE_KEEP:
      if (save())
        hideMenu();
      break;

    case ID_DISCARD:
      releaseContext();
      break;

    case ID_SHORTCUTS:
      showShortcuts();
      break;

    case ID_COLORS:
      showColorMenu();
      break;
  }
}

void EditorContext::goBackInMenu()
{
  if (_menu_page == MENU_PALETTE)
    showColorMenu();
  else if (_menu_page == MENU_COLORS)
    showMenu();
  else
    hideMenu();
}

void EditorContext::showMenu()
{
  _editor_container->disable();
  createMenu();
  for (const EditorCommand& command : MAIN_MENU)
  {
    const char* label = command.id == ID_DISCARD && !_dirty ? EXIT_LABEL : command.label;
    MenuItem* item = WidgetCreator::getMenuItem(command.id);
    item->setLabel(WidgetCreator::getItemLabel(label));
    _menu->addItem(item);
  }
  getLayout()->addWidget(_menu);
  _menu_page = MENU_MAIN;
  _state_handler = &EditorContext::handleMenuInput;
  getLayout()->drawForced();
}

void EditorContext::createMenu()
{
  if (_menu)
    getLayout()->delWidgetByID(ID_MENU);

  _menu = WidgetCreator::getContextMenu(ID_MENU);
  _menu->setWidth(UI_WIDTH - 2 * DIALOG_MARGIN);
  _menu->setHeight(MENU_VISIBLE_ITEMS * _menu->getItemHeight() + MENU_VERTICAL_PADDING);
  _menu->setPos(DIALOG_MARGIN, (UI_HEIGHT - _menu->getHeight()) / 2);
}

void EditorContext::showColorPage(MenuPage page)
{
  MenuItem* back = WidgetCreator::getMenuItem(ID_COLOR_BACK);
  back->setLabel(WidgetCreator::getItemLabel(STR_BACK));
  _menu->addItem(back);
  getLayout()->addWidget(_menu);
  _menu_page = page;
  if (page == MENU_COLORS)
    _menu->setCurrFocusPos(_color_index);

  getLayout()->drawForced();
}

void EditorContext::hideMenu()
{
  getLayout()->delWidgetByID(ID_MENU);
  _menu = nullptr;
  _editor_container->enable();
  _state_handler = &EditorContext::handleEditingInput;
  getLayout()->drawForced();
}

void EditorContext::loadSyntaxColors()
{
  for (uint8_t i = 0; i < SYNTAX_COLOR_COUNT; ++i)
  {
    const String value = SettingsManager::get(SYNTAX_COLORS[i].key, EDITOR_SETTINGS_DIR);
    if (value.length() != COLOR_DIGITS)
      continue;

    char* end = nullptr;
    const unsigned long color = strtoul(value.c_str(), &end, COLOR_BASE);
    if (end == value.c_str() + COLOR_DIGITS && color <= UINT16_MAX)
      applySyntaxColor(i, static_cast<uint16_t>(color));
  }
}

void EditorContext::applySyntaxColor(uint8_t index, uint16_t color)
{
  switch (index)
  {
    case 0:
      _editor->setTextColor(color);
      break;
    case 1:
      _editor->setLineNumTextColor(color);
      break;
    case 2:
      _editor->setLineNumBackColor(color);
      break;
    case 3:
      _editor->setLuaKeywordColor(color);
      break;
    case 4:
      _editor->setLuaFunctionColor(color);
      break;
    case 5:
      _editor->setLuaStringColor(color);
      break;
    case 6:
      _editor->setLuaCommentColor(color);
      break;
  }
}

void EditorContext::addColorItem(uint16_t id, const char* name, uint16_t color)
{
  MenuItem* item = WidgetCreator::getMenuItem(id);
  if (color == COLOR_BLACK)
  {
    item->setBackColor(THEME_PALETTE_CONTRAST);
    item->setFocusBackColor(THEME_PALETTE_CONTRAST);
  }

  Label* label = WidgetCreator::getItemLabel(name);
  label->setTextColor(color);
  item->setLabel(label);
  _menu->addItem(item);
}

void EditorContext::showColorMenu()
{
  createMenu();

  const uint16_t colors[]{_editor->getTextColor(), _editor->getLineNumTextColor(), _editor->getLineNumBackColor(),
                          _editor->getLuaKeywordColor(), _editor->getLuaFunctionColor(),
                          _editor->getLuaStringColor(), _editor->getLuaCommentColor()};
  static_assert(sizeof(colors) / sizeof(colors[0]) == SYNTAX_COLOR_COUNT, "Syntax color count mismatch");
  for (uint8_t i = 0; i < SYNTAX_COLOR_COUNT; ++i)
    addColorItem(i + 1u, SYNTAX_COLORS[i].label, colors[i]);

  showColorPage(MENU_COLORS);
}

void EditorContext::showColorPalette(uint8_t index)
{
  _color_index = index;
  createMenu();

  uint16_t id = 1;
  for (const PaletteColor& entry : COLOR_PALETTE)
    addColorItem(id++, entry.name, entry.color);

  showColorPage(MENU_PALETTE);
}

void EditorContext::showShortcuts()
{
  _menu->disable();
  Notification* shortcuts = new Notification(ID_SHORTCUTS_NOTICE);
  shortcuts->setWidth(UI_WIDTH - 2 * DIALOG_MARGIN);
  shortcuts->setHeight(SHORTCUTS_HEIGHT);
  shortcuts->center();
  shortcuts->setBackColor(THEME_NOTICE_BACK);
  shortcuts->setBorderColor(THEME_CONTEXT_BORDER);
  shortcuts->setTextColor(THEME_TEXT);

  Label* message = shortcuts->getMsgLbl();
  message->setFont(font_6x12);
  message->setAlign(IWidget::ALIGN_START);
  message->setGravity(IWidget::GRAVITY_TOP);
  shortcuts->setTitleText(SHORTCUTS_TITLE);
  shortcuts->setMsgText(SHORTCUTS_MESSAGE);
  shortcuts->setRightText(BACK_BUTTON);
  showNotification(shortcuts);
  _state_handler = &EditorContext::handleShortcutsInput;
}

void EditorContext::handleShortcutsInput()
{
  if (!_input.isReleased(BtnID::BTN_BACK))
    return;

  _menu->enable();
  hideNotification();
  _state_handler = &EditorContext::handleMenuInput;
}

bool EditorContext::findSavePaths(String& temp_path, String& backup_path) const
{
  for (uint16_t i = 0; i < SAVE_PATH_ATTEMPTS; ++i)
  {
    temp_path = _PATH;
    if (temp_path.length() != _PATH.length() || !temp_path.concat(TEMP_FILE_PREFIX) || !temp_path.concat(i))
      return false;

    backup_path = temp_path;
    if (backup_path.length() != temp_path.length() || !temp_path.concat(TEMP_FILE_SUFFIX) ||
        !backup_path.concat(BACKUP_FILE_SUFFIX))
      return false;

    if (!_fs.existsSilently(temp_path.c_str()) && !_fs.existsSilently(backup_path.c_str()))
      return true;
  }

  return false;
}

bool EditorContext::writeText(FILE* file) const
{
  const size_t len = _editor->getByteLen();
  const char* text = _editor->getText();
  if (!_crlf)
    return len == 0 || _fs.writeToFile(file, text, len) == len;

  char buffer[WRITE_BUFFER_SIZE];
  size_t used = 0;
  for (size_t i = 0; i < len; ++i)
  {
    if (used + 2 > sizeof(buffer))
    {
      if (_fs.writeToFile(file, buffer, used) != used)
        return false;

      used = 0;
    }

    if (text[i] == '\n')
      buffer[used++] = '\r';
    buffer[used++] = text[i];
  }

  return used == 0 || _fs.writeToFile(file, buffer, used) == used;
}

bool EditorContext::save()
{
  String temp_path;
  String backup_path;
  if (!findSavePaths(temp_path, backup_path))
  {
    showToast(STR_FAIL);
    return false;
  }

  FILE* file = _fs.openFile(temp_path.c_str(), WRITE_MODE);
  if (!file)
  {
    showToast(STR_FAIL);
    return false;
  }

  const bool written = writeText(file);
  const bool closed = _fs.closeFile(file);
  if (!written || !closed || !_fs.rename(_PATH.c_str(), backup_path.c_str()))
  {
    if (!_fs.rmFile(temp_path.c_str()))
      log_e("%s%s", TEMP_REMOVE_ERROR, temp_path.c_str());

    showToast(STR_FAIL);
    return false;
  }

  if (!_fs.rename(temp_path.c_str(), _PATH.c_str()))
  {
    if (!_fs.rename(backup_path.c_str(), _PATH.c_str()))
    {
      log_e("%s%s", BACKUP_RESTORE_ERROR, backup_path.c_str());
      String message = BACKUP_MESSAGE;
      if (message.length() == sizeof(BACKUP_MESSAGE) - 1 && message.concat(backup_path))
        showToast(message.c_str(), TOAST_LENGTH_LONG);
      else
        showToast(backup_path.c_str(), TOAST_LENGTH_LONG);

      return false;
    }

    showToast(STR_FAIL);
    return false;
  }

  if (!_fs.rmFile(backup_path.c_str()))
    log_e("%s%s", BACKUP_REMOVE_ERROR, backup_path.c_str());

  _dirty = false;
  showToast(STR_SUCCESS);
  return true;
}
