#include "PortContext.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>

#include "../WidgetCreator.h"
#include "AppsContext.h"
#include "bus/I2C_Bus.h"
#include "manager/FileManager.h"
#include "manager/SettingsManager.h"
#include "widget/menu/item/SpinItem.h"
#include "widget/text/TextBox.h"

using namespace pixeler;

static constexpr uint8_t MAX_GPIO_PIN = SOC_GPIO_PIN_COUNT - 1;
static constexpr uint8_t DEFAULT_I2C_PORT = 0;
static constexpr uint32_t DEFAULT_I2C_FREQ = 100000;
static constexpr uint32_t DEFAULT_UART_BAUD = 115200;
static constexpr uint8_t DEFAULT_UART_RX_PIN = 9;
static constexpr uint8_t DEFAULT_UART_TX_PIN = 46;
static constexpr uint32_t I2C_RATES[] = {10000, 50000, 100000, 400000, 1000000};
static constexpr uint32_t UART_RATES[] = {1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200, 230400, 460800, 921600};
static constexpr const char* SETTINGS_KEYS[] = {"i2c_scan", "uart1"};
static constexpr size_t CACHE_SIZE = 64 * 1024;
static constexpr size_t RX_SIZE = 4096;
static constexpr uint32_t DRAW_INTERVAL_MS = 100;
static constexpr uint32_t ECHO_TIMEOUT_MS = 150;
static constexpr uint16_t HEADER_H = DISPLAY_CUTOUT > 24 ? DISPLAY_CUTOUT : 26;
static constexpr uint16_t FOOTER_H = DISPLAY_CUTOUT > 18 ? DISPLAY_CUTOUT : 20;
static constexpr uint16_t SAFE_X = DISPLAY_CUTOUT > 0 ? DISPLAY_CUTOUT : DISPLAY_PADDING;
static constexpr uint8_t APP_MENU_ITEMS_NUM = UI_HEIGHT >= 300 ? 5 : 4;
static constexpr uint8_t COLUMNS = (UI_WIDTH - DISPLAY_PADDING * 2 - 2) / 6;
static constexpr uint8_t ROWS = (UI_HEIGHT - HEADER_H - FOOTER_H - 4) / 12;
static constexpr size_t PAGE_CAPACITY = CACHE_SIZE / ROWS + 2;
static_assert(CACHE_SIZE - 1 <= UINT16_MAX, "Зміщення сторінок повинні вміщатися в uint16_t");
static constexpr uint16_t ID_HEADER = 1;
static constexpr uint16_t ID_HINT = 2;
static constexpr uint16_t ID_CONTENT = 3;
static constexpr uint16_t ID_SCROLL = 4;
static constexpr uint16_t ID_KEYBOARD = 5;

/**
 * @brief Переміщує вибір по колу.
 *
 * @param values Доступні значення.
 * @param[in,out] value Поточний вибір.
 * @param forward Напрямок переміщення.
 */
template <typename T, size_t N>
static void stepValue(const T (&values)[N], T& value, bool forward)
{
  size_t index = std::find(values, values + N, value) - values;
  index = (index + (forward ? 1 : N - 1)) % N;
  value = values[index];
}

/**
 * @brief Знаходить наступний допустимий GPIO, відмінний від skip.
 *
 * @param[in,out] pin Поточний номер піна.
 * @param forward Напрямок перебору.
 * @param skip Пін, який потрібно пропустити.
 */
static void stepGpioPin(uint8_t& pin, bool forward, uint8_t skip)
{
  int32_t next = pin;
  for (int32_t i = 0; i <= MAX_GPIO_PIN; ++i)
  {
    next = forward ? (next >= MAX_GPIO_PIN ? 0 : next + 1) : (next <= 0 ? MAX_GPIO_PIN : next - 1);
    if (next != skip && digitalPinIsValid(next))
    {
      pin = static_cast<uint8_t>(next);
      return;
    }
  }
}

/**
 * @brief Створює SpinItem у стилі налаштувань.
 *
 * @param id Ідентифікатор пункту меню.
 * @param label Підпис параметра.
 * @param min Мінімальне значення.
 * @param max Максимальне значення.
 * @param value Початкове значення.
 * @return Новий SpinItem.
 */
static SpinItem* createSpinItem(uint16_t id, const char* label, float min, float max, float value)
{
  SpinItem* item = new SpinItem(id);
  item->setBackColor(COLOR_MENU_ITEM);
  item->setFocusBorderColor(THEME_FOCUS_BORDER);
  item->setFocusBackColor(COLOR_FOCUS_BACK);
  item->setChangingBorder(true);
  item->setChangingBack(true);
  item->setLabel(WidgetCreator::getItemLabel(label, font_10x20));
  item->getSpin()->setFont(font_10x20);
  item->getSpin()->setWidth(50);
  item->getSpin()->setBackColor(COLOR_MENU_ITEM);
  item->getSpin()->setTextColor(THEME_TEXT);
  item->getSpin()->setStep(1.0f);
  item->setMin(min);
  item->setMax(max);
  item->setValue(value);
  return item;
}

PortContext::PortContext(Mode mode)
    : _config{mode == I2C_SCANNER ? Config{DEFAULT_I2C_FREQ, PIN_I2C_SDA, PIN_I2C_SCL, DEFAULT_I2C_PORT}
                                  : Config{DEFAULT_UART_BAUD, DEFAULT_UART_RX_PIN, DEFAULT_UART_TX_PIN, DEFAULT_I2C_PORT}},
      _MODE{mode}
{
  loadConfig();
  if (_MODE == UART_MONITOR)
  {
    setCpuFrequency(FREQ_MAX);
    if (psramInit())
    {
      _cache = static_cast<uint8_t*>(ps_malloc(CACHE_SIZE + PAGE_CAPACITY * sizeof(uint16_t)));
      if (_cache)
      {
        _page_starts = reinterpret_cast<uint16_t*>(_cache + CACHE_SIZE);
        _page_starts[0] = 0;
      }
    }

    startUart();
  }

  showScreen(MAIN);
}

PortContext::~PortContext()
{
  if (_uart_started)
    Serial1.end();

  free(_cache);
}

void PortContext::loadConfig()
{
  const String saved = SettingsManager::get(SETTINGS_KEYS[_MODE]);
  char tail;
  if (_MODE == I2C_SCANNER)
  {
    unsigned port, sda, scl, rate;
    if (sscanf(saved.c_str(), "%1u,%2u,%2u,%7u%c", &port, &sda, &scl, &rate, &tail) != 4 ||
        port > 1 || sda == scl || !digitalPinIsValid(sda) || !digitalPinIsValid(scl) ||
        std::find(std::begin(I2C_RATES), std::end(I2C_RATES), rate) == std::end(I2C_RATES))
      return;

    _config = {rate, static_cast<uint8_t>(sda), static_cast<uint8_t>(scl), static_cast<uint8_t>(port)};
    return;
  }

  unsigned first, second, rate;
  if (sscanf(saved.c_str(), "%2u,%2u,%7u%c", &first, &second, &rate, &tail) != 3 ||
      first == second || !digitalPinIsValid(first) || !digitalPinIsValid(second) ||
      std::find(std::begin(UART_RATES), std::end(UART_RATES), rate) == std::end(UART_RATES))
    return;

  _config = {rate, static_cast<uint8_t>(first), static_cast<uint8_t>(second), 0};
}

void PortContext::applyConfig()
{
  if (!_changed)
    return;

  if (_MODE == UART_MONITOR)
  {
    startUart();
    if (!_uart_started)
      return;
  }

  const String value = _MODE == I2C_SCANNER
                           ? String(_config.port) + ',' + _config.first_pin + ',' + _config.second_pin + ',' + _config.rate
                           : String(_config.first_pin) + ',' + _config.second_pin + ',' + _config.rate;
  if (_fs.isMounted() && !SettingsManager::set(SETTINGS_KEYS[_MODE], value))
    showToast(STR_FAIL);

  _changed = false;
}

String PortContext::itemText(uint16_t id) const
{
  switch (id)
  {
    case PORT:
      return String("Порт: I2C") + _config.port;
    case FIRST_PIN:
      return String(_MODE == I2C_SCANNER ? "SDA: GPIO " : "RX: GPIO ") + _config.first_pin;
    case SECOND_PIN:
      return String(_MODE == I2C_SCANNER ? "SCL: GPIO " : "TX: GPIO ") + _config.second_pin;
    case RATE:
      return _MODE == I2C_SCANNER ? String("Частота: ") + _config.rate / 1000 + " кГц"
                                  : String("Швидкість: ") + _config.rate + " бод";
    case ECHO:
      return "Ехо: з'єднайте TX і RX";
    default:
      return "Зберегти буфер";
  }
}

void PortContext::showScreen(Screen screen)
{
  _screen = screen;
  _editing = false;
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);
  const bool uart = _MODE == UART_MONITOR;
  const char* title = uart ? "UART-монітор" : "Сканер I2C";
  const char* hint = uart ? "OK: параметри" : "OK: меню   >: скан";
  if (screen == SETTINGS)
  {
    title = uart ? "Параметри Serial1" : "Параметри I2C";
    hint = "OK: ред.   BACK: готово";
  }
  else if (screen == FILENAME)
  {
    title = "Ім'я файла на SD";
    hint = "Утримуйте OK: запис";
  }

  Label* header = WidgetCreator::getWindowHeader(ID_HEADER, title);
  header->setPos(SAFE_X, 0);
  header->setWidth(UI_WIDTH - SAFE_X * 2);
  header->setHeight(HEADER_H);
  layout->addWidget(header);
  Label* footer = WidgetCreator::getWindowHeader(ID_HINT, hint);
  footer->setFont(font_6x12);
  footer->setPos(SAFE_X, UI_HEIGHT - FOOTER_H);
  footer->setWidth(UI_WIDTH - SAFE_X * 2);
  footer->setHeight(FOOTER_H);
  layout->addWidget(footer);

  if (screen == FILENAME)
  {
    _filename = new TextBox(ID_CONTENT);
    _filename->setBackColor(THEME_INPUT_BACK);
    _filename->setTextColor(THEME_INPUT_TEXT);
    _filename->setHPadding(DISPLAY_PADDING);
    _filename->setWidth(UI_WIDTH - DISPLAY_PADDING * 2);
    _filename->setHeight(40);
    _filename->setPos(DISPLAY_PADDING, HEADER_H);
    _filename->setText("uart.log");
    layout->addWidget(_filename);
    _keyboard = _input_keyboard.createDialog(ID_KEYBOARD);
    _keyboard->setPos(0, _filename->getBottomYPos() + DISPLAY_PADDING);
    layout->addWidget(_keyboard);
    return;
  }

  if (uart && screen == MAIN)
  {
    _footer = footer;
    _page = new Label(ID_CONTENT);
    _page->setFont(font_6x12);
    _page->setBackColor(COLOR_MAIN_BACK);
    _page->setTextColor(THEME_TEXT);
    _page->setMultiline(true);
    _page->setPos(DISPLAY_PADDING, HEADER_H);
    _page->setWidth(UI_WIDTH - DISPLAY_PADDING * 2);
    _page->setHeight(UI_HEIGHT - HEADER_H - FOOTER_H);
    layout->addWidget(_page);
    renderPage();
    return;
  }

  _menu = new FixedMenu(ID_CONTENT);
  _menu->setWidth(UI_WIDTH - DISPLAY_PADDING * 2 - SCROLLBAR_WIDTH);
  _menu->setHeight(UI_HEIGHT - HEADER_H - FOOTER_H);
  _menu->setPos(DISPLAY_PADDING, HEADER_H);
  _menu->setItemHeight((_menu->getHeight() - 2) / APP_MENU_ITEMS_NUM);
  _menu->setBackColor(COLOR_MAIN_BACK);
  layout->addWidget(_menu);
  if (screen == MAIN)
  {
    scan();
  }
  else
  {
    if (!uart)
      _menu->addItem(createSpinItem(PORT, "Порт I2C", 0.0f, 1.0f, _config.port));

    _menu->addItem(createSpinItem(FIRST_PIN, uart ? "RX GPIO" : "SDA GPIO", 0.0f, MAX_GPIO_PIN, _config.first_pin));
    _menu->addItem(createSpinItem(SECOND_PIN, uart ? "TX GPIO" : "SCL GPIO", 0.0f, MAX_GPIO_PIN, _config.second_pin));

    const uint16_t last_item = uart ? EXPORT : RATE;
    for (uint16_t id = RATE; id <= last_item; ++id)
    {
      MenuItem* item = WidgetCreator::getMenuItem(id);
      item->setLabel(WidgetCreator::getItemLabel(itemText(id), font_10x20));
      _menu->addItem(item);
    }
  }

  _scrollbar = new ScrollBar(ID_SCROLL);
  _scrollbar->setSliderColor(THEME_SCROLLBAR_SLIDER);
  _scrollbar->setBackColor(COLOR_MAIN_BACK);
  _scrollbar->setWidth(SCROLLBAR_WIDTH);
  _scrollbar->setHeight(_menu->getHeight());
  _scrollbar->setPos(UI_WIDTH - DISPLAY_PADDING - SCROLLBAR_WIDTH, HEADER_H);
  _scrollbar->setMax(_menu->getSize());
  layout->addWidget(_scrollbar);
}

void PortContext::scan()
{
  I2C_Bus* bus = I2C_Bus::getBus(_config.port);
  std::vector<uint8_t> addresses;
  const bool success = bus && bus->scanBus(_config.first_pin, _config.second_pin, _config.rate, addresses);
  if (!success || addresses.empty())
  {
    MenuItem* item = WidgetCreator::getMenuItem();
    item->setLabel(WidgetCreator::getItemLabel(success ? "Пристроїв не знайдено" : "Помилка шини I2C"));
    _menu->addItem(item);
    return;
  }

  for (const uint8_t address : addresses)
  {
    char text[16];
    snprintf(text, sizeof(text), "0x%02X  (%u)", static_cast<unsigned>(address), static_cast<unsigned>(address));
    MenuItem* item = WidgetCreator::getMenuItem(address);
    item->setLabel(WidgetCreator::getItemLabel(text, font_10x20));
    _menu->addItem(item);
  }
}

void PortContext::startUart()
{
  if (!_cache)
    return;

  if (_uart_started)
  {
    Serial1.end();
    _uart_started = false;
  }

  if (Serial1 || Serial1.setRxBufferSize(RX_SIZE) < RX_SIZE)
  {
    showToast("Serial1 недоступний");
    return;
  }

  Serial1.begin(_config.rate, SERIAL_8N1, _config.first_pin, _config.second_pin);
  _uart_started = static_cast<bool>(Serial1);
  if (!_uart_started)
    showToast("Помилка Serial1");
}

bool PortContext::loop()
{
  if (!_uart_started)
    return true;

  const int available = Serial1.available();
  if (available <= 0)
    return true;

  const size_t length = std::min<size_t>(available, CACHE_SIZE - _head);
  const size_t received = Serial1.read(_cache + _head, length);
  if (received)
    indexPages(received);

  return true;
}

/**
 * @brief Відрізняє продовження символу UTF-8 від окремого байта потоку.
 *
 * @param byte Черговий байт UART.
 * @param[in,out] remaining Кількість очікуваних байтів продовження.
 * @return true Для продовження символу, false для нової позиції на екрані.
 */
static bool isContinuation(uint8_t byte, uint8_t& remaining)
{
  if (remaining && (byte & 0xC0) == 0x80)
  {
    --remaining;
    return true;
  }

  if (byte < 0xC2 || byte > 0xF4)
    remaining = 0;
  else if (byte < 0xE0)
    remaining = 1;
  else if (byte < 0xF0)
    remaining = 2;
  else
    remaining = 3;

  return false;
}

void PortContext::indexPages(size_t received)
{
  for (size_t i = 0; i < received; ++i)
  {
    const uint8_t byte = _cache[_head];
    const bool crlf = _previous_cr && byte == '\n';
    _previous_cr = byte == '\r';
    const bool newline = byte == '\r' || byte == '\n';
    const bool character = !isContinuation(byte, _utf8_remaining);
    if (!newline && character && _column == COLUMNS)
    {
      _column = 0;
      ++_row;
    }

    if (_row == ROWS && !crlf)
    {
      _page_starts[(_first_page + _page_count) % PAGE_CAPACITY] = _head;
      ++_page_count;
      _dirty = true;
      _row = 0;
    }

    if (newline)
    {
      if (!crlf)
        ++_row;

      _column = 0;
    }
    else if (character)
    {
      ++_column;
    }

    _head = (_head + 1) % CACHE_SIZE;
    if (_size < CACHE_SIZE)
    {
      ++_size;
      continue;
    }

    const size_t next = (_first_page + 1) % PAGE_CAPACITY;
    if (_page_count > 1 && _page_starts[next] == _head)
    {
      _first_page = next;
      --_page_count;
      _dirty = true;
      if (_view_page > 1)
        --_view_page;
    }
    _page_starts[_first_page] = _head;
  }
  if (!_view_page || _view_page == _page_count || (_view_page == 1 && _size == CACHE_SIZE))
    _dirty = true;
}

void PortContext::handlePages()
{
  // Нуль означає автоматичне стеження, решта номерів починається з одиниці.
  const uint16_t current = _view_page ? _view_page : _page_count;
  if (_input.isReleased(BtnID::BTN_RIGHT))
    _view_page = 0;
  else if (_input.isReleased(BtnID::BTN_LEFT))
    _view_page = 1;
  else if (_input.isHolded(BtnID::BTN_UP) && current > 1)
    _view_page = current - 1;
  else if (_input.isHolded(BtnID::BTN_DOWN))
    _view_page = current + 1 >= _page_count ? 0 : current + 1;
  else if (!_dirty || millis() - _last_draw < DRAW_INTERVAL_MS)
    return;

  renderPage();
}

void PortContext::renderPage()
{
  _last_draw = millis();
  _dirty = false;
  if (!_cache)
  {
    _page->setText("Недостатньо PSRAM");
    return;
  }

  if (!_uart_started)
  {
    _page->setText("Serial1 недоступний");
    return;
  }

  const uint16_t current = _view_page ? _view_page : _page_count;
  _footer->setText(String("OK: меню  >: кінець  ") + current + '/' + _page_count);
  if (!_size)
  {
    _page->setText("Очікування даних Serial1...");
    return;
  }

  const size_t index = (_first_page + current - 1) % PAGE_CAPACITY;
  const size_t start = _page_starts[index];
  const size_t end = current == _page_count ? _head : _page_starts[(index + 1) % PAGE_CAPACITY];
  const size_t length = _page_count == 1 ? _size : (end + CACHE_SIZE - start) % CACHE_SIZE;
  String page;
  if (!page.reserve(length + ROWS))
  {
    showToast("Недостатньо пам'яті");
    return;
  }

  uint8_t column = 0;
  uint8_t remaining = 0;
  for (size_t i = 0; i < length; ++i)
  {
    const uint8_t byte = _cache[(start + i) % CACHE_SIZE];
    const bool continuation = isContinuation(byte, remaining);
    if (byte == '\n' && i && _cache[(start + i - 1) % CACHE_SIZE] == '\r')
      continue;

    if (byte == '\n' || byte == '\r')
    {
      column = 0;
      page += '\n';
      continue;
    }

    if (!continuation)
    {
      if (column == COLUMNS)
      {
        page += '\n';
        column = 0;
      }
      ++column;
    }
    if (byte >= 0x80 && !continuation && !remaining)
      page += '.';
    else
      page += static_cast<char>(byte < 32 ? ' ' : byte);
  }

  _page->setText(page);
}

void PortContext::testEcho()
{
  if (!_uart_started)
  {
    showToast("Serial1 недоступний");
    return;
  }

  if (Serial1.available())
  {
    showToast("Зупиніть потік даних");
    return;
  }

  const uint8_t probe[] = {0x55, 0xAA, 0x31, 0xC7, 0x0D, 0x0A};
  if (Serial1.write(probe, sizeof(probe)) != sizeof(probe))
  {
    showToast("Помилка TX");
    return;
  }

  const uint32_t start = millis();
  size_t matched = 0;
  while (matched < sizeof(probe) && millis() - start < ECHO_TIMEOUT_MS)
  {
    const int byte = Serial1.read();
    if (byte < 0)
      delay(1);
    else if (byte == probe[matched])
      ++matched;
    else
      matched = byte == probe[0] ? 1 : 0;
  }
  showToast(matched == sizeof(probe) ? "Ехо: TX і RX з'єднано" : "Ехо: немає відповіді");
}

bool PortContext::saveBuffer(const char* path) const
{
  FILE* file = _fs.openFile(path, "wx");
  if (!file)
    return false;

  const size_t start = (_head + CACHE_SIZE - _size) % CACHE_SIZE;
  const size_t first = std::min(_size, CACHE_SIZE - start);
  const size_t second = _size - first;
  const bool written = _fs.writeToFile(file, _cache + start, first) == first &&
                       (!second || _fs.writeToFile(file, _cache, second) == second);
  if (_fs.closeFile(file) && written)
    return true;

  if (!_fs.rmFile(path))
    log_e("Не вдалося видалити неповний файл: %s", path);

  return false;
}

void PortContext::handleFilename()
{
  const auto action = _input_keyboard.handleDialog(*_keyboard, *_filename, [](const String&, const String& key)
                                                   { return !strchr(STR_INVALID_FILENAME_CHARS, key[0]); });
  if (action == KeyboardAdapter::Action::NONE)
    return;

  if (action == KeyboardAdapter::Action::SUBMIT)
  {
    const String& name = _filename->getText();
    if (name.isEmpty() || name.length() > 255 || name.endsWith(".") || name.endsWith(" ") ||
        strpbrk(name.c_str(), STR_INVALID_FILENAME_CHARS))
    {
      showToast(STR_ERR_INCORRECT_NAME);
      return;
    }

    const String path = String(STR_ROOT) + name;
    if (_fs.fileExistSilently(path.c_str()))
    {
      showToast("Файл уже існує");
      return;
    }

    if (!saveBuffer(path.c_str()))
    {
      showToast("Помилка запису на SD");
      return;
    }
    showToast(STR_SUCCESS);
  }
  showScreen(SETTINGS);
}

void PortContext::toggleEditItem()
{
  const uint16_t id = _menu->getCurrItemID();
  _editing = !_editing;
  const uint16_t color = _editing ? THEME_TEXT_ACCENT : THEME_TEXT;
  if (id == PORT || id == FIRST_PIN || id == SECOND_PIN)
  {
    SpinItem* item = _menu->getCurrItem()->castTo<SpinItem>();
    item->getLabel()->setTextColor(color);
    item->getSpin()->setTextColor(color);
  }
  else
  {
    MenuItem* item = _menu->getCurrItem()->castTo<MenuItem>();
    item->getLabel()->setTextColor(color);
  }
}

void PortContext::handleSettings()
{
  if (_input.isReleased(BtnID::BTN_BACK))
  {
    if (_editing)
    {
      toggleEditItem();
      return;
    }

    applyConfig();
    showScreen(MAIN);
    return;
  }

  const uint16_t id = _menu->getCurrItemID();
  if (_input.isReleased(BtnID::BTN_OK))
  {
    if (id == ECHO || id == EXPORT)
    {
      if (id == ECHO)
      {
        applyConfig();
        testEcho();
      }
      else if (!_size)
      {
        showToast("Буфер порожній");
      }
      else if (!_fs.isMounted())
      {
        showToast(STR_SD_ERR);
      }
      else
      {
        showScreen(FILENAME);
      }
      return;
    }

    toggleEditItem();
    return;
  }

  if (!_editing)
    return;

  const bool forward = _input.isHolded(BtnID::BTN_UP) || _input.isHolded(BtnID::BTN_RIGHT);
  const bool backward = !forward && (_input.isHolded(BtnID::BTN_DOWN) || _input.isHolded(BtnID::BTN_LEFT));
  if (!forward && !backward)
    return;

  if (id == PORT)
  {
    _config.port = _config.port == 0 ? 1 : 0;
    _menu->getCurrItem()->castTo<SpinItem>()->setValue(_config.port);
  }
  else if (id == FIRST_PIN)
  {
    stepGpioPin(_config.first_pin, forward, _config.second_pin);
    _menu->getCurrItem()->castTo<SpinItem>()->setValue(_config.first_pin);
  }
  else if (id == SECOND_PIN)
  {
    stepGpioPin(_config.second_pin, forward, _config.first_pin);
    _menu->getCurrItem()->castTo<SpinItem>()->setValue(_config.second_pin);
  }
  else
  {
    if (_MODE == I2C_SCANNER)
      stepValue(I2C_RATES, _config.rate, forward);
    else
      stepValue(UART_RATES, _config.rate, forward);

    _menu->getCurrItem()->castTo<MenuItem>()->setText(itemText(id));
  }

  _changed = true;
}

void PortContext::update()
{
  if (_screen == FILENAME)
  {
    handleFilename();
    return;
  }

  if ((_screen == SETTINGS && !_editing) || (_screen == MAIN && _MODE == I2C_SCANNER))
  {
    if (_input.isHolded(BtnID::BTN_UP))
    {
      _menu->focusUp();
      _scrollbar->setValue(_menu->getCurrFocusPos());
    }
    else if (_input.isHolded(BtnID::BTN_DOWN))
    {
      _menu->focusDown();
      _scrollbar->setValue(_menu->getCurrFocusPos());
    }
  }

  if (_screen == SETTINGS)
    handleSettings();
  else if (_input.isReleased(BtnID::BTN_BACK))
    openContext(new AppsContext());
  else if (_input.isReleased(BtnID::BTN_OK))
    showScreen(SETTINGS);
  else if (_MODE == I2C_SCANNER && _input.isReleased(BtnID::BTN_RIGHT))
    showScreen(MAIN);
  else if (_MODE == UART_MONITOR)
    handlePages();
}
