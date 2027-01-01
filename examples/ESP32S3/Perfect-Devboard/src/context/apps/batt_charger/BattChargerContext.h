#pragma once

#include "bus/I2C_Bus.h"
#include "context/IContext.h"
#include "lib/ads/1X15/Adafruit_ADS1X15.h"
#include "lib/ina/219/INA219.h"
#include "context/KeyboardAdapter.h"
#include "widget/menu/FixedMenu.h"
#include "widget/spinbox/SpinBox.h"
#include "widget/text/Label.h"
#include "widget/text/TextBox.h"

class BattChargerContext : public pixeler::IContext
{
public:
  BattChargerContext();
  ~BattChargerContext() override;

protected:
  virtual bool loop() override;
  virtual void update() override;

private:
  using StateHandler = void (BattChargerContext::*)();
  using ChargeStageHandler = void (BattChargerContext::*)();

  enum BatType : uint8_t
  {
    BATT_TYPE_LIP = 0,
    BATT_TYPE_HVLIP,
    BATT_TYPE_LIFEPO,
  };

  struct ProfileSetup
  {
    float max_voltage = 0.0f;
    float max_current = 0.0f;
    BatType batt_type = BATT_TYPE_LIP;
  };

  struct BatChargeProfile
  {
    float max_voltage = 0.0f;
    float min_voltage = 0.0f;
  };

  enum WidgetID : uint8_t
  {
    ID_STATE_LBL = 1,
    ID_MAX_VOLTAGE_LBL,
    ID_MAX_CURRENT_LBL,
    ID_VOLTAGE_LBL,
    ID_CURRENT_LBL,
    ID_CAPACITY_LBL,
    ID_CHARGE_TIME_LBL,
    ID_CHARG_STATE_LBL,
    ID_INSTRUCTION_LBL,
    ID_C_MENU,
    ID_MENU,
    ID_PROF_HINT_LBL,

    ID_PROF_NAME_NAME_LBL,
    ID_PROF_MAX_VOLT_LBL,
    ID_PROF_MAX_CURR_LBL,

    ID_PROF_NAME_TB,
    ID_PROF_NAME_KB,

    ID_PROF_EDIT_TITILE_LBL,
    ID_PROF_SPINBOX,
  };

  enum ItemID : uint8_t
  {
    ID_ITEM_TEMP_PROFILE = 1,
    ID_ITEM_RUN_PROFILE,
    ID_ITEM_EDIT_PROFILE,
    ID_ITEM_DELETE_PROFILE,
    ID_ITEM_NEW_PROFILE,

    ID_ITEM_PROF_EDIT_NAME,
    ID_ITEM_PROF_EDIT_VOLT,
    ID_ITEM_PROF_EDIT_CURR,
    ID_ITEM_PROF_EDIT_BATT_TYPE,

    ID_ITEM_LIP,
    ID_ITEM_HVLIP,
    ID_ITEM_LIFEPO,

    ID_ITEM_I2C_SETTINGS,
    ID_ITEM_I2C_PORT,
    ID_ITEM_I2C_SDA,
    ID_ITEM_I2C_SCL,
  };

  void loadI2cConfig();
  void saveI2cConfig();
  void releaseI2c();
  void initHardware();

  void showI2cSettingsTmpl();
  void handleI2cSettingsState();
  void toggleI2cEditItem();

  void showErrLabelTmpl(const String& msg_str);
  void handleErrState();

  void showMainTmpl();
  void handleMainState();
  void updateProfileHint();

  /**
   * @brief Повертає межі напруги для заданого типу АКБ.
   *
   * @param type Тип АКБ.
   * @return Межі напруги або нульові значення для невідомого типу.
   */
  static BatChargeProfile getVoltageLimits(BatType type);

  /**
   * @brief Завантажує та перевіряє вибраний профіль.
   *
   * @param[out] profile Параметри профілю.
   * @return true для коректного профілю, інакше false.
   */
  bool loadProfile(ProfileSetup& profile) const;

  void showProfileContextMenu();
  void hideProfileContextMenu();
  void handleProfileContextMenuState();

  void showChargeTmpl();
  void setupCharging();

  void handleChargeState();
  void handleVoltageLevelingStage();

  void handlePrechargeStage();
  void handleChargeStage();
  void handleStabilizationStage();
  bool checkVoltageDynamics();
  bool checkCurrentDynamics();

  void adjustCurrentTo(float current);
  void stabilizeVoltage();

  void showProfileEditTmpl();
  void handleProfileEditState();

  void showProfileNameDialog();
  void handleProfileNameDialogState();

  void showProfileMaxVoltDialog();
  void handleProfileMaxVoltDialogState();

  void showProfileMaxCurrDialog();
  void handleProfileMaxCurrDialogState();

  void showProfileBatTypeDialog();
  void handleProfileBatTypeDialogState();

  /**
   * @brief Зчитує показники обох датчиків і зупиняє заряджання при помилці.
   *
   * @return true, якщо показники отримано, інакше false.
   */
  bool updateReadings();
  void updateReadingsUI();
  void updateBatCapacity();
  void updateChargingTime();

  void turnOnDcIn();
  void turnOffDcIn();

  void turnOnDcOut();

  uint16_t getPwmStepByDiffVolt(float voltage_diff);
  void incOutVoltagePwm(uint16_t inc_step);
  void decOutVoltagePwm(uint16_t dec_step);

  bool checkOutVoltageDiff();

  void addInstruction(const String& text, uint8_t line_num);

  const char* getNameByBattType(BatType batt_type);

  /**
   * @brief Вимикає перетворювач за відсутності сигналу від основної задачі.
   *
   * @param arg Не використовується.
   */
  static void wdtTask(void* arg);

private:
  String _profile_edit_name;  // Глобальна змінна для простого перенесення значення між вікнами GUI
  INA219 _ina;
  Adafruit_ADS1115 _ads;
  StateHandler _state_handler{nullptr};
  ChargeStageHandler _stage_handler{nullptr};

  ProfileSetup _profile;
  ProfileSetup _profile_edit;  // Глобальна змінна для простого перенесення значення між вікнами GUI

  double _capacity_mah = 0.0;

  float _current_now = 0.0f;
  float _current_prev = 0.0f;
  float _ads_out_voltage = 0.0f;
  float _ina_out_voltage = 0.0f;
  float _bat_voltage = 0.0f;

  float _min_voltage = 0.0f;

  float _last_voltage_check = 0.0f;
  float _last_current_check = 0.0f;

  TaskHandle_t _wdt_task_handle{nullptr};
  pixeler::Label* _voltage_lbl{nullptr};
  pixeler::Label* _current_lbl{nullptr};
  pixeler::Label* _capacity_lbl{nullptr};
  pixeler::Label* _charge_state_lbl{nullptr};
  pixeler::Label* _charge_time_lbl{nullptr};

  pixeler::FixedMenu* _menu{nullptr};
  pixeler::FixedMenu* _context_menu{nullptr};

  pixeler::Label* _prof_hint_lbl{nullptr};

  pixeler::TextBox* _profile_name_tb{nullptr};
  KeyboardAdapter _input_keyboard;
  pixeler::Keyboard* _keyboard{nullptr};

  pixeler::SpinBox* _spinbox{nullptr};
  pixeler::I2C_Bus* _i2c_bus{nullptr};

  unsigned long _readings_upd_ts = 0;
  unsigned long _charg_start_ts = 0;
  unsigned long _dynamics_ts = 0;
  unsigned long _volt_alarm_ts = 0;

  uint16_t _vout_pwm_duty = 0;

  uint8_t _i2c_port = 0;
  uint8_t _i2c_sda = PIN_I2C_SDA;
  uint8_t _i2c_scl = PIN_I2C_SCL;

  bool _is_working = false;
  bool _volt_alarm = false;
  bool _pwm_attached = false;
  bool _i2c_started = false;
  bool _i2c_changed = false;
  bool _i2c_editing = false;
  bool _hw_ready = false;
};
