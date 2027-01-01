#include "BattChargerContext.h"

#include <algorithm>
#include <cstdio>
#include <iterator>

#include "../../WidgetCreator.h"
#include "bus/I2C_BusGuard.h"
#include "context/apps/AppsContext.h"
#include "manager/SettingsManager.h"
#include "widget/menu/item/SpinItem.h"

static constexpr uint8_t MAX_GPIO_PIN = SOC_GPIO_PIN_COUNT - 1;
static constexpr uint32_t I2C_FREQ = 100000;
static constexpr uint16_t HEADER_H = DISPLAY_CUTOUT > 24 ? DISPLAY_CUTOUT : 26;
static constexpr uint16_t FOOTER_H = DISPLAY_CUTOUT > 20 ? DISPLAY_CUTOUT : 26;
static constexpr uint16_t SAFE_X = DISPLAY_CUTOUT > 0 ? DISPLAY_CUTOUT : DISPLAY_PADDING;
static constexpr uint16_t CARD_TOP = DISPLAY_CUTOUT > 0 ? DISPLAY_CUTOUT / 2 : DISPLAY_PADDING;
static constexpr uint8_t APP_MENU_ITEMS_NUM = UI_HEIGHT >= 300 ? 5 : 4;

static constexpr char STR_I2C_SETTINGS_KEY[] = "batt_charger_i2c";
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

static const char STR_ERR_ADS[] = "ADS не відповідає";
static const char STR_ERR_PWM[] = "Помилка керування ШІМ";
static const char STR_ERR_VOLT_DIFF[] = "Напруга на датчиках відрізняється";
static const char STR_ERR_MODULE_BROKEN[] = "Модуль пошкоджено, негайно від'єднайте АКБ!";
static const char STR_ERR_ACCUM_BROKEN[] = "АКБ не заряджаєтся коректно. Процесс зупинено дочасно";
static const char STR_ERR_ACCUM_LOW_VOLT[] = "Мінімальна допустима напруга АКБ - 1.3В";
static const char STR_ERR_ELECTRICITY_DISCONN[] = "Зафіксовано відключення електромережі";

static const char STR_ITEM_RUN_PROFILE[] = "Розпочати заряджання";

static const char STR_ITEM_PROFILE_NAME[] = "Ім'я: ";
static const char STR_ITEM_PROFILE_VOLT[] = "Макс. V: ";
static const char STR_ITEM_PROFILE_CURR[] = "Макс. C: ";

static const char STR_VOLTAGE_TITLE[] = "Максимальна напруга";
static const char STR_CURRENT_TITLE[] = "Максимальний струм";

static const char STR_APP_DIR[] = "batt_charger";

static const char STR_BAT_TYPE_HINT_TITLE[] = "Тип: ";
static const char STR_BAT_TYPE_HINT_LIP[] = "Li";
static const char STR_BAT_TYPE_HINT_HVLIP[] = "HVLi";
static const char STR_BAT_TYPE_HINT_LIFEPO[] = "FePO4";

static const char STR_BAT_TYPE_LIP[] = "Літій-іон/полімер";
static const char STR_BAT_TYPE_HVLIP[] = "Літій 4.4В";
static const char STR_BAT_TYPE_LIFEPO[] = "Літій-залізо-фосфат";

static const char STR_CHARGE_STAGE_SETUP[] = "Налаштування";
static const char STR_CHARGE_STAGE_REPAIR[] = "Відновлення";
static const char STR_CHARGE_STAGE_CHARGING[] = "Заряджання";
static const char STR_CHARGE_STAGE_STABILIZATION[] = "Стабілізація";
static const char STR_CHARGE_STAGE_CHARGED[] = "Заряджено";
static const char STR_CHARGE_STAGE_STOPPED[] = "Перервано";

static const char STR_PROFILE_EDIT_HINT[] = "Hold OK: збер.  BACK: вихід";

static const char STR_SELECT_ITEM_HINT[] = "OK: обрати   BACK: вихід";

static const char STR_PROFILE_EDIT_SPIN_HINT[] = "^ v: зміна  OK: ок  BACK: вихід";

static const float INA_MAX_CURR = 3.2f;           // Максимальний можливий струм для шунта INA219
static const float INA_SHUNT_R = 0.1f;            // Значення опору шунта INA219
static const float MAX_CUR_DEV = 0.002f;          // Максимальне можливе відхилення від заданого струму
static const float MAX_VOLT_DEV = 0.005f;         // Максимальне можливе відхилення від заданої напруги
static const float MAX_VOLT_DIFF = 0.35f;         // Максимальне допустиме значення розбіжності напруги виходу при першій перевірці
static const float TEMP_PROF_MAX_VOLT = 4.2f;     // Максимальна напруга тимчасового профіля
static const float TEMP_PROF_MAX_CURRENT = 0.1f;  // Максимальний струм тимчасового профіля
static const float MIN_WARNING_CURRENT = 0.01f;   // Мінімальний струм спокою, при якому модуль вважається пошкодженим
static const float MIN_VOLTAGE_GROWTH = 0.01f;    // Мінімальний приріст напруги за інтервал CHECK_INTERVAL_MS

static constexpr float MIN_CHARGE_CURRENT = 0.01f;
static const float MAX_CHARGE_CURRENT = 3.0f;
static const float MIN_CHARGE_VOLT = 1.3f;

static const float MAX_VOLT_LIP = 4.2f;
static const float MAX_VOLT_HVLIP = 4.4f;
static const float MAX_VOLT_LIFEPO = 3.6f;

static const float MIN_VOLT_LIP = 2.9f;
static const float MIN_VOLT_HVLIP = 3.0f;
static const float MIN_VOLT_LIFEPO = 2.4f;

static const unsigned long UPD_READINGS_DELAY_MS = 200LU;  // Затримка між оновленням показників в UI
static const unsigned long WDT_CHECK_DELAY_MS = 2000UL;
static constexpr uint32_t WDT_STOP = 1;
static const unsigned long CHECK_INTERVAL_MS = 30UL * 60UL * 1000UL;
static const unsigned long VOLT_ALARM_MS = 5000UL;

static const uint32_t PWM_VOUT_FREQ = 17000;

static const uint16_t MAX_VOUT_PWM_DUTY = 4096;

static const uint8_t INA_ADDR = 0x40;  // Адреса модуля INA219

static const uint8_t PIN_DC_IN_EN = 6;
static const uint8_t PIN_DC_OUT_EN = 7;
static const uint8_t PIN_VOUT_PWM = 5;
static const uint8_t PWM_VOUT_RES = 12;

bool BattChargerContext::loop()
{
  return true;
}

void BattChargerContext::update()
{
  (this->*_state_handler)();
}

BattChargerContext::BattChargerContext() : _ina{INA_ADDR}, _profile{.max_voltage = TEMP_PROF_MAX_VOLT, .max_current = TEMP_PROF_MAX_CURRENT}
{
  pinMode(PIN_DC_IN_EN, OUTPUT);
  pinMode(PIN_DC_OUT_EN, OUTPUT);

  turnOffDcIn();
  loadI2cConfig();

  if (!ledcAttach(PIN_VOUT_PWM, PWM_VOUT_FREQ, PWM_VOUT_RES) || !ledcWrite(PIN_VOUT_PWM, 0))
  {
    showErrLabelTmpl(STR_ERR_PWM);
    return;
  }

  _pwm_attached = true;
  initHardware();
}

BattChargerContext::~BattChargerContext()
{
  turnOffDcIn();
  if (_pwm_attached)
  {
    if (!ledcWrite(PIN_VOUT_PWM, 0))
      log_e("%s", STR_ERR_PWM);

    if (!ledcDetach(PIN_VOUT_PWM))
      log_e("%s", STR_ERR_PWM);
  }

  releaseI2c();
}

void BattChargerContext::loadI2cConfig()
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

void BattChargerContext::saveI2cConfig()
{
  if (!_fs.isMounted())
    return;

  const String value = String(_i2c_port) + ',' + _i2c_sda + ',' + _i2c_scl;
  if (!SettingsManager::set(STR_I2C_SETTINGS_KEY, value))
    showToast(STR_FAIL);
}

void BattChargerContext::releaseI2c()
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

void BattChargerContext::initHardware()
{
  _hw_ready = false;
  turnOffDcIn();
  releaseI2c();

  _i2c_bus = I2C_Bus::getBus(_i2c_port);
  if (!_i2c_bus || !_i2c_bus->begin(static_cast<int8_t>(_i2c_sda), static_cast<int8_t>(_i2c_scl), I2C_FREQ))
  {
    _i2c_bus = nullptr;
    showErrLabelTmpl(STR_ERR_I2C);
    return;
  }

  _i2c_started = true;

  if (!_ads.begin(ADS1X15_ADDRESS, _i2c_bus))
  {
    log_e("Модуль ADS не відповідає за вказаною адресою: 0x%02X", ADS1X15_ADDRESS);
    showErrLabelTmpl(STR_ERR_ADS);
    return;
  }

  if (!_ina.begin(_i2c_bus) || !_ina.setMaxCurrentShunt(INA_MAX_CURR, INA_SHUNT_R) ||
      !_ina.setShuntSamples(5) || !_ina.setBusSamples(5))
  {
    log_e("Помилка налаштування INA219: 0x%02X", INA_ADDR);
    showErrLabelTmpl(STR_ERR_INA219);
    return;
  }

  if (!updateReadings())
    return;

  if (fabsf(_current_now) > MIN_WARNING_CURRENT)
  {
    log_e("Виявлено витік струму в стані спокою: %f A", _current_now);
    showErrLabelTmpl(STR_ERR_MODULE_BROKEN);
    return;
  }

  if (!checkOutVoltageDiff())
    return;

  _hw_ready = true;
  showMainTmpl();
}

void BattChargerContext::showI2cSettingsTmpl()
{
  _state_handler = &BattChargerContext::handleI2cSettingsState;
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

void BattChargerContext::toggleI2cEditItem()
{
  _i2c_editing = !_i2c_editing;
  const uint16_t color = _i2c_editing ? THEME_TEXT_ACCENT : THEME_TEXT;
  SpinItem* item = _menu->getCurrItem()->castTo<SpinItem>();
  item->getLabel()->setTextColor(color);
  item->getSpin()->setTextColor(color);
}

void BattChargerContext::handleI2cSettingsState()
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

void BattChargerContext::showErrLabelTmpl(const String& msg_str)
{
  turnOffDcIn();

  _state_handler = &BattChargerContext::handleErrState;

  EmptyLayout* layout = WidgetCreator::createStatusCardLayout(
      "Зарядник АКБ",
      STR_FAIL,
      msg_str.c_str(),
      _pwm_attached ? STR_ERR_HINT : STR_ERR_EXIT_HINT,
      THEME_ERROR);
  setLayout(layout);
}

void BattChargerContext::handleErrState()
{
  if (_input.isReleased(BTN_BACK))
    openContext(new AppsContext());
  else if (_pwm_attached && _input.isReleased(BTN_OK))
    showI2cSettingsTmpl();
}

// -----------------------------------------------------------------------------------------------------------------------

void BattChargerContext::addInstruction(const String& text, uint8_t line_num)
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

void BattChargerContext::showMainTmpl()
{
  _state_handler = &BattChargerContext::handleMainState;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  Label* header = WidgetCreator::getWindowHeader(ID_PROF_EDIT_TITILE_LBL, "Зарядник АКБ");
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

void BattChargerContext::handleMainState()
{
  if (_input.isReleased(BTN_BACK))
  {
    openContext(new AppsContext());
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

BattChargerContext::BatChargeProfile BattChargerContext::getVoltageLimits(BatType type)
{
  switch (type)
  {
    case BATT_TYPE_LIP:
      return {MAX_VOLT_LIP, MIN_VOLT_LIP};
    case BATT_TYPE_HVLIP:
      return {MAX_VOLT_HVLIP, MIN_VOLT_HVLIP};
    case BATT_TYPE_LIFEPO:
      return {MAX_VOLT_LIFEPO, MIN_VOLT_LIFEPO};
    default:
      return {};
  }
}

bool BattChargerContext::loadProfile(ProfileSetup& profile) const
{
  if (_menu->getCurrItemID() == ID_ITEM_TEMP_PROFILE)
    profile = _profile;
  else if (!SettingsManager::load(&profile, sizeof(profile), _menu->getCurrItemText(), STR_APP_DIR))
    return false;

  const BatChargeProfile limits = getVoltageLimits(profile.batt_type);
  return limits.max_voltage > 0.0f && profile.max_voltage >= limits.min_voltage && profile.max_voltage <= limits.max_voltage &&
         profile.max_current >= MIN_CHARGE_CURRENT && profile.max_current <= MAX_CHARGE_CURRENT;
}

void BattChargerContext::updateProfileHint()
{
  ProfileSetup profile;
  if (!loadProfile(profile))
  {
    _prof_hint_lbl->setText(STR_FAIL);
    return;
  }

  String hint_str = String(profile.max_voltage);
  hint_str += "V  ";
  hint_str += profile.max_current;
  hint_str += "A  ";
  hint_str += "Type: ";
  hint_str += getNameByBattType(profile.batt_type);

  _prof_hint_lbl->setText(hint_str);
}

// -----------------------------------------------------------------------------------------------------------------------

void BattChargerContext::showProfileContextMenu()
{
  _state_handler = &BattChargerContext::handleProfileContextMenuState;

  _context_menu = WidgetCreator::getContextMenu(ID_C_MENU);
  getLayout()->addWidget(_context_menu);

  // Запустити заряджання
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

  // Налаштування I2C
  MenuItem* i2c_settings_item = WidgetCreator::getMenuItem(ID_ITEM_I2C_SETTINGS);
  _context_menu->addItem(i2c_settings_item);

  Label* i2c_settings_lbl = WidgetCreator::getItemLabel(STR_ITEM_I2C_SETTINGS, font_unifont);
  i2c_settings_item->setLabel(i2c_settings_lbl);
  i2c_settings_lbl->setHPadding(1);

  _context_menu->setHeight(_context_menu->getItemHeight() * _context_menu->getSize() + 4);
  _context_menu->setPos(UI_WIDTH - _context_menu->getWidth() - DISPLAY_PADDING, UI_HEIGHT - _context_menu->getHeight() - FOOTER_H);
}

void BattChargerContext::hideProfileContextMenu()
{
  getLayout()->delWidgetByID(ID_C_MENU);
  _state_handler = &BattChargerContext::handleMainState;
}

void BattChargerContext::handleProfileContextMenuState()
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

        _profile = profile;
        showChargeTmpl();
        break;
      }

      case ID_ITEM_DELETE_PROFILE:
        if (!SettingsManager::remove(_menu->getCurrItemText(), STR_APP_DIR))
        {
          showToast(STR_FAIL);
        }
        else
        {
          showMainTmpl();
          showToast(STR_SUCCESS);
        }
        break;

      case ID_ITEM_EDIT_PROFILE:
      {
        if (!loadProfile(_profile_edit))
        {
          showToast(STR_FAIL);
          return;
        }

        _profile_edit_name = _menu->getCurrItemText();
        showProfileEditTmpl();
        break;
      }

      case ID_ITEM_NEW_PROFILE:
        _profile_edit_name = STR_NEW_PROFILE;
        _profile_edit.max_voltage = TEMP_PROF_MAX_VOLT;
        _profile_edit.max_current = TEMP_PROF_MAX_CURRENT;
        _profile_edit.batt_type = BatType::BATT_TYPE_LIP;

        showProfileEditTmpl();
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

void BattChargerContext::showProfileEditTmpl()
{
  _state_handler = &BattChargerContext::handleProfileEditState;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  Label* header = WidgetCreator::getWindowHeader(ID_PROF_EDIT_TITILE_LBL, "Профіль АКБ");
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

  // Тип акумулятора
  MenuItem* prof_batt_type_item = WidgetCreator::getMenuItem(ID_ITEM_PROF_EDIT_BATT_TYPE);
  _menu->addItem(prof_batt_type_item);

  String prof_batt_type_text = STR_BAT_TYPE_HINT_TITLE;
  prof_batt_type_text += getNameByBattType(_profile_edit.batt_type);

  Label* prof_batt_type_lbl = WidgetCreator::getItemLabel(prof_batt_type_text, font_10x20);
  prof_batt_type_item->setLabel(prof_batt_type_lbl);

  // Максимальна напруга
  MenuItem* prof_volt_item = WidgetCreator::getMenuItem(ID_ITEM_PROF_EDIT_VOLT);
  _menu->addItem(prof_volt_item);

  String prof_volt_text = STR_ITEM_PROFILE_VOLT;
  prof_volt_text += _profile_edit.max_voltage;
  Label* prof_volt_lbl = WidgetCreator::getItemLabel(prof_volt_text, font_10x20);
  prof_volt_item->setLabel(prof_volt_lbl);

  // Максимальний струм
  MenuItem* prof_curr_item = WidgetCreator::getMenuItem(ID_ITEM_PROF_EDIT_CURR);
  _menu->addItem(prof_curr_item);

  String prof_curr_text = STR_ITEM_PROFILE_CURR;
  prof_curr_text += _profile_edit.max_current;
  Label* prof_curr_lbl = WidgetCreator::getItemLabel(prof_curr_text, font_10x20);
  prof_curr_item->setLabel(prof_curr_lbl);
}

void BattChargerContext::handleProfileEditState()
{
  if (_input.isPressed(BTN_BACK))
  {
    showMainTmpl();
    return;
  }

  if (_input.isPressed(BTN_OK))
  {
    if (_profile_edit_name.equals(STR_TEMP_PROFILE))
    {
      _profile = _profile_edit;
      showToast(STR_SUCCESS);
    }
    else if (!SettingsManager::save(&_profile_edit, sizeof(_profile_edit), _profile_edit_name, STR_APP_DIR))
      showToast(STR_FAIL);
    else
      showToast(STR_SUCCESS);

    showMainTmpl();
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
        showProfileMaxVoltDialog();
        break;

      case ID_ITEM_PROF_EDIT_CURR:
        showProfileMaxCurrDialog();
        break;

      case ID_ITEM_PROF_EDIT_BATT_TYPE:
        showProfileBatTypeDialog();
        break;

      default:
        log_e("%s", STR_ERR_UNIMPLEMENTED_FUNC);
        break;
    }
  }
}

// -----------------------------------------------------------------------------------------------------------------------

void BattChargerContext::showProfileNameDialog()
{
  _state_handler = &BattChargerContext::handleProfileNameDialogState;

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

void BattChargerContext::handleProfileNameDialogState()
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

// -----------------------------------------------------------------------------------------------------------------------

void BattChargerContext::showProfileMaxVoltDialog()
{
  _state_handler = &BattChargerContext::handleProfileMaxVoltDialogState;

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

  const BatChargeProfile limits = getVoltageLimits(_profile_edit.batt_type);
  _spinbox->setMin(limits.min_voltage);
  _spinbox->setMax(limits.max_voltage);

  _spinbox->setValue(_profile_edit.max_voltage);
  _spinbox->setWidth(std::min<uint16_t>(140, UI_WIDTH - DISPLAY_PADDING * 4));
  _spinbox->setHeight(_spinbox->getHeight() + 5);
  _spinbox->setPos(getCenterX(_spinbox), getCenterY(_spinbox));

  addInstruction(STR_PROFILE_EDIT_SPIN_HINT, 1);
}

void BattChargerContext::handleProfileMaxVoltDialogState()
{
  if (_input.isReleased(BtnID::BTN_OK))
  {
    _profile_edit.max_voltage = _spinbox->getValue();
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

void BattChargerContext::showProfileMaxCurrDialog()
{
  _state_handler = &BattChargerContext::handleProfileMaxCurrDialogState;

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
  _spinbox->setStep(0.01f);
  _spinbox->setMin(MIN_CHARGE_CURRENT);
  _spinbox->setMax(MAX_CHARGE_CURRENT);
  _spinbox->setValue(_profile_edit.max_current);
  _spinbox->setWidth(std::min<uint16_t>(140, UI_WIDTH - DISPLAY_PADDING * 4));
  _spinbox->setHeight(_spinbox->getHeight() + 5);
  _spinbox->setPos(getCenterX(_spinbox), getCenterY(_spinbox));

  addInstruction(STR_PROFILE_EDIT_SPIN_HINT, 1);
}

void BattChargerContext::handleProfileMaxCurrDialogState()
{
  if (_input.isReleased(BtnID::BTN_OK))
  {
    _profile_edit.max_current = _spinbox->getValue();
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

void BattChargerContext::showProfileBatTypeDialog()
{
  _state_handler = &BattChargerContext::handleProfileBatTypeDialogState;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  Label* header = WidgetCreator::getWindowHeader(ID_PROF_EDIT_TITILE_LBL, "Тип АКБ");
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

  addInstruction(STR_SELECT_ITEM_HINT, 1);

  // Літій
  MenuItem* item_lip_type = WidgetCreator::getMenuItem(ID_ITEM_LIP);
  _menu->addItem(item_lip_type);

  Label* lip_type_lbl = WidgetCreator::getItemLabel(STR_BAT_TYPE_LIP, font_10x20);
  item_lip_type->setLabel(lip_type_lbl);

  // Літій підвищеної напруги
  MenuItem* item_hvlip = WidgetCreator::getMenuItem(ID_ITEM_HVLIP);
  _menu->addItem(item_hvlip);

  Label* hvlip_type_lbl = WidgetCreator::getItemLabel(STR_BAT_TYPE_HVLIP, font_10x20);
  item_hvlip->setLabel(hvlip_type_lbl);

  // Залізо-фосфат
  MenuItem* lifepo_type_item = WidgetCreator::getMenuItem(ID_ITEM_LIFEPO);
  _menu->addItem(lifepo_type_item);

  Label* lifepo_type_lbl = WidgetCreator::getItemLabel(STR_BAT_TYPE_LIFEPO, font_10x20);
  lifepo_type_item->setLabel(lifepo_type_lbl);
}

void BattChargerContext::handleProfileBatTypeDialogState()
{
  if (_input.isReleased(BtnID::BTN_OK))
  {
    uint16_t item_id = _menu->getCurrItemID();

    switch (item_id)
    {
      case ID_ITEM_LIP:
        _profile_edit.batt_type = BatType::BATT_TYPE_LIP;
        break;

      case ID_ITEM_HVLIP:
        _profile_edit.batt_type = BatType::BATT_TYPE_HVLIP;
        break;

      case ID_ITEM_LIFEPO:
        _profile_edit.batt_type = BatType::BATT_TYPE_LIFEPO;
        break;

      default:
        break;
    }

    const BatChargeProfile limits = getVoltageLimits(_profile_edit.batt_type);
    if (_profile_edit.max_voltage > limits.max_voltage)
      _profile_edit.max_voltage = limits.max_voltage;
    else if (_profile_edit.max_voltage < limits.min_voltage)
      _profile_edit.max_voltage = limits.min_voltage;

    showProfileEditTmpl();
    return;
  }

  if (_input.isReleased(BtnID::BTN_BACK))
  {
    showProfileEditTmpl();
    return;
  }

  if (_input.isHolded(BtnID::BTN_UP))
    _menu->focusUp();
  else if (_input.isHolded(BtnID::BTN_DOWN))
    _menu->focusDown();
}

// -----------------------------------------------------------------------------------------------------------------------

bool BattChargerContext::updateReadings()
{
  const int16_t battery = _ads.readADC_SingleEnded(0);
  if (_ads.getLastError() != Adafruit_ADS1X15::Error::NONE)
  {
    showErrLabelTmpl(STR_ERR_ADS);
    return false;
  }

  const int16_t output = _ads.readADC_SingleEnded(2);
  if (_ads.getLastError() != Adafruit_ADS1X15::Error::NONE)
  {
    showErrLabelTmpl(STR_ERR_ADS);
    return false;
  }

  _ina_out_voltage = _ina.getBusVoltage();
  _current_now = _ina.getCurrent();
  if (_ina.getLastError() || _ina_out_voltage < 0.0f)
  {
    showErrLabelTmpl(STR_ERR_INA219);
    return false;
  }

  _bat_voltage = _ads.computeVolts(battery);
  _ads_out_voltage = _ads.computeVolts(output);
  return true;
}

void BattChargerContext::updateReadingsUI()
{
  String volt_str = String(_bat_voltage);
  volt_str += "V";
  _voltage_lbl->setText(volt_str);

  String current_str = String(fabsf(_current_now), 3);
  current_str += "A";
  _current_lbl->setText(current_str);
}

void BattChargerContext::updateBatCapacity()
{
  const float average_current = 0.5f * (_current_prev + _current_now);
  _current_prev = _current_now;

  const uint32_t elapsed_ms = millis() - _readings_upd_ts;
  if (average_current > 0.0f)
    _capacity_mah += average_current * elapsed_ms / 3600.0f;

  String capacity_str = String(_capacity_mah);
  capacity_str += "mAh";
  _capacity_lbl->setText(capacity_str);
}

void BattChargerContext::updateChargingTime()
{
  const unsigned int total_time = millis() - _charg_start_ts;
  String charge_time_str;

  const uint32_t minutes = total_time / 60000;
  if (minutes < 100)
    charge_time_str += "0";
  if (minutes < 10)
    charge_time_str += "0";
  charge_time_str += String(minutes);

  charge_time_str += ":";

  const uint32_t sec = total_time / 1000 % 60;

  if (sec < 10)
    charge_time_str += "0";
  charge_time_str += String(sec);

  _charge_time_lbl->setText(charge_time_str);
}

// -----------------------------------------------------------------------------------------------------------------------

void BattChargerContext::showChargeTmpl()
{
  _state_handler = &BattChargerContext::handleChargeState;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  constexpr uint16_t gap = DISPLAY_PADDING;
  constexpr uint16_t col_w = (UI_WIDTH - gap * 3) / 2;
  constexpr uint16_t row_h = (UI_HEIGHT - CARD_TOP * 2 - gap * 3) / 4;
  const uint8_t* big_font = col_w >= 130 ? font_inr24 : font_10x20;

  // Поточна напруга акб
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

  // Поточний струм заряду
  _current_lbl = _voltage_lbl->clone(ID_CURRENT_LBL);
  layout->addWidget(_current_lbl);
  _current_lbl->setPos(gap, _voltage_lbl->getBottomYPos() + gap);
  _current_lbl->setBackColor(THEME_BATTERY_CURRENT);

  // Отриманий заряд
  _capacity_lbl = _voltage_lbl->clone(ID_CAPACITY_LBL);
  layout->addWidget(_capacity_lbl);
  _capacity_lbl->setFont(font_10x20);
  _capacity_lbl->setPos(gap, _current_lbl->getBottomYPos() + gap);
  _capacity_lbl->setBackColor(THEME_BATTERY_CAPACITY);

  // Час заряджання
  _charge_time_lbl = _capacity_lbl->clone(ID_CHARGE_TIME_LBL);
  layout->addWidget(_charge_time_lbl);
  _charge_time_lbl->setPos(gap, _capacity_lbl->getBottomYPos() + gap);
  _charge_time_lbl->setBackColor(THEME_BATTERY_TIME);

  // Очікувана напруга
  Label* max_voltage_lbl = _voltage_lbl->clone(ID_MAX_VOLTAGE_LBL);
  layout->addWidget(max_voltage_lbl);
  max_voltage_lbl->setFont(font_10x20);
  max_voltage_lbl->setPos(_voltage_lbl->getRightXPos() + gap, _voltage_lbl->getYPos());
  max_voltage_lbl->setBackColor(THEME_BATTERY_LIMIT);

  String max_volt_str = "Max: ";
  max_volt_str += _profile.max_voltage;
  max_volt_str += "V";
  max_voltage_lbl->setText(max_volt_str);

  // Максимальний струм
  Label* max_current_lbl = max_voltage_lbl->clone(ID_MAX_CURRENT_LBL);
  layout->addWidget(max_current_lbl);
  max_current_lbl->setPos(max_voltage_lbl->getXPos(), max_voltage_lbl->getBottomYPos() + gap);

  String max_cur_str = "Max: ";
  max_cur_str += _profile.max_current;
  max_cur_str += "A";
  max_current_lbl->setText(max_cur_str);

  // Стан процесу
  _charge_state_lbl = max_current_lbl->clone(ID_CHARG_STATE_LBL);
  layout->addWidget(_charge_state_lbl);
  _charge_state_lbl->setPos(max_current_lbl->getXPos(), max_current_lbl->getBottomYPos() + gap);
  _charge_state_lbl->setText(STR_CHARGE_STAGE_SETUP);

  setupCharging();
}

void BattChargerContext::setupCharging()
{
  if (!updateReadings())
    return;

  // Струм протікає самостійно до початку заряджання
  if (fabsf(_current_now) > MIN_WARNING_CURRENT)
  {
    log_e("Виявлено витік струму в стані спокою: %f A", _current_now);
    showErrLabelTmpl(STR_ERR_MODULE_BROKEN);
    return;
  }

  if (_bat_voltage < MIN_CHARGE_VOLT)
  {
    log_e("%s. Поточна напруга: %f", STR_ERR_ACCUM_LOW_VOLT, _bat_voltage);
    showErrLabelTmpl(STR_ERR_ACCUM_LOW_VOLT);
    return;
  }

  _charg_start_ts = millis();
  _readings_upd_ts = _charg_start_ts;
  _volt_alarm = false;
  updateReadingsUI();
  updateChargingTime();
  _capacity_lbl->setText(String(_capacity_mah) + "mAh");

  if (_bat_voltage >= _profile.max_voltage)
  {
    _charge_state_lbl->setText(STR_CHARGE_STAGE_STOPPED);
    turnOffDcIn();
    return;
  }

  _min_voltage = getVoltageLimits(_profile.batt_type).min_voltage;
  if (xTaskCreatePinnedToCore(wdtTask, "charg_wdt", 4 * 512, nullptr, 10, &_wdt_task_handle, 0) != pdPASS)
  {
    log_e("%s", STR_ERR_START_TASK);
    showErrLabelTmpl(STR_ERR_START_TASK);
    return;
  }

  turnOnDcIn();

  _stage_handler = &BattChargerContext::handleVoltageLevelingStage;
}

void BattChargerContext::handleChargeState()
{
  if (_input.isPressed(BTN_BACK))
  {
    turnOffDcIn();
    showMainTmpl();
    return;
  }

  if (_wdt_task_handle)
    xTaskNotify(_wdt_task_handle, 0, eNoAction);

  if (!updateReadings())
    return;

  if (_stage_handler && _bat_voltage < MIN_CHARGE_VOLT)
  {
    showErrLabelTmpl(STR_ERR_ACCUM_LOW_VOLT);
    return;
  }

  if (_is_working && _ads_out_voltage < 1.1f)
  {
    showErrLabelTmpl(STR_ERR_ELECTRICITY_DISCONN);
    return;
  }

  if (_is_working && !checkOutVoltageDiff())
    return;

  if (millis() - _readings_upd_ts > UPD_READINGS_DELAY_MS)
  {
    updateReadingsUI();

    if (_is_working)
    {
      updateBatCapacity();
      updateChargingTime();
    }

    _readings_upd_ts = millis();
  }

  if (_stage_handler)
    (this->*_stage_handler)();
}

void BattChargerContext::handleVoltageLevelingStage()
{
  if (_ads_out_voltage > _bat_voltage + MAX_VOLT_DEV)
  {
    incOutVoltagePwm(getPwmStepByDiffVolt(_ads_out_voltage - _bat_voltage));
  }
  else if (_ads_out_voltage < _bat_voltage - MAX_VOLT_DEV)
  {
    decOutVoltagePwm(getPwmStepByDiffVolt(_ads_out_voltage - _bat_voltage));
  }
  else
  {
    turnOnDcOut();

    _dynamics_ts = millis();
    _readings_upd_ts = _dynamics_ts;
    _current_prev = _current_now;
    _last_voltage_check = _bat_voltage;

    if (_bat_voltage < _min_voltage)
    {
      _charge_state_lbl->setText(STR_CHARGE_STAGE_REPAIR);
      _stage_handler = &BattChargerContext::handlePrechargeStage;
    }
    else
    {
      _charge_state_lbl->setText(STR_CHARGE_STAGE_CHARGING);
      _stage_handler = &BattChargerContext::handleChargeStage;
    }
  }
}

void BattChargerContext::handlePrechargeStage()
{
  if (!checkVoltageDynamics())
    return;

  if (_bat_voltage >= _min_voltage)
  {
    // Переходимо до основного заряджання
    _charge_state_lbl->setText(STR_CHARGE_STAGE_CHARGING);
    _stage_handler = &BattChargerContext::handleChargeStage;
    return;
  }

  // Заряджаємо струмом 1/10 від заданого користувачем
  adjustCurrentTo(_profile.max_current * 0.1f);
}

void BattChargerContext::handleChargeStage()
{
  if (!checkVoltageDynamics())
    return;

  if (_bat_voltage >= _profile.max_voltage)
  {
    // Переходимо до стадії стабілізації напруги
    _dynamics_ts = millis();
    _last_current_check = _current_now;
    _charge_state_lbl->setText(STR_CHARGE_STAGE_STABILIZATION);
    _stage_handler = &BattChargerContext::handleStabilizationStage;
    return;
  }

  adjustCurrentTo(_profile.max_current);
}

void BattChargerContext::handleStabilizationStage()
{
  if (!checkCurrentDynamics())
    return;

  if (_current_now >= 0.0f && _current_now < _profile.max_current * 0.1f &&
      _bat_voltage >= _profile.max_voltage - MAX_VOLT_DEV)
  {
    _charge_state_lbl->setText(STR_CHARGE_STAGE_CHARGED);
    turnOffDcIn();
    return;
  }

  stabilizeVoltage();
}

void BattChargerContext::stabilizeVoltage()
{
  if (_bat_voltage > _profile.max_voltage + MAX_VOLT_DEV)
    incOutVoltagePwm(getPwmStepByDiffVolt(_profile.max_voltage - _bat_voltage));
  else if (_bat_voltage < _profile.max_voltage - MAX_VOLT_DEV)
    decOutVoltagePwm(getPwmStepByDiffVolt(_profile.max_voltage - _bat_voltage));
}

void BattChargerContext::adjustCurrentTo(float current)
{
  if (_current_now < 0.0f)
  {
    // Якщо акум розряджається в схему, одразу збільшуємо вихідну напругу
    decOutVoltagePwm(20);
    return;
  }

  const float diff = current - _current_now;
  const float abs_diff = fabsf(diff);
  if (abs_diff <= MAX_CUR_DEV)
    return;

  uint16_t pwm_step = 1;
  if (abs_diff > 0.5f)
    pwm_step = 20;
  else if (abs_diff > 0.3f)
    pwm_step = 10;
  else if (abs_diff > 0.1f)
    pwm_step = 5;

  if (diff < 0)
    incOutVoltagePwm(pwm_step);  // Струму забагато опускаємо вихідну напругу
  else if (_bat_voltage < _profile.max_voltage)
    decOutVoltagePwm(pwm_step);  // Струму замало піднімаємо вихідну напругу
}

bool BattChargerContext::checkVoltageDynamics()
{
  if (millis() - _dynamics_ts < CHECK_INTERVAL_MS)
    return true;

  if ((_bat_voltage - _last_voltage_check) < MIN_VOLTAGE_GROWTH)
  {
    showErrLabelTmpl(STR_ERR_ACCUM_BROKEN);
    return false;
  }

  _last_voltage_check = _bat_voltage;
  _dynamics_ts = millis();

  return true;
}

bool BattChargerContext::checkCurrentDynamics()
{
  if (millis() - _dynamics_ts < CHECK_INTERVAL_MS)
    return true;

  if (_current_now >= _last_current_check * 0.97f)  // Якщо струм майже не змінився або виріс
  {
    log_e("Струм не спадає у режимі CV. Можливо акумулятор зношений");
    showErrLabelTmpl(STR_ERR_ACCUM_BROKEN);
    return false;
  }

  _last_current_check = _current_now;
  _dynamics_ts = millis();

  return true;
}

// -----------------------------------------------------------------------------------------------------------------------

void BattChargerContext::turnOnDcIn()
{
  digitalWrite(PIN_DC_IN_EN, HIGH);
}

void BattChargerContext::turnOffDcIn()
{
  digitalWrite(PIN_DC_IN_EN, LOW);
  digitalWrite(PIN_DC_OUT_EN, LOW);
  _is_working = false;
  _stage_handler = nullptr;
  if (_wdt_task_handle)
  {
    xTaskNotify(_wdt_task_handle, WDT_STOP, eSetBits);
    _wdt_task_handle = nullptr;
  }
}

void BattChargerContext::turnOnDcOut()
{
  _is_working = true;
  digitalWrite(PIN_DC_OUT_EN, HIGH);
}

// -----------------------------------------------------------------------------------------------------------------------

uint16_t BattChargerContext::getPwmStepByDiffVolt(float voltage_diff)
{
  const float abs_diff = fabsf(voltage_diff);

  if (abs_diff > 1.0f)
    return 50;

  if (abs_diff > 0.5f)
    return 20;

  if (abs_diff > 0.15f)
    return 5;

  return 1;
}

void BattChargerContext::incOutVoltagePwm(uint16_t inc_step)
{
  const int next_val = _vout_pwm_duty + inc_step;
  if (next_val > MAX_VOUT_PWM_DUTY)
    _vout_pwm_duty = MAX_VOUT_PWM_DUTY;
  else
    _vout_pwm_duty += inc_step;

  if (!ledcWrite(PIN_VOUT_PWM, _vout_pwm_duty))
    showErrLabelTmpl(STR_ERR_PWM);
}

void BattChargerContext::decOutVoltagePwm(uint16_t dec_step)
{
  const int next_val = _vout_pwm_duty - dec_step;
  if (next_val < 0)
    _vout_pwm_duty = 0;
  else
    _vout_pwm_duty -= dec_step;

  if (!ledcWrite(PIN_VOUT_PWM, _vout_pwm_duty))
    showErrLabelTmpl(STR_ERR_PWM);
}

// -----------------------------------------------------------------------------------------------------------------------

bool BattChargerContext::checkOutVoltageDiff()
{
  const float diff = fabsf(_ads_out_voltage - _ina_out_voltage);

  if (diff < MAX_VOLT_DIFF)
  {
    if (_volt_alarm)
    {
      log_i("Напруги вирівнялись тривогу скинуто");
      _volt_alarm = false;
    }

    return true;
  }

  // При першому виявленому відхиленні вмикаємо тривогу
  if (!_volt_alarm)
  {
    _volt_alarm = true;
    _volt_alarm_ts = millis();
    log_i("Виявлено розбіжність напруги на датчиках %.3f В", diff);
    return true;
  }

  // Тривога триває
  if (millis() - _volt_alarm_ts < VOLT_ALARM_MS)
    return true;

  // Час вийшов, а напруги так і не вирівнялись
  log_e("Покази INA та ADS розходяться на %.3f В. Один з датчиків несправний", diff);
  showErrLabelTmpl(STR_ERR_VOLT_DIFF);
  return false;
}

// -----------------------------------------------------------------------------------------------------------------------

const char* BattChargerContext::getNameByBattType(BatType batt_type)
{
  switch (batt_type)
  {
    case BATT_TYPE_LIP:
      return STR_BAT_TYPE_HINT_LIP;

    case BATT_TYPE_HVLIP:
      return STR_BAT_TYPE_HINT_HVLIP;

    case BATT_TYPE_LIFEPO:
      return STR_BAT_TYPE_HINT_LIFEPO;

    default:
      return STR_NONE;
  }
}

// -----------------------------------------------------------------------------------------------------------------------

void BattChargerContext::wdtTask(void*)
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

  digitalWrite(PIN_DC_IN_EN, LOW);
  digitalWrite(PIN_DC_OUT_EN, LOW);
  log_e("Основна задача не відповідає. Можливо, датчики несправні. Заряджання зупинено");
  esp_restart();
}
