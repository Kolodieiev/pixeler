#include "PrefChessContext.h"

#include "../../WidgetCreator.h"
#include "ChessContext.h"
#include "manager/SettingsManager.h"
#include "widget/text/TextBox.h"

namespace chess
{
  static constexpr uint16_t ID_MAIN_MENU{1};
  static constexpr uint16_t ID_DIALOG_TITLE{2};
  static constexpr uint16_t ID_DIALOG_TEXT{3};
  static constexpr uint16_t ID_DIALOG_KEYBOARD{4};
  static constexpr uint8_t MENU_ROWS{5};
  static constexpr uint8_t ROW_HEIGHT_REDUCTION{2};
  static constexpr uint8_t DIALOG_MARGIN{5};
  static constexpr uint8_t FIELD_HEIGHT{40};
  static constexpr uint8_t FIELD_TEXT_SIZE{2};
  static constexpr uint8_t FIELD_RADIUS{3};

  struct ChessSetting
  {
    const char* title;
    const char* key;
  };

  static constexpr ChessSetting SETTINGS[]{
      {STR_NICKNAME, STR_PREF_NICKNAME},
      {STR_SERV_NAME, STR_PREF_SERVER_SSID},
      {STR_SERV_PWD, STR_PREF_SERVER_PWD}};

  PrefChessContext::PrefChessContext()
  {
    setCpuFrequency(FREQ_MIN);
    showMainMenu();
  }

  bool PrefChessContext::loop()
  {
    return true;
  }

  void PrefChessContext::update()
  {
    (this->*_state_handler)();
  }

  void PrefChessContext::showMainMenu()
  {
    EmptyLayout* layout = WidgetCreator::getEmptyLayout();
    setLayout(layout);
    _keyboard = nullptr;
    _field = nullptr;

    _menu = new FixedMenu(ID_MAIN_MENU);
    layout->addWidget(_menu);
    _menu->setBackColor(COLOR_MAIN_BACK);
    _menu->setWidth(UI_WIDTH);
    _menu->setHeight(UI_HEIGHT);
    _menu->setItemHeight(UI_HEIGHT / MENU_ROWS - ROW_HEIGHT_REDUCTION);
    _menu->setLooped(true);

    uint16_t id = 1;
    for (const ChessSetting& setting : SETTINGS)
    {
      MenuItem* item = WidgetCreator::getMenuItem(id++);
      _menu->addItem(item);
      item->setLabel(WidgetCreator::getItemLabel(setting.title, font_10x20));
    }

    _state_handler = &PrefChessContext::handleMenuInput;
  }

  void PrefChessContext::handleMenuInput()
  {
    if (_input.isHolded(BtnID::BTN_UP))
      _menu->focusUp();
    else if (_input.isHolded(BtnID::BTN_DOWN))
      _menu->focusDown();
    else if (_input.isReleased(BtnID::BTN_OK))
      showSettingDialog();
    else if (_input.isReleased(BtnID::BTN_BACK))
      openContext(new ChessContext());
  }

  void PrefChessContext::showSettingDialog()
  {
    const ChessSetting& setting = SETTINGS[_menu->getCurrFocusPos()];
    _setting_key = setting.key;
    const String value = SettingsManager::get(_setting_key, STR_CHESS_GAME_DIR);

    EmptyLayout* layout = WidgetCreator::getEmptyLayout();
    setLayout(layout);
    _menu = nullptr;

    Label* title = WidgetCreator::getWindowHeader(ID_DIALOG_TITLE, setting.title);
    layout->addWidget(title);
    title->setTextColor(THEME_TEXT_ACCENT);
    title->setAutoscroll(true);

    _field = new TextBox(ID_DIALOG_TEXT);
    layout->addWidget(_field);
    _field->setHintColor(THEME_INPUT_HINT);
    _field->setText(value);
    _field->setHPadding(DIALOG_MARGIN);
    _field->setWidth(UI_WIDTH - 2 * DIALOG_MARGIN);
    _field->setHeight(FIELD_HEIGHT);
    _field->setBackColor(THEME_INPUT_BACK);
    _field->setTextColor(THEME_INPUT_TEXT);
    _field->setTextSize(FIELD_TEXT_SIZE);
    _field->setPos(DIALOG_MARGIN, title->getHeight() + DIALOG_MARGIN);
    _field->setCornerRadius(FIELD_RADIUS);

    _keyboard = _input_keyboard.createDialog(ID_DIALOG_KEYBOARD);
    layout->addWidget(_keyboard);
    _keyboard->setPos(0, _field->getYPos() + _field->getHeight() + DIALOG_MARGIN);
    _state_handler = &PrefChessContext::handleDialogInput;
  }

  void PrefChessContext::handleDialogInput()
  {
    if (_input.isHolded(BtnID::BTN_UP))
    {
      _keyboard->focusUp();
    }
    else if (_input.isHolded(BtnID::BTN_DOWN))
    {
      _keyboard->focusDown();
    }
    else if (_input.isHolded(BtnID::BTN_LEFT))
    {
      _keyboard->focusLeft();
    }
    else if (_input.isHolded(BtnID::BTN_RIGHT))
    {
      _keyboard->focusRight();
    }
    else if (_input.isReleased(BtnID::BTN_OK))
    {
      _input_keyboard.press(*_keyboard, *_field);
    }
    else if (_input.isReleased(BtnID::BTN_BACK))
    {
      _field->removeLastChar();
    }
    else if (_input.isPressed(BtnID::BTN_OK))
    {
      // TODO: Для порожнього рядка FileManager::writeFile повертає 0 без очищення файлу,
      // а SettingsManager::set повідомляє про успіх. Треба узгодити відхилення порожнього
      // вводу або SettingsManager::remove: видалення поверне стандартний пароль сервера.
      const bool saved = SettingsManager::set(_setting_key, _field->getText(), STR_CHESS_GAME_DIR);
      showMainMenu();
      showToast(saved ? STR_SUCCESS : STR_FAIL);
    }
    else if (_input.isPressed(BtnID::BTN_BACK))
    {
      showMainMenu();
    }
  }
}  // namespace chess
