#pragma once

#include "bus/I2C_Bus.h"
#include "context/IContext.h"
#include "lib/ina/219/INA219.h"
#include "context/KeyboardAdapter.h"
#include "widget/menu/FixedMenu.h"
#include "widget/spinbox/SpinBox.h"
#include "widget/text/Label.h"
#include "widget/text/TextBox.h"

class BattTestContext : public pixeler::IContext
{
public:
  BattTestContext();
  ~BattTestContext() override;

protected:
  virtual bool loop() override;
  virtual void update() override;

private:
  using StateHandler = void (BattTestContext::*)();

  struct ProfileSetup
  {
    float min_voltage = 0.0f;
    float max_current = 0.0f;
    uint8_t fun_duty = 0;
  };

  enum WidgetID : uint8_t
  {
    ID_STATE_LBL = 1,
    ID_VOLTAGE_LBL,
    ID_MIN_VOLTAGE_LBL,
    ID_CURRENT_LBL,
    ID_MAX_CURRENT_LBL,
    ID_POWER_LBL,
    ID_CAPACITY_LBL,
    ID_TEST_TIME_LBL,
    ID_FUN_PWM_LBL,
    ID_OPA_PWM_LBL,
    ID_INSTRUCTION_LBL,
    ID_C_MENU,
    ID_MENU,
    ID_PROF_HINT_LBL,

    ID_PROF_NAME_NAME_LBL,
    ID_PROF_MIN_VOLT_LBL,
    ID_PROF_MAX_CURR_LBL,
    ID_PROF_FUN_PWM_LBL,

    ID_PROF_NAME_TB,
    ID_PROF_NAME_KB,

    ID_PROF_EDIT_TITILE_LBL,
    ID_PROF_SPINBOX,
  };

  enum ItemID : uint8_t
  {
    ID_ITEM_SELECT_PROFILE = 1,
    ID_ITEM_MANUAL_TEST,
    ID_ITEM_TEMP_PROFILE,

    ID_ITEM_RUN_PROFILE,
    ID_ITEM_EDIT_PROFILE,
    ID_ITEM_DELETE_PROFILE,
    ID_ITEM_NEW_PROFILE,

    ID_ITEM_PROF_EDIT_NAME,
    ID_ITEM_PROF_EDIT_VOLT,
    ID_ITEM_PROF_EDIT_CURR,
    ID_PROF_EDIT_FUN_ITEM,

    ID_ITEM_I2C_SETTINGS,
    ID_ITEM_I2C_PORT,
    ID_ITEM_I2C_SDA,
    ID_ITEM_I2C_SCL,
  };

private:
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

  void showContextMenu();
  void hideContextMenu();
  void handleContextMenuState();

  void showProfileSelectTmpl();
  void handleProfileSelectState();
  void updateProfileHint();
  /**
   * @brief Завантажує вибраний профіль та перевіряє його параметри.
   *
   * @param[out] profile Параметри профілю.
   * @return true, якщо профіль коректний, інакше false.
   */
  bool loadProfile(ProfileSetup& profile) const;

  void showProfileContextMenu();
  void hideProfileContextMenu();
  void handleProfileContextMenuState();

  void showManualTestTmpl();
  void handleManualTestState();

  void showTestTmpl();
  void handleTestState();

  void showProfileEditTmpl();
  void handleProfileEditState();

  void showProfileNameDialog();
  void handleProfileNameDialogState();

  void showProfileMinVoltDialog();
  void handleProfileMinVoltDialogState();

  void showProfileMaxCurrDialog();
  void handleProfileMaxCurrDialogState();

  void showProfileFunPwmDialog();
  void handleProfileFunPwmDialogState();

  void addInstruction(const String& text, uint8_t line_num);

  float readPG();

  /**
   * @brief Запускає вентилятор і відлік часу нового тесту.
   */
  void startTest();

  /**
   * @brief Вимикає навантаження та вентилятор незалежно від стану контексту.
   */
  static void disableOutputs();

  /**
   * @brief Вимикає навантаження, вентилятор і сторожову задачу.
   */
  void stopTest();

  /**
   * @brief Змінює швидкість вентилятора з урахуванням інверсії ШІМ.
   *
   * @param increase true для збільшення швидкості, false для зменшення.
   */
  void adjustFunSpeed(bool increase);

  /**
   * @brief Змінює навантаження на один крок.
   *
   * @param increase true для збільшення навантаження, false для зменшення.
   */
  void adjustLoad(bool increase);

  bool checkVoltageDiff(float bus_voltage, float pg_voltage);

  /**
   * @brief Оновлює показники та перевіряє напругу під час тесту.
   *
   * @param pg_voltage Напруга на вході PG з урахуванням подільника.
   * @return true, якщо отримано нові коректні показники, інакше false.
   */
  bool updateReadings(float pg_voltage);
  /**
   * @brief Додає до ємності заряд за інтервал між вимірами.
   *
   * @param current Виміряний струм в амперах.
   * @param elapsed_ms Тривалість інтервалу в мілісекундах.
   */
  void updateCapacity(float current, uint32_t elapsed_ms);
  void updateTestTime();
  void updateFunPwmLbl();
  void updateOpaPwmLbl();

  void adjustOpaPWM();

  /**
   * @brief Вимикає навантаження при зависанні автоматичного тесту.
   *
   * @param arg Не використовується.
   */
  static void wdtTask(void* arg);

private:
  INA219 _ina;

  String _profile_edit_name;  // Глобальна змінна для простого перенесення значення між вікнами GUI

  StateHandler _state_handler{nullptr};

  double _capacity_mah = 0.0;
  TaskHandle_t _wdt_task_handle{nullptr};
  pixeler::Label* _voltage_lbl{nullptr};
  pixeler::Label* _current_lbl{nullptr};
  pixeler::Label* _power_lbl{nullptr};
  pixeler::Label* _capacity_lbl{nullptr};
  pixeler::Label* _test_time_lbl{nullptr};

  pixeler::Label* _fun_pwm_lbl{nullptr};
  pixeler::Label* _opa_pwm_lbl{nullptr};

  pixeler::FixedMenu* _menu{nullptr};
  pixeler::FixedMenu* _context_menu{nullptr};

  pixeler::Label* _prof_hint_lbl{nullptr};

  pixeler::TextBox* _profile_name_tb{nullptr};
  KeyboardAdapter _input_keyboard;
  pixeler::Keyboard* _keyboard{nullptr};

  pixeler::SpinBox* _spinbox{nullptr};
  pixeler::I2C_Bus* _i2c_bus{nullptr};

  float _min_test_voltage;
  float _test_current = 0.0f;
  float _max_current = 0.0f;
  float _ina_bus_voltage = 0.0f;

  float _profile_edit_min_voltage = 0.0f;
  float _profile_edit_max_current = 0.0f;

  unsigned long _readings_upd_ts = 0;
  unsigned long _test_start_ts = 0;
  unsigned long _upd_test_time_ts = 0;

  uint16_t _opa_duty = 0;
  uint8_t _fun_duty = 0;

  uint8_t _profile_edit_fun_pwm = 0;
  uint8_t _i2c_port = 0;
  uint8_t _i2c_sda = PIN_I2C_SDA;
  uint8_t _i2c_scl = PIN_I2C_SCL;

  bool _pwm_attached = false;
  bool _i2c_started = false;
  bool _i2c_changed = false;
  bool _i2c_editing = false;
  bool _hw_ready = false;
};
