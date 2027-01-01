#include "BattTestContext.h"

#include <esp32-hal-ledc.h>
#include <math.h>

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <vector>

#include "../../WidgetCreator.h"
#include "bus/I2C_BusGuard.h"
#include "context/apps/AppsContext.h"
#include "manager/SettingsManager.h"
#include "util/volt_util.h"
#include "widget/menu/item/SpinItem.h"

using namespace pixeler;

static constexpr uint8_t MAX_GPIO_PIN = SOC_GPIO_PIN_COUNT - 1;
static constexpr uint32_t I2C_FREQ = 100000;
static constexpr uint16_t HEADER_H = DISPLAY_CUTOUT > 24 ? DISPLAY_CUTOUT : 26;
static constexpr uint16_t FOOTER_H = DISPLAY_CUTOUT > 20 ? DISPLAY_CUTOUT : 26;
static constexpr uint16_t SAFE_X = DISPLAY_CUTOUT > 0 ? DISPLAY_CUTOUT : DISPLAY_PADDING;
static constexpr uint16_t CARD_TOP = DISPLAY_CUTOUT > 0 ? DISPLAY_CUTOUT / 2 : DISPLAY_PADDING;
static constexpr uint8_t APP_MENU_ITEMS_NUM = UI_HEIGHT >= 300 ? 5 : 4;

static constexpr char STR_I2C_SETTINGS_KEY[] = "batt_tester_i2c";
static constexpr char STR_ITEM_I2C_SETTINGS[] = "Налаштування I2C";
static constexpr char STR_ERR_I2C[] = "Помилка шини I2C";
static constexpr char STR_ERR_HINT[] = "OK: I2C   BACK: вихід";
static constexpr char STR_ERR_EXIT_HINT[] = "BACK: вихід";
static constexpr char STR_I2C_SETTINGS_HINT[] = "OK: ред.   BACK: застосувати";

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

static SpinItem* createI2cSpinItem(uint16_t id, const char* label, float min, float max, float value)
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

static const char STR_ERR_MODULE_BROKEN[] = "Модуль пошкоджено, негайно від'єднайте АКБ!";
static const char STR_ERR_VOLT_DIFF[] = "Помилка читання напруги АКБ";
static const char STR_ERR_PWM[] = "Помилка керування ШІМ";

static const char STR_MAIN_HINT[] = "R_DN: меню   Hold BACK: вихід";
static const char STR_MANUAL_TEST_HINT[] = "< >: струм  ^ v: кулер  BACK: стоп";
static const char STR_PROFILE_EDIT_HINT[] = "Hold OK: збер.  BACK: вихід";
static const char STR_PROFILE_EDIT_SPIN_HINT[] = "^ v: зміна  OK: ок  BACK: вихід";

static const char STR_ITEM_SEL_PROFILE[] = "Обрати профіль тестування";
static const char STR_ITEM_MANUAL_TESTING[] = "Ручне тестування";

static const char STR_ITEM_RUN_PROFILE[] = "Запустити тест";

static const char STR_ITEM_PROFILE_NAME[] = "Ім'я: ";
static const char STR_ITEM_PROFILE_VOLT[] = "Мін. V: ";
static const char STR_ITEM_PROFILE_CURR[] = "Макс. C: ";
static const char STR_ITEM_PROFILE_FUN[] = "FUN ШІМ: ";

static const char STR_VOLTAGE_TITLE[] = "Мінімальна напруга";
static const char STR_CURRENT_TITLE[] = "Максимальний струм";
static const char STR_FUN_TITLE[] = "Шпаруватість вентилятора";

static const char STR_APP_DIR[] = "batt_tester";

static const float INA_MAX_CURR = 3.2f;  // Максимальний струм можливий для шунта INA219
static const float INA_SHUNT_R = 0.1f;   // Значення опору шунта INA219
static const float MAX_CUR_DEV = 0.02f;  // Максимальне можливе відхилення від заданого струму в режимі тестування

static const float MIN_WARNING_CURRENT = 0.035f;  // Мінімальний струм спокою, при якому модуль вважається пошкодженим
static const float MIN_PG_VOLT = 0.4f;            // Мінімальна напруга на піні PG при якому акум вважається підключеним
static const float MIN_TEST_VOLT = 0.4f;          // Мінімальна можлива напруга тестування акума
static const float MAX_TEST_VOLT = 12.6f;
static const float MAX_VOLT_DIFF = 0.3f;  // Максимальне допустиме значення розбіжності напруг на модулі та PG

static const float R_DIV = 0.0917f;  // Точний коефіцієнт подільника на піні PG

static const float TEMP_PROF_MIN_VOLT = 3.0f;  // Мінімальна напруга тимчасового профіля

static const unsigned long UPD_READINGS_DELAY_MS = 100LU;  // Затримка між оновленням показників в UI
static const unsigned long WDT_CHECK_DELAY_MS = 2000UL;
static constexpr uint32_t PG_SETTLE_DELAY_MS = 1;
static constexpr uint32_t WDT_STOP = 1;

static const uint32_t FUN_PWM_FREQ = 40000;
static const uint32_t OPA_PWM_FREQ = 17000;

static const uint16_t SAMPLES_NUM = 128;
static const uint16_t MAX_OPA_DUTY = 4096;

static const uint8_t INA_ADDR = 0x40;  // Адреса модуля INA219

static const uint8_t PWM_FUN_RES = 8;
static const uint8_t MAX_FUN_DUTY = 100;

static const uint8_t PWM_OPA_RES = 12;

static const uint8_t PIN_PG = 7;
static const uint8_t PIN_FUN_PWM = 6;
static const uint8_t PIN_OPA_PWM = 5;

bool BattTestContext::loop()
{
  return true;
}

void BattTestContext::update()
{
  (this->*_state_handler)();
}

BattTestContext::~BattTestContext()
{
  if (_wdt_task_handle)
    stopTest();

  if (_pwm_attached)
  {
    if (!ledcWrite(PIN_OPA_PWM, 0))
      log_e("%s", STR_ERR_PWM);

    if (!ledcWrite(PIN_FUN_PWM, 0))
      log_e("%s", STR_ERR_PWM);

    ledcDetach(PIN_FUN_PWM);
    ledcDetach(PIN_OPA_PWM);
  }

  releaseI2c();
}

BattTestContext::BattTestContext() : _ina{INA_ADDR},
                                     _min_test_voltage{TEMP_PROF_MIN_VOLT}
{
  pinMode(PIN_PG, INPUT);
  loadI2cConfig();

  if (!ledcAttach(PIN_FUN_PWM, FUN_PWM_FREQ, PWM_FUN_RES) || !ledcAttach(PIN_OPA_PWM, OPA_PWM_FREQ, PWM_OPA_RES) ||
      !ledcWrite(PIN_OPA_PWM, 0) || !ledcWrite(PIN_FUN_PWM, 0))
  {
    showErrLabelTmpl(STR_ERR_PWM);
    return;
  }

  _pwm_attached = true;
  initHardware();
}

void BattTestContext::loadI2cConfig()
{
  const String saved = SettingsManager::get(STR_I2C_SETTINGS_KEY);
  unsigned port, sda, scl;
  char tail;
  if (sscanf(saved.c_str(), "%1u,%2u,%2u%c", &port, &sda, &scl, &tail) != 3 ||
      port > 1 || sda == scl || !digitalPinIsValid(sda) || !digitalPinIsValid(scl))
    return;

  _i2c_port = static_cast<uint8_t>(port);
  _i2c_sda = static_cast<uint8_t>(sda);
  _i2c_scl = static_cast<uint8_t>(scl);
}

void BattTestContext::saveI2cConfig()
{
  if (!_fs.isMounted())
    return;

  const String value = String(_i2c_port) + ',' + _i2c_sda + ',' + _i2c_scl;
  if (!SettingsManager::set(STR_I2C_SETTINGS_KEY, value))
    showToast(STR_FAIL);
}

void BattTestContext::releaseI2c()
{
  if (!_i2c_started || !_i2c_bus)
    return;

  const I2C_BusGuard lock(*_i2c_bus, pdMS_TO_TICKS(I2C_AWAIT_TIME_MS));
  if (lock)
    _i2c_bus->end();
  else
    log_e("Шина I2C зайнята");

  _i2c_started = false;
  _i2c_bus = nullptr;
}

void BattTestContext::initHardware()
{
  _hw_ready = false;
  releaseI2c();

  pinMode(PIN_PG, INPUT_PULLDOWN);
  delay(PG_SETTLE_DELAY_MS);
  pinMode(PIN_PG, INPUT);
  delay(PG_SETTLE_DELAY_MS);
  analogReadMilliVolts(PIN_PG);

  const float pg_voltage = readPG();
  _i2c_bus = I2C_Bus::getBus(_i2c_port);

  bool bus_ready = false;
  if (_i2c_bus)
  {
    const I2C_BusGuard lock(*_i2c_bus, pdMS_TO_TICKS(I2C_AWAIT_TIME_MS));
    bus_ready = lock && _i2c_bus->begin(static_cast<int8_t>(_i2c_sda), static_cast<int8_t>(_i2c_scl), I2C_FREQ);
  }

  if (!bus_ready)
  {
    _i2c_bus = nullptr;
    showErrLabelTmpl(STR_ERR_I2C);
    return;
  }

  _i2c_started = true;

  if (!_ina.begin(_i2c_bus) || !_ina.setMaxCurrentShunt(INA_MAX_CURR, INA_SHUNT_R) ||
      !_ina.setShuntSamples(5) || !_ina.setBusSamples(5))
  {
    log_e("Модуль INA219 не відповідає за вказаною адресою: 0x%02X", INA_ADDR);
    if (pg_voltage > MIN_PG_VOLT)
      showErrLabelTmpl(STR_ERR_MODULE_BROKEN);  // не можемо дізнатися чи є КЗ
    else
      showErrLabelTmpl(STR_ERR_INA219);

    return;
  }

  const float current = _ina.getCurrent();
  const float voltage = _ina.getBusVoltage();
  if (_ina.getLastError() || voltage < 0.0f)
  {
    showErrLabelTmpl(pg_voltage > MIN_PG_VOLT ? STR_ERR_MODULE_BROKEN : STR_ERR_INA219);
    return;
  }

  if (current > MIN_WARNING_CURRENT)
  {
    log_e("Виявлено витік струму в стані спокою: %f A", current);
    showErrLabelTmpl(STR_ERR_MODULE_BROKEN);
    return;
  }

  if (!checkVoltageDiff(voltage, pg_voltage))
    return;

  if (!ledcWrite(PIN_FUN_PWM, UINT8_MAX))
  {
    showErrLabelTmpl(STR_ERR_PWM);
    return;
  }

  _hw_ready = true;
  showMainTmpl();
}

void BattTestContext::showI2cSettingsTmpl()
{
  _state_handler = &BattTestContext::handleI2cSettingsState;
  _i2c_editing = false;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  Label* header = WidgetCreator::getWindowHeader(ID_PROF_EDIT_TITILE_LBL, STR_ITEM_I2C_SETTINGS);
  header->setPos(SAFE_X, 0);
  header->setWidth(UI_WIDTH - SAFE_X * 2);
  header->setHeight(HEADER_H);
  layout->addWidget(header);

  _menu = new FixedMenu(ID_MENU);
  layout->addWidget(_menu);
  _menu->setBackColor(COLOR_MAIN_BACK);
  _menu->setWidth(UI_WIDTH - DISPLAY_PADDING * 2);
  _menu->setHeight(UI_HEIGHT - HEADER_H - FOOTER_H);
  _menu->setItemHeight((_menu->getHeight() - 2) / APP_MENU_ITEMS_NUM);
  _menu->setPos(DISPLAY_PADDING, HEADER_H);
  _menu->setLooped(true);

  _menu->addItem(createI2cSpinItem(ID_ITEM_I2C_PORT, "Порт I2C", 0.0f, 1.0f, _i2c_port));
  _menu->addItem(createI2cSpinItem(ID_ITEM_I2C_SDA, "SDA GPIO", 0.0f, MAX_GPIO_PIN, _i2c_sda));
  _menu->addItem(createI2cSpinItem(ID_ITEM_I2C_SCL, "SCL GPIO", 0.0f, MAX_GPIO_PIN, _i2c_scl));

  addInstruction(STR_I2C_SETTINGS_HINT, 1);
}

void BattTestContext::toggleI2cEditItem()
{
  _i2c_editing = !_i2c_editing;
  const uint16_t color = _i2c_editing ? THEME_TEXT_ACCENT : THEME_TEXT;
  SpinItem* item = _menu->getCurrItem()->castTo<SpinItem>();
  item->getLabel()->setTextColor(color);
  item->getSpin()->setTextColor(color);
}

void BattTestContext::handleI2cSettingsState()
{
  if (_input.isReleased(BTN_BACK))
  {
    if (_i2c_editing)
    {
      toggleI2cEditItem();
      return;
    }

    if (_i2c_changed)
    {
      saveI2cConfig();
      _i2c_changed = false;
      initHardware();
      return;
    }

    if (_hw_ready)
      showMainTmpl();
    else
      initHardware();

    return;
  }

  if (_input.isReleased(BTN_OK))
  {
    toggleI2cEditItem();
    return;
  }

  if (!_i2c_editing)
  {
    if (_input.isHolded(BTN_UP))
      _menu->focusUp();
    else if (_input.isHolded(BTN_DOWN))
      _menu->focusDown();

    return;
  }

  const bool forward = _input.isHolded(BTN_UP) || _input.isHolded(BTN_RIGHT);
  const bool backward = !forward && (_input.isHolded(BTN_DOWN) || _input.isHolded(BTN_LEFT));
  if (!forward && !backward)
    return;

  SpinItem* item = _menu->getCurrItem()->castTo<SpinItem>();
  const uint16_t id = item->getID();
  if (id == ID_ITEM_I2C_PORT)
  {
    _i2c_port = _i2c_port == 0 ? 1 : 0;
    item->setValue(_i2c_port);
  }
  else if (id == ID_ITEM_I2C_SDA)
  {
    stepGpioPin(_i2c_sda, forward, _i2c_scl);
    item->setValue(_i2c_sda);
  }
  else
  {
    stepGpioPin(_i2c_scl, forward, _i2c_sda);
    item->setValue(_i2c_scl);
  }

  _i2c_changed = true;
}

// -----------------------------------------------------------------------------------------------------------------------

void BattTestContext::showErrLabelTmpl(const String& msg_str)
{
  if (_wdt_task_handle || _state_handler == &BattTestContext::handleManualTestState)
    stopTest();

  _state_handler = &BattTestContext::handleErrState;

  EmptyLayout* layout = WidgetCreator::createStatusCardLayout(
      "Тестер АКБ",
      STR_FAIL,
      msg_str.c_str(),
      _pwm_attached ? STR_ERR_HINT : STR_ERR_EXIT_HINT,
      THEME_ERROR);
  setLayout(layout);
}

void BattTestContext::handleErrState()
{
  if (_input.isReleased(BTN_BACK))
    openContext(new AppsContext());
  else if (_pwm_attached && _input.isReleased(BTN_OK))
    showI2cSettingsTmpl();
}

// -----------------------------------------------------------------------------------------------------------------------

void BattTestContext::addInstruction(const String& text, uint8_t line_num)
{
  (void)line_num;
  Label* instruction_lbl = new Label(ID_INSTRUCTION_LBL);
  getLayout()->addWidget(instruction_lbl);
  instruction_lbl->setText(text);
  instruction_lbl->setFont(font_6x12);
  instruction_lbl->setWidth(UI_WIDTH - SAFE_X * 2);
  instruction_lbl->setHeight(FOOTER_H);
  instruction_lbl->setAlign(IWidget::ALIGN_CENTER);
  instruction_lbl->setGravity(IWidget::GRAVITY_CENTER);
  instruction_lbl->setPos(SAFE_X, UI_HEIGHT - FOOTER_H);
  instruction_lbl->setBackColor(getLayout()->getBackColor());
}

// -----------------------------------------------------------------------------------------------------------------------

void BattTestContext::showMainTmpl()
{
  _state_handler = &BattTestContext::handleMainState;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  Label* header = WidgetCreator::getWindowHeader(ID_PROF_EDIT_TITILE_LBL, "Тестер АКБ");
  header->setPos(SAFE_X, 0);
  header->setWidth(UI_WIDTH - SAFE_X * 2);
  header->setHeight(HEADER_H);
  layout->addWidget(header);

  _voltage_lbl = new Label(ID_VOLTAGE_LBL);
  layout->addWidget(_voltage_lbl);

  _voltage_lbl->setText(STR_EMPTY_BAT);
  _voltage_lbl->setFont(font_inr30);
  _voltage_lbl->setWidth(UI_WIDTH - DISPLAY_PADDING * 2);
  _voltage_lbl->setPos(DISPLAY_PADDING, getCenterY(_voltage_lbl));
  _voltage_lbl->setBackColor(layout->getBackColor());
  _voltage_lbl->setTextColor(THEME_ERROR);
  _voltage_lbl->setAlign(IWidget::ALIGN_CENTER);
  _voltage_lbl->setGravity(IWidget::GRAVITY_CENTER);

  addInstruction(STR_MAIN_HINT, 1);
}

void BattTestContext::handleMainState()
{
  if (millis() - _readings_upd_ts > UPD_READINGS_DELAY_MS)
  {
    const float voltage = _ina.getBusVoltage();
    if (_ina.getLastError() || voltage < 0.0f)
    {
      showErrLabelTmpl(STR_ERR_INA219);
      return;
    }

    String volt_str = String(voltage);
    volt_str += "V";
    _voltage_lbl->setText(volt_str);

    _readings_upd_ts = millis();
  }

  if (_input.isPressed(BTN_BACK))
  {
    openContext(new AppsContext());
    return;
  }

  if (_input.isReleased(BTN_R_DOWN))
    showContextMenu();
}

// -----------------------------------------------------------------------------------------------------------------------

void BattTestContext::showContextMenu()
{
  _state_handler = &BattTestContext::handleContextMenuState;

  _context_menu = WidgetCreator::getContextMenu(ID_C_MENU);
  getLayout()->addWidget(_context_menu);

  // Обрати профіль тестування
  MenuItem* sel_profile_item = WidgetCreator::getMenuItem(ID_ITEM_SELECT_PROFILE);
  _context_menu->addItem(sel_profile_item);

  Label* sel_profile_lbl = WidgetCreator::getItemLabel(STR_ITEM_SEL_PROFILE, font_unifont);
  sel_profile_item->setLabel(sel_profile_lbl);
  sel_profile_lbl->setHPadding(1);

  // Ручне тестування
  MenuItem* manual_test_item = WidgetCreator::getMenuItem(ID_ITEM_MANUAL_TEST);
  _context_menu->addItem(manual_test_item);

  Label* manual_test_lbl = WidgetCreator::getItemLabel(STR_ITEM_MANUAL_TESTING, font_unifont);
  manual_test_item->setLabel(manual_test_lbl);
  manual_test_lbl->setHPadding(1);

  // Налаштування I2C
  MenuItem* i2c_settings_item = WidgetCreator::getMenuItem(ID_ITEM_I2C_SETTINGS);
  _context_menu->addItem(i2c_settings_item);

  Label* i2c_settings_lbl = WidgetCreator::getItemLabel(STR_ITEM_I2C_SETTINGS, font_unifont);
  i2c_settings_item->setLabel(i2c_settings_lbl);
  i2c_settings_lbl->setHPadding(1);

  _context_menu->setHeight(_context_menu->getItemHeight() * _context_menu->getSize() + 4);
  _context_menu->setPos(UI_WIDTH - _context_menu->getWidth() - DISPLAY_PADDING, UI_HEIGHT - _context_menu->getHeight() - FOOTER_H);
}

void BattTestContext::hideContextMenu()
{
  getLayout()->delWidgetByID(ID_C_MENU);
  _state_handler = &BattTestContext::handleMainState;
}

void BattTestContext::handleContextMenuState()
{
  if (_input.isReleased(BTN_UP))
  {
    _context_menu->focusUp();
  }
  else if (_input.isReleased(BTN_DOWN))
  {
    _context_menu->focusDown();
  }
  else if (_input.isReleased(BTN_BACK))
  {
    hideContextMenu();
  }
  else if (_input.isReleased(BTN_OK))
  {
    uint16_t item_id = _context_menu->getCurrItemID();
    switch (item_id)
    {
      case ID_ITEM_SELECT_PROFILE:
        showProfileSelectTmpl();
        break;

      case ID_ITEM_MANUAL_TEST:
        showManualTestTmpl();
        break;

      case ID_ITEM_I2C_SETTINGS:
        showI2cSettingsTmpl();
        break;

      default:
        log_e("%s", STR_ERR_UNIMPLEMENTED_FUNC);
        break;
    }
  }
}

// -----------------------------------------------------------------------------------------------------------------------

void BattTestContext::showProfileSelectTmpl()
{
  _state_handler = &BattTestContext::handleProfileSelectState;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  Label* header = WidgetCreator::getWindowHeader(ID_PROF_EDIT_TITILE_LBL, "Профілі тесту");
  header->setPos(SAFE_X, 0);
  header->setWidth(UI_WIDTH - SAFE_X * 2);
  header->setHeight(HEADER_H);
  layout->addWidget(header);

  _menu = new FixedMenu(ID_MENU);
  layout->addWidget(_menu);
  _menu->setBackColor(COLOR_MAIN_BACK);
  _menu->setWidth(UI_WIDTH - DISPLAY_PADDING * 2);
  _menu->setHeight(UI_HEIGHT - HEADER_H - FOOTER_H);
  _menu->setItemHeight((_menu->getHeight() - 2) / APP_MENU_ITEMS_NUM);
  _menu->setPos(DISPLAY_PADDING, HEADER_H);
  _menu->setLooped(true);

  _prof_hint_lbl = new Label(ID_PROF_HINT_LBL);
  layout->addWidget(_prof_hint_lbl);
  _prof_hint_lbl->setFont(font_6x12);
  _prof_hint_lbl->setWidth(UI_WIDTH - SAFE_X * 2);
  _prof_hint_lbl->setHeight(FOOTER_H);
  _prof_hint_lbl->setPos(SAFE_X, UI_HEIGHT - FOOTER_H);
  _prof_hint_lbl->setAlign(IWidget::ALIGN_CENTER);
  _prof_hint_lbl->setGravity(IWidget::GRAVITY_CENTER);
  _prof_hint_lbl->setBackColor(layout->getBackColor());

  // Тимчасовий профіль
  MenuItem* temp_item = WidgetCreator::getMenuItem(ID_ITEM_TEMP_PROFILE);
  _menu->addItem(temp_item);

  Label* temp_lbl = WidgetCreator::getItemLabel(STR_TEMP_PROFILE, font_10x20);
  temp_item->setLabel(temp_lbl);

  updateProfileHint();

  if (!_fs.isMounted())
    return;

  String dir_path = SettingsManager::getSettingsDirPath(STR_APP_DIR);
  if (dir_path.isEmpty())
    return;

  std::vector<FileInfo> profiles;
  if (!_fs.indexFiles(dir_path.c_str(), profiles))
  {
    log_e("Не вдалося прочитати профілі");
    return;
  }

  uint16_t i = ID_ITEM_TEMP_PROFILE + 1;
  for (const FileInfo& f_info : profiles)
  {
    if (!f_info.isDir())
    {
      MenuItem* item = WidgetCreator::getMenuItem(i);
      _menu->addItem(item);

      Label* itemp_lbl = WidgetCreator::getItemLabel(f_info.getName(), font_10x20);
      item->setLabel(itemp_lbl);
      ++i;
    }
  }
}

void BattTestContext::handleProfileSelectState()
{
  if (_input.isReleased(BTN_BACK))
  {
    showMainTmpl();
    return;
  }

  if (_input.isReleased(BtnID::BTN_R_DOWN) || _input.isReleased(BtnID::BTN_OK))
  {
    showProfileContextMenu();
  }
  else if (_input.isReleased(BtnID::BTN_UP))
  {
    _menu->focusUp();
    updateProfileHint();
  }
  else if (_input.isReleased(BtnID::BTN_DOWN))
  {
    _menu->focusDown();
    updateProfileHint();
  }
}

bool BattTestContext::loadProfile(ProfileSetup& profile) const
{
  if (_menu->getCurrItemID() == ID_ITEM_TEMP_PROFILE)
  {
    profile = {_min_test_voltage, _test_current, _fun_duty};
  }
  else if (!SettingsManager::load(&profile, sizeof(profile), _menu->getCurrItemText(), STR_APP_DIR))
  {
    return false;
  }

  return isfinite(profile.min_voltage) && profile.min_voltage >= MIN_TEST_VOLT && profile.min_voltage <= MAX_TEST_VOLT &&
         isfinite(profile.max_current) && profile.max_current >= 0.0f && profile.max_current <= INA_MAX_CURR &&
         profile.fun_duty <= MAX_FUN_DUTY;
}

void BattTestContext::updateProfileHint()
{
  ProfileSetup profile;
  if (!loadProfile(profile))
  {
    _prof_hint_lbl->setText(STR_FAIL);
    return;
  }

  String hint_str = String(profile.min_voltage);
  hint_str += "V  ";
  hint_str += profile.max_current;
  hint_str += "A  ";
  hint_str += "Fun: ";
  hint_str += profile.fun_duty;

  _prof_hint_lbl->setText(hint_str);
}

// -----------------------------------------------------------------------------------------------------------------------

void BattTestContext::showProfileContextMenu()
{
  _state_handler = &BattTestContext::handleProfileContextMenuState;

  _context_menu = WidgetCreator::getContextMenu(ID_C_MENU);
  getLayout()->addWidget(_context_menu);

  // Запустити тест
  MenuItem* run_profile_item = WidgetCreator::getMenuItem(ID_ITEM_RUN_PROFILE);
  _context_menu->addItem(run_profile_item);

  Label* run_profile_lbl = WidgetCreator::getItemLabel(STR_ITEM_RUN_PROFILE, font_unifont);
  run_profile_item->setLabel(run_profile_lbl);
  run_profile_lbl->setHPadding(1);

  // Редагувати профіль
  MenuItem* edit_profile_item = WidgetCreator::getMenuItem(ID_ITEM_EDIT_PROFILE);
  _context_menu->addItem(edit_profile_item);

  Label* edit_profile_lbl = WidgetCreator::getItemLabel(STR_EDIT, font_unifont);
  edit_profile_item->setLabel(edit_profile_lbl);
  edit_profile_lbl->setHPadding(1);

  if (_menu->getCurrItemID() != ID_ITEM_TEMP_PROFILE)
  {
    // Видалити
    MenuItem* delete_profile_item = WidgetCreator::getMenuItem(ID_ITEM_DELETE_PROFILE);
    _context_menu->addItem(delete_profile_item);

    Label* delete_profile_lbl = WidgetCreator::getItemLabel(STR_DELETE, font_unifont);
    delete_profile_item->setLabel(delete_profile_lbl);
    delete_profile_lbl->setHPadding(1);
  }

  if (_fs.isMounted())
  {
    // Новий профіль
    MenuItem* new_profile_item = WidgetCreator::getMenuItem(ID_ITEM_NEW_PROFILE);
    _context_menu->addItem(new_profile_item);

    Label* new_profile_lbl = WidgetCreator::getItemLabel(STR_NEW_PROFILE, font_unifont);
    new_profile_item->setLabel(new_profile_lbl);
    new_profile_lbl->setHPadding(1);
  }

  _context_menu->setHeight(_context_menu->getItemHeight() * _context_menu->getSize() + 4);
  _context_menu->setPos(UI_WIDTH - _context_menu->getWidth() - DISPLAY_PADDING, UI_HEIGHT - _context_menu->getHeight() - FOOTER_H);
}

void BattTestContext::hideProfileContextMenu()
{
  getLayout()->delWidgetByID(ID_C_MENU);
  _state_handler = &BattTestContext::handleProfileSelectState;
}

void BattTestContext::handleProfileContextMenuState()
{
  if (_input.isReleased(BTN_UP))
  {
    _context_menu->focusUp();
  }
  else if (_input.isReleased(BTN_DOWN))
  {
    _context_menu->focusDown();
  }
  else if (_input.isReleased(BTN_BACK))
  {
    hideProfileContextMenu();
  }
  else if (_input.isReleased(BTN_OK))
  {
    uint16_t item_id = _context_menu->getCurrItemID();
    switch (item_id)
    {
      case ID_ITEM_RUN_PROFILE:
      {
        ProfileSetup profile;
        if (!loadProfile(profile))
        {
          showToast(STR_FAIL);
          return;
        }

        _min_test_voltage = profile.min_voltage;
        _max_current = profile.max_current;
        _fun_duty = profile.fun_duty;
        showTestTmpl();
        break;
      }

      case ID_ITEM_DELETE_PROFILE:
        if (!SettingsManager::remove(_menu->getCurrItemText(), STR_APP_DIR))
        {
          showToast(STR_FAIL);
        }
        else
        {
          showProfileSelectTmpl();
          showToast(STR_SUCCESS);
        }
        break;

      case ID_ITEM_EDIT_PROFILE:
      {
        ProfileSetup profile;
        if (!loadProfile(profile))
        {
          showToast(STR_FAIL);
          return;
        }

        _profile_edit_name = _menu->getCurrItemText();
        _profile_edit_min_voltage = profile.min_voltage;
        _profile_edit_max_current = profile.max_current;
        _profile_edit_fun_pwm = profile.fun_duty;
        showProfileEditTmpl();
        break;
      }

      case ID_ITEM_NEW_PROFILE:
        _profile_edit_name = STR_NEW_PROFILE;
        _profile_edit_min_voltage = _min_test_voltage;
        _profile_edit_max_current = _test_current;
        _profile_edit_fun_pwm = _fun_duty;
        showProfileEditTmpl();
        break;

      default:
        log_e("%s", STR_ERR_UNIMPLEMENTED_FUNC);
        break;
    }
  }
}

void BattTestContext::showProfileEditTmpl()
{
  _state_handler = &BattTestContext::handleProfileEditState;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  Label* header = WidgetCreator::getWindowHeader(ID_PROF_EDIT_TITILE_LBL, "Профіль тесту");
  header->setPos(SAFE_X, 0);
  header->setWidth(UI_WIDTH - SAFE_X * 2);
  header->setHeight(HEADER_H);
  layout->addWidget(header);

  _menu = new FixedMenu(ID_MENU);
  layout->addWidget(_menu);
  _menu->setBackColor(COLOR_MAIN_BACK);
  _menu->setWidth(UI_WIDTH - DISPLAY_PADDING * 2);
  _menu->setHeight(UI_HEIGHT - HEADER_H - FOOTER_H);
  _menu->setItemHeight((_menu->getHeight() - 2) / APP_MENU_ITEMS_NUM);
  _menu->setPos(DISPLAY_PADDING, HEADER_H);
  _menu->setLooped(true);

  addInstruction(STR_PROFILE_EDIT_HINT, 1);

  // Ім'я профіля
  MenuItem* prof_name_item = WidgetCreator::getMenuItem(ID_ITEM_PROF_EDIT_NAME);
  _menu->addItem(prof_name_item);

  String prof_name_text = STR_ITEM_PROFILE_NAME;
  prof_name_text += _profile_edit_name;
  Label* prof_name_lbl = WidgetCreator::getItemLabel(prof_name_text, font_10x20);
  prof_name_item->setLabel(prof_name_lbl);

  // Мінімальна напруга
  MenuItem* prof_volt_item = WidgetCreator::getMenuItem(ID_ITEM_PROF_EDIT_VOLT);
  _menu->addItem(prof_volt_item);

  String prof_volt_text = STR_ITEM_PROFILE_VOLT;
  prof_volt_text += _profile_edit_min_voltage;
  Label* prof_volt_lbl = WidgetCreator::getItemLabel(prof_volt_text, font_10x20);
  prof_volt_item->setLabel(prof_volt_lbl);

  // Максимальний струм
  MenuItem* prof_curr_item = WidgetCreator::getMenuItem(ID_ITEM_PROF_EDIT_CURR);
  _menu->addItem(prof_curr_item);

  String prof_curr_text = STR_ITEM_PROFILE_CURR;
  prof_curr_text += _profile_edit_max_current;
  Label* prof_curr_lbl = WidgetCreator::getItemLabel(prof_curr_text, font_10x20);
  prof_curr_item->setLabel(prof_curr_lbl);

  // ШІМ вентилятора
  MenuItem* prof_fun_item = WidgetCreator::getMenuItem(ID_PROF_EDIT_FUN_ITEM);
  _menu->addItem(prof_fun_item);

  String prof_fun_text = STR_ITEM_PROFILE_FUN;
  prof_fun_text += _profile_edit_fun_pwm;
  Label* prof_fun_lbl = WidgetCreator::getItemLabel(prof_fun_text, font_10x20);
  prof_fun_item->setLabel(prof_fun_lbl);
}

void BattTestContext::handleProfileEditState()
{
  if (_input.isPressed(BTN_BACK))
  {
    showProfileSelectTmpl();
    return;
  }

  if (_input.isPressed(BTN_OK))
  {
    if (_profile_edit_name.equals(STR_TEMP_PROFILE))
    {
      _min_test_voltage = _profile_edit_min_voltage;
      _test_current = _profile_edit_max_current;
      _max_current = _profile_edit_max_current;
      _fun_duty = _profile_edit_fun_pwm;
      showToast(STR_SUCCESS);
    }
    else
    {
      ProfileSetup prof_setup{
          .min_voltage = _profile_edit_min_voltage,
          .max_current = _profile_edit_max_current,
          .fun_duty = _profile_edit_fun_pwm};

      if (!SettingsManager::save(&prof_setup, sizeof(prof_setup), _profile_edit_name, STR_APP_DIR))
        showToast(STR_FAIL);
      else
        showToast(STR_SUCCESS);
    }

    showProfileSelectTmpl();
    return;
  }

  if (_input.isReleased(BTN_UP))
  {
    _menu->focusUp();
  }
  else if (_input.isReleased(BTN_DOWN))
  {
    _menu->focusDown();
  }
  else if (_input.isReleased(BTN_OK))
  {
    uint16_t item_id = _menu->getCurrItemID();
    switch (item_id)
    {
      case ID_ITEM_PROF_EDIT_NAME:
        if (!_profile_edit_name.equals(STR_TEMP_PROFILE))
          showProfileNameDialog();
        break;

      case ID_ITEM_PROF_EDIT_VOLT:
        showProfileMinVoltDialog();
        break;

      case ID_ITEM_PROF_EDIT_CURR:
        showProfileMaxCurrDialog();
        break;

      case ID_PROF_EDIT_FUN_ITEM:
        showProfileFunPwmDialog();
        break;

      default:
        log_e("%s", STR_ERR_UNIMPLEMENTED_FUNC);
        break;
    }
  }
}

void BattTestContext::showProfileNameDialog()
{
  _state_handler = &BattTestContext::handleProfileNameDialogState;

  IWidgetContainer* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  _profile_name_tb = new TextBox(ID_PROF_NAME_TB);
  _profile_name_tb->setHintColor(THEME_INPUT_HINT);
  layout->addWidget(_profile_name_tb);

  _profile_name_tb->setText(_profile_edit_name);
  _profile_name_tb->setHPadding(5);
  _profile_name_tb->setWidth(UI_WIDTH - 10);
  _profile_name_tb->setHeight(40);
  _profile_name_tb->setBackColor(THEME_INPUT_BACK);
  _profile_name_tb->setTextColor(THEME_INPUT_TEXT);
  _profile_name_tb->setTextSize(2);
  _profile_name_tb->setPos(DISPLAY_PADDING, HEADER_H);
  _profile_name_tb->setCornerRadius(3);

  _keyboard = _input_keyboard.createDialog(ID_PROF_NAME_KB);
  layout->addWidget(_keyboard);

  _keyboard->setPos(0, _profile_name_tb->getBottomYPos() + 5);
}

void BattTestContext::handleProfileNameDialogState()
{
  const auto action = _input_keyboard.handleDialog(*_keyboard, *_profile_name_tb, [](const String&, const String& key)
                                                   { return !strchr(STR_INVALID_FILENAME_CHARS, key[0]); });
  if (action == KeyboardAdapter::Action::NONE)
    return;

  if (action == KeyboardAdapter::Action::SUBMIT)
  {
    const String& name = _profile_name_tb->getText();
    if (name.isEmpty() || name == STR_TEMP_PROFILE || name == "." || name == "..")
    {
      showToast(STR_ERR_INCORRECT_NAME);
      return;
    }

    _profile_edit_name = name;
  }

  showProfileEditTmpl();
}

void BattTestContext::showProfileMinVoltDialog()
{
  _state_handler = &BattTestContext::handleProfileMinVoltDialogState;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  Label* title_lbl = WidgetCreator::getWindowHeader(ID_PROF_EDIT_TITILE_LBL, STR_VOLTAGE_TITLE);
  title_lbl->setPos(SAFE_X, 0);
  title_lbl->setWidth(UI_WIDTH - SAFE_X * 2);
  title_lbl->setHeight(HEADER_H);
  layout->addWidget(title_lbl);

  _spinbox = new SpinBox(ID_PROF_SPINBOX);
  layout->addWidget(_spinbox);

  _spinbox->setFont(font_inr30);
  _spinbox->setBackColor(THEME_INPUT_BACK);
  _spinbox->setTextColor(THEME_INPUT_TEXT);
  _spinbox->setCornerRadius(5);

  _spinbox->setType(SpinBox::TYPE_FLOAT);
  _spinbox->setStep(0.1f);
  _spinbox->setMin(MIN_TEST_VOLT);
  _spinbox->setMax(MAX_TEST_VOLT);
  _spinbox->setValue(_profile_edit_min_voltage);
  _spinbox->setWidth(std::min<uint16_t>(140, UI_WIDTH - DISPLAY_PADDING * 4));
  _spinbox->setHeight(_spinbox->getHeight() + 5);
  _spinbox->setPos(getCenterX(_spinbox), getCenterY(_spinbox));

  addInstruction(STR_PROFILE_EDIT_SPIN_HINT, 1);
}

void BattTestContext::handleProfileMinVoltDialogState()
{
  if (_input.isReleased(BtnID::BTN_OK))
  {
    _profile_edit_min_voltage = _spinbox->getValue();
    showProfileEditTmpl();
    return;
  }

  if (_input.isReleased(BtnID::BTN_BACK))
  {
    showProfileEditTmpl();
    return;
  }

  if (_input.isHolded(BtnID::BTN_UP))
    _spinbox->up();
  else if (_input.isHolded(BtnID::BTN_DOWN))
    _spinbox->down();
}

void BattTestContext::showProfileMaxCurrDialog()
{
  _state_handler = &BattTestContext::handleProfileMaxCurrDialogState;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  Label* title_lbl = WidgetCreator::getWindowHeader(ID_PROF_EDIT_TITILE_LBL, STR_CURRENT_TITLE);
  title_lbl->setPos(SAFE_X, 0);
  title_lbl->setWidth(UI_WIDTH - SAFE_X * 2);
  title_lbl->setHeight(HEADER_H);
  layout->addWidget(title_lbl);

  _spinbox = new SpinBox(ID_PROF_SPINBOX);
  layout->addWidget(_spinbox);

  _spinbox->setFont(font_inr30);
  _spinbox->setBackColor(THEME_INPUT_BACK);
  _spinbox->setTextColor(THEME_INPUT_TEXT);
  _spinbox->setCornerRadius(5);

  _spinbox->setType(SpinBox::TYPE_FLOAT);
  _spinbox->setStep(0.1f);
  _spinbox->setMin(0.0f);
  _spinbox->setMax(INA_MAX_CURR);
  _spinbox->setValue(_profile_edit_max_current);
  _spinbox->setWidth(std::min<uint16_t>(140, UI_WIDTH - DISPLAY_PADDING * 4));
  _spinbox->setHeight(_spinbox->getHeight() + 5);
  _spinbox->setPos(getCenterX(_spinbox), getCenterY(_spinbox));

  addInstruction(STR_PROFILE_EDIT_SPIN_HINT, 1);
}

void BattTestContext::handleProfileMaxCurrDialogState()
{
  if (_input.isReleased(BtnID::BTN_OK))
  {
    _profile_edit_max_current = _spinbox->getValue();
    showProfileEditTmpl();
    return;
  }

  if (_input.isReleased(BtnID::BTN_BACK))
  {
    showProfileEditTmpl();
    return;
  }

  if (_input.isHolded(BtnID::BTN_UP))
    _spinbox->up();
  else if (_input.isHolded(BtnID::BTN_DOWN))
    _spinbox->down();
}

void BattTestContext::showProfileFunPwmDialog()
{
  _state_handler = &BattTestContext::handleProfileFunPwmDialogState;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  Label* title_lbl = WidgetCreator::getWindowHeader(ID_PROF_EDIT_TITILE_LBL, STR_FUN_TITLE);
  title_lbl->setPos(SAFE_X, 0);
  title_lbl->setWidth(UI_WIDTH - SAFE_X * 2);
  title_lbl->setHeight(HEADER_H);
  layout->addWidget(title_lbl);

  _spinbox = new SpinBox(ID_PROF_SPINBOX);
  layout->addWidget(_spinbox);

  _spinbox->setFont(font_inr30);
  _spinbox->setBackColor(THEME_INPUT_BACK);
  _spinbox->setTextColor(THEME_INPUT_TEXT);
  _spinbox->setCornerRadius(5);

  _spinbox->setType(SpinBox::TYPE_INT);
  _spinbox->setStep(1.0f);
  _spinbox->setMin(0.0f);
  _spinbox->setMax(MAX_FUN_DUTY);
  _spinbox->setValue(_profile_edit_fun_pwm);
  _spinbox->setWidth(std::min<uint16_t>(140, UI_WIDTH - DISPLAY_PADDING * 4));
  _spinbox->setHeight(_spinbox->getHeight() + 5);
  _spinbox->setPos(getCenterX(_spinbox), getCenterY(_spinbox));

  addInstruction(STR_PROFILE_EDIT_SPIN_HINT, 1);
}

void BattTestContext::handleProfileFunPwmDialogState()
{
  if (_input.isReleased(BtnID::BTN_OK))
  {
    _profile_edit_fun_pwm = static_cast<uint8_t>(_spinbox->getValue());
    showProfileEditTmpl();
    return;
  }

  if (_input.isReleased(BtnID::BTN_BACK))
  {
    showProfileEditTmpl();
    return;
  }

  if (_input.isHolded(BtnID::BTN_UP))
    _spinbox->up();
  else if (_input.isHolded(BtnID::BTN_DOWN))
    _spinbox->down();
}

// -----------------------------------------------------------------------------------------------------------------------

void BattTestContext::showManualTestTmpl()
{
  _state_handler = &BattTestContext::handleManualTestState;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  constexpr uint16_t gap = DISPLAY_PADDING;
  constexpr uint16_t col_w = (UI_WIDTH - gap * 3) / 2;
  constexpr uint16_t row_h = (UI_HEIGHT - CARD_TOP - FOOTER_H - gap * 3) / 3;
  const uint8_t* big_font = col_w >= 130 ? font_inr24 : font_10x20;

  _voltage_lbl = new Label(ID_VOLTAGE_LBL);
  layout->addWidget(_voltage_lbl);
  _voltage_lbl->setText(STR_EMPTY_BAT);
  _voltage_lbl->setFont(big_font);
  _voltage_lbl->setWidth(col_w);
  _voltage_lbl->setHeight(row_h);
  _voltage_lbl->setPos(gap, CARD_TOP);
  _voltage_lbl->setBackColor(THEME_ERROR);
  _voltage_lbl->setAlign(IWidget::ALIGN_CENTER);
  _voltage_lbl->setGravity(IWidget::GRAVITY_CENTER);
  _voltage_lbl->setCornerRadius(8);

  _current_lbl = _voltage_lbl->clone(ID_CURRENT_LBL);
  layout->addWidget(_current_lbl);
  _current_lbl->setPos(gap, _voltage_lbl->getBottomYPos() + gap);
  _current_lbl->setBackColor(THEME_BATTERY_CURRENT);

  _power_lbl = _voltage_lbl->clone(ID_POWER_LBL);
  layout->addWidget(_power_lbl);
  _power_lbl->setPos(gap, _current_lbl->getBottomYPos() + gap);
  _power_lbl->setBackColor(THEME_SUCCESS);

  _fun_pwm_lbl = _voltage_lbl->clone(ID_FUN_PWM_LBL);
  layout->addWidget(_fun_pwm_lbl);
  _fun_pwm_lbl->setFont(font_10x20);
  _fun_pwm_lbl->setPos(_voltage_lbl->getRightXPos() + gap, _voltage_lbl->getYPos());
  _fun_pwm_lbl->setBackColor(THEME_BATTERY_LIMIT);

  _opa_pwm_lbl = _fun_pwm_lbl->clone(ID_OPA_PWM_LBL);
  layout->addWidget(_opa_pwm_lbl);
  _opa_pwm_lbl->setPos(_current_lbl->getRightXPos() + gap, _current_lbl->getYPos());

  _test_time_lbl = _fun_pwm_lbl->clone(ID_TEST_TIME_LBL);
  layout->addWidget(_test_time_lbl);
  _test_time_lbl->setPos(_power_lbl->getRightXPos() + gap, _power_lbl->getYPos());

  addInstruction(STR_MANUAL_TEST_HINT, 1);

  updateFunPwmLbl();
  updateOpaPwmLbl();
  startTest();
}

void BattTestContext::handleManualTestState()
{
  if (_input.isPressed(BTN_BACK))
  {
    stopTest();
    showMainTmpl();
    return;
  }

  updateTestTime();
  const float pg_voltage = readPG();
  const bool new_reading = !_readings_upd_ts || millis() - _readings_upd_ts >= UPD_READINGS_DELAY_MS;
  if (new_reading && !updateReadings(pg_voltage))
    return;

  if (pg_voltage < MIN_PG_VOLT)
  {
    stopTest();
    updateOpaPwmLbl();
    return;
  }

  if (_input.isHolded(BTN_RIGHT))
    adjustLoad(true);
  else if (_input.isHolded(BTN_LEFT))
    adjustLoad(false);
  else if (_input.isHolded(BTN_UP))
    adjustFunSpeed(true);
  else if (_input.isHolded(BTN_DOWN))
    adjustFunSpeed(false);
}

// -----------------------------------------------------------------------------------------------------------------------

void BattTestContext::showTestTmpl()
{
  _state_handler = &BattTestContext::handleTestState;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  constexpr uint16_t gap = DISPLAY_PADDING;
  constexpr uint16_t col_w = (UI_WIDTH - gap * 3) / 2;
  constexpr uint16_t row_h = (UI_HEIGHT - CARD_TOP * 2 - gap * 3) / 4;
  const uint8_t* big_font = col_w >= 130 ? font_inr24 : font_10x20;

  _voltage_lbl = new Label(ID_VOLTAGE_LBL);
  layout->addWidget(_voltage_lbl);
  _voltage_lbl->setText(STR_EMPTY_BAT);
  _voltage_lbl->setFont(big_font);
  _voltage_lbl->setWidth(col_w);
  _voltage_lbl->setHeight(row_h);
  _voltage_lbl->setPos(gap, CARD_TOP);
  _voltage_lbl->setBackColor(THEME_ERROR);
  _voltage_lbl->setAlign(IWidget::ALIGN_CENTER);
  _voltage_lbl->setGravity(IWidget::GRAVITY_CENTER);
  _voltage_lbl->setCornerRadius(8);

  _current_lbl = _voltage_lbl->clone(ID_CURRENT_LBL);
  layout->addWidget(_current_lbl);
  _current_lbl->setPos(gap, _voltage_lbl->getBottomYPos() + gap);
  _current_lbl->setBackColor(THEME_BATTERY_CURRENT);

  _power_lbl = _voltage_lbl->clone(ID_POWER_LBL);
  layout->addWidget(_power_lbl);
  _power_lbl->setPos(gap, _current_lbl->getBottomYPos() + gap);
  _power_lbl->setBackColor(THEME_SUCCESS);

  Label* min_voltage_lbl = _voltage_lbl->clone(ID_MIN_VOLTAGE_LBL);
  layout->addWidget(min_voltage_lbl);
  min_voltage_lbl->setFont(font_10x20);
  min_voltage_lbl->setPos(_voltage_lbl->getRightXPos() + gap, _voltage_lbl->getYPos());
  min_voltage_lbl->setBackColor(THEME_BATTERY_LIMIT);

  String min_volt_str = "Min: ";
  min_volt_str += _min_test_voltage;
  min_volt_str += "V";
  min_voltage_lbl->setText(min_volt_str);

  Label* max_current_lbl = min_voltage_lbl->clone(ID_MAX_CURRENT_LBL);
  layout->addWidget(max_current_lbl);
  max_current_lbl->setPos(min_voltage_lbl->getXPos(), min_voltage_lbl->getBottomYPos() + gap);

  String max_cur_str = "Max: ";
  max_cur_str += _max_current;
  max_cur_str += "A";
  max_current_lbl->setText(max_cur_str);

  _capacity_lbl = min_voltage_lbl->clone(ID_CAPACITY_LBL);
  layout->addWidget(_capacity_lbl);
  _capacity_lbl->setPos(max_current_lbl->getXPos(), max_current_lbl->getBottomYPos() + gap);

  _test_time_lbl = min_voltage_lbl->clone(ID_TEST_TIME_LBL);
  layout->addWidget(_test_time_lbl);
  _test_time_lbl->setPos(_capacity_lbl->getXPos(), _capacity_lbl->getBottomYPos() + gap);

  if (xTaskCreatePinnedToCore(wdtTask, "test_wdt", 4 * 512, nullptr, 10, &_wdt_task_handle, 0) != pdPASS)
  {
    log_e("%s", STR_ERR_START_TASK);
    showErrLabelTmpl(STR_ERR_START_TASK);
    return;
  }

  startTest();
}

void BattTestContext::handleTestState()
{
  if (_input.isPressed(BTN_BACK))
  {
    stopTest();
    showMainTmpl();
    return;
  }

  if (_wdt_task_handle)
  {
    xTaskNotify(_wdt_task_handle, 0, eNoAction);
    updateTestTime();
  }

  const float pg_voltage = _wdt_task_handle ? readPG() : 0.0f;
  const bool new_reading = !_readings_upd_ts || millis() - _readings_upd_ts >= UPD_READINGS_DELAY_MS;
  if (new_reading && !updateReadings(pg_voltage))
    return;

  if (!_wdt_task_handle)
    return;

  if (pg_voltage < MIN_PG_VOLT || _ina_bus_voltage <= _min_test_voltage)
  {
    stopTest();
    return;
  }

  if (_input.isHolded(BTN_UP))
    adjustFunSpeed(true);
  else if (_input.isHolded(BTN_DOWN))
    adjustFunSpeed(false);

  if (new_reading && _wdt_task_handle)
    adjustOpaPWM();
}

void BattTestContext::adjustOpaPWM()
{
  if (_test_current > _max_current + MAX_CUR_DEV)
    adjustLoad(false);
  else if (_test_current < _max_current - MAX_CUR_DEV)
    adjustLoad(true);
}

// -----------------------------------------------------------------------------------------------------------------------

float BattTestContext::readPG()
{
  return readPinVoltage(PIN_PG, SAMPLES_NUM, R_DIV);
}

void BattTestContext::adjustFunSpeed(bool increase)
{
  if ((increase && _fun_duty == 0) || (!increase && _fun_duty == MAX_FUN_DUTY))
    return;

  _fun_duty += increase ? -1 : 1;
  if (!ledcWrite(PIN_FUN_PWM, _fun_duty))
    showErrLabelTmpl(STR_ERR_PWM);
  else if (!_wdt_task_handle)
    updateFunPwmLbl();
}

void BattTestContext::adjustLoad(bool increase)
{
  if ((increase && _opa_duty == MAX_OPA_DUTY) || (!increase && _opa_duty == 0))
    return;

  if (!increase)
    --_opa_duty;
  else if (_opa_duty < 1000)  // З низькою напругою немає сенсу точно налаштовувати
    _opa_duty += 40;
  else if (_opa_duty < 1200)
    _opa_duty += 20;
  else
    ++_opa_duty;

  if (!ledcWrite(PIN_OPA_PWM, _opa_duty))
    showErrLabelTmpl(STR_ERR_PWM);
  else if (!_wdt_task_handle)
    updateOpaPwmLbl();
}

bool BattTestContext::checkVoltageDiff(float bus_voltage, float pg_voltage)
{
  const float volt_diff = fabsf(bus_voltage - pg_voltage);
  if (volt_diff > MAX_VOLT_DIFF)
  {
    log_e("Показники напруги INA219 та PG відрізняються на %f В", volt_diff);
    showErrLabelTmpl(STR_ERR_VOLT_DIFF);
    return false;
  }

  return true;
}

bool BattTestContext::updateReadings(float pg_voltage)
{
  const float voltage = _ina.getBusVoltage();
  const float current = fabsf(_ina.getCurrent());
  if (_ina.getLastError() || voltage < 0.0f)
  {
    showErrLabelTmpl(STR_ERR_INA219);
    return false;
  }

  const bool active = _wdt_task_handle || _state_handler == &BattTestContext::handleManualTestState;
  if (active && !checkVoltageDiff(voltage, pg_voltage))
    return false;

  const uint32_t now = millis();
  _ina_bus_voltage = voltage;

  String volt_str = String(voltage);
  volt_str += "V";
  _voltage_lbl->setText(volt_str);

  String current_str = String(current);
  current_str += "A";
  _current_lbl->setText(current_str);

  const float power = voltage * current;
  String power_str = String(power);
  power_str += "W";
  _power_lbl->setText(power_str);

  if (_wdt_task_handle)
    updateCapacity(current, _readings_upd_ts ? now - _readings_upd_ts : 0);

  if (active)
    _test_current = current;

  _readings_upd_ts = now;
  return true;
}

void BattTestContext::updateCapacity(float current, uint32_t elapsed_ms)
{
  const float average_current = 0.5f * (_test_current + current);
  _capacity_mah += average_current * elapsed_ms / 3600.0f;

  String capacity_str = String(_capacity_mah);
  capacity_str += "mAh";
  _capacity_lbl->setText(capacity_str);
}

void BattTestContext::updateTestTime()
{
  if (millis() - _upd_test_time_ts < 1000)
    return;

  const uint32_t total_time = millis() - _test_start_ts;
  String test_time_str;

  const uint32_t minutes = total_time / 60000;
  if (minutes < 100)
    test_time_str += "0";
  if (minutes < 10)
    test_time_str += "0";
  test_time_str += String(minutes);

  test_time_str += ":";

  const uint32_t sec = total_time / 1000 % 60;

  if (sec < 10)
    test_time_str += "0";
  test_time_str += String(sec);

  _test_time_lbl->setText(test_time_str);

  _upd_test_time_ts = millis();
}

void BattTestContext::updateFunPwmLbl()
{
  String fun_pwm_str{STR_ITEM_PROFILE_FUN};
  fun_pwm_str += _fun_duty;
  _fun_pwm_lbl->setText(fun_pwm_str);
}

void BattTestContext::updateOpaPwmLbl()
{
  String opa_pwm_str{"OPA ШІМ: "};
  opa_pwm_str += _opa_duty;
  _opa_pwm_lbl->setText(opa_pwm_str);
}

// -----------------------------------------------------------------------------------------------------------------------

void BattTestContext::startTest()
{
  _test_start_ts = millis();
  _upd_test_time_ts = _test_start_ts;
  _readings_upd_ts = 0;
  _test_time_lbl->setText("000:00");

  if (!ledcWrite(PIN_FUN_PWM, _fun_duty))
    showErrLabelTmpl(STR_ERR_PWM);
}

void BattTestContext::disableOutputs()
{
  if (!ledcWrite(PIN_OPA_PWM, 0))
    log_e("%s", STR_ERR_PWM);

  if (!ledcWrite(PIN_FUN_PWM, UINT8_MAX))
    log_e("%s", STR_ERR_PWM);
}

void BattTestContext::stopTest()
{
  disableOutputs();
  _opa_duty = 0;

  if (_wdt_task_handle)
  {
    xTaskNotify(_wdt_task_handle, WDT_STOP, eSetBits);
    _wdt_task_handle = nullptr;
  }
}
// -----------------------------------------------------------------------------------------------------------------------

void BattTestContext::wdtTask(void*)
{
  uint32_t notification = 0;
  while (xTaskNotifyWait(0, UINT32_MAX, &notification, pdMS_TO_TICKS(WDT_CHECK_DELAY_MS)) == pdTRUE)
  {
    if (notification == WDT_STOP)
    {
      vTaskDelete(nullptr);
      return;
    }
  }

  disableOutputs();
  log_e("Основна задача не відповідає. Можливо, датчики несправні. Тестування зупинено");
  esp_restart();
}
