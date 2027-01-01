#include "PrefFileServerContext.h"

#include "../../WidgetCreator.h"
#include "../PrefSelectContext.h"
#include "manager/SettingsManager.h"

static constexpr uint8_t PREF_SERVER_LEFT_PADDING{5};
static constexpr uint8_t PREF_SERVER_TOP_PADDING{DISPLAY_CUTOUT};
static constexpr uint8_t PREF_SERVER_FIELD_SPACING{40};
static constexpr uint8_t MAX_SSID_BYTES{32};
static constexpr uint8_t MIN_PWD_BYTES{8};
static constexpr uint8_t MAX_PWD_BYTES{63};

bool PrefFileServerContext::loop()
{
  return true;
}

PrefFileServerContext::PrefFileServerContext()
{
  _ssid = SettingsManager::get(STR_PREF_FS_AP_SSID);
  _pwd = SettingsManager::get(STR_PREF_FS_AP_PWD);
  if (_ssid.isEmpty())
    _ssid = STR_DEF_SSID;
  if (_pwd.isEmpty())
    _pwd = STR_DEF_PWD;

  showMainTmpl();
}

void PrefFileServerContext::showMainTmpl()
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  //----------------------------------------------------

  _ssid_lbl = new Label(ID_LBL_SSID);
  layout->addWidget(_ssid_lbl);
  _ssid_lbl->setText(STR_AP_NAME);
  _ssid_lbl->setPos(PREF_SERVER_LEFT_PADDING, PREF_SERVER_TOP_PADDING);
  _ssid_lbl->setBackColor(COLOR_MAIN_BACK);
  _ssid_lbl->initWidthToFit();

  _ssid_txt = new TextBox(ID_TXT_SSID);
  _ssid_txt->setHintColor(THEME_INPUT_HINT);
  _ssid_txt->setBackColor(COLOR_MAIN_BACK);
  _ssid_txt->setTextColor(THEME_TEXT);
  layout->addWidget(_ssid_txt);
  _ssid_txt->setText(_ssid);
  _ssid_txt->setHPadding(5);
  _ssid_txt->setFocusBorderColor(THEME_CONTEXT_BORDER);
  _ssid_txt->setChangingBorder(true);
  _ssid_txt->setTextSize(2);
  _ssid_txt->setHeight(_ssid_txt->getHeight() + 4);
  _ssid_txt->setWidth(UI_WIDTH - PREF_SERVER_LEFT_PADDING * 2);
  _ssid_txt->setPos(PREF_SERVER_LEFT_PADDING, _ssid_lbl->getYPos() + _ssid_lbl->getHeight() + 1);

  //----------------------------------------------------

  _pwd_lbl = _ssid_lbl->clone(ID_LBL_PWD);
  layout->addWidget(_pwd_lbl);
  _pwd_lbl->setText(STR_AP_PWD);
  _pwd_lbl->initWidthToFit();
  _pwd_lbl->setPos(PREF_SERVER_LEFT_PADDING, _ssid_txt->getBottomYPos() + PREF_SERVER_FIELD_SPACING);

  _pwd_txt = _ssid_txt->clone(ID_TXT_PWD);
  layout->addWidget(_pwd_txt);
  _pwd_txt->setType(TextBox::TYPE_PASSWORD);
  _pwd_txt->setText(_pwd);
  _pwd_txt->setPos(PREF_SERVER_LEFT_PADDING, _pwd_lbl->getBottomYPos() + 1);

  if (_is_ssid_edit)
  {
    _ssid_lbl->setTextColor(THEME_TEXT_ACCENT);
    _pwd_lbl->setTextColor(THEME_TEXT);

    _ssid_txt->setFocus();
    _pwd_txt->removeFocus();
  }
  else
  {
    _ssid_lbl->setTextColor(THEME_TEXT);
    _pwd_lbl->setTextColor(THEME_TEXT_ACCENT);

    _ssid_txt->removeFocus();
    _pwd_txt->setFocus();
  }

  _mode = MODE_MAIN;
}

void PrefFileServerContext::showDialogTmpl()
{
  IWidgetContainer* layout = getLayout();
  layout->disable();
  layout->delWidgets();
  layout->setBackColor(COLOR_MAIN_BACK);

  _dialog_txt = new TextBox(ID_TXT_DIALOG);
  _dialog_txt->setHintColor(THEME_INPUT_HINT);
  layout->addWidget(_dialog_txt);
  _dialog_txt->setHPadding(5);
  _dialog_txt->setWidth(UI_WIDTH - 10);
  _dialog_txt->setHeight(40);
  _dialog_txt->setBackColor(THEME_INPUT_BACK);
  _dialog_txt->setTextColor(THEME_INPUT_TEXT);
  _dialog_txt->setTextSize(2);
  _dialog_txt->setPos(5, DISPLAY_CUTOUT);
  _dialog_txt->setCornerRadius(3);

  _dialog_txt->setText(_is_ssid_edit ? _ssid : _pwd);

  _keyboard = _input_keyboard.createDialog(ID_KEYBOARD);
  _keyboard->setPos(0, _dialog_txt->getBottomYPos() + 5);
  layout->addWidget(_keyboard);

  _mode = MODE_DIALOG;

  layout->enable();
}

void PrefFileServerContext::hideDialog()
{
  const String& dialog_res_str = _dialog_txt->getText();

  if (_is_ssid_edit)
    _ssid = dialog_res_str.isEmpty() ? STR_DEF_SSID : dialog_res_str;
  else
    _pwd = dialog_res_str.isEmpty() ? STR_DEF_PWD : dialog_res_str;

  showMainTmpl();
}

void PrefFileServerContext::changeTbFocus()
{
  if (_is_ssid_edit)
  {
    _ssid_lbl->setTextColor(THEME_TEXT);
    _pwd_lbl->setTextColor(THEME_TEXT_ACCENT);

    _ssid_txt->removeFocus();
    _pwd_txt->setFocus();
  }
  else
  {
    _ssid_lbl->setTextColor(THEME_TEXT_ACCENT);
    _pwd_lbl->setTextColor(THEME_TEXT);

    _ssid_txt->setFocus();
    _pwd_txt->removeFocus();
  }

  _is_ssid_edit = !_is_ssid_edit;
}

void PrefFileServerContext::update()
{
  if (_mode == MODE_DIALOG)
  {
    if (_input_keyboard.handleDialog(*_keyboard, *_dialog_txt) != KeyboardAdapter::Action::NONE)
      hideDialog();

    return;
  }

  if (_input.isPressed(BtnID::BTN_OK))
  {
    if (_ssid.isEmpty() || _ssid.length() > MAX_SSID_BYTES ||
        _pwd.length() < MIN_PWD_BYTES || _pwd.length() > MAX_PWD_BYTES ||
        !SettingsManager::set(STR_PREF_FS_AP_SSID, _ssid) ||
        !SettingsManager::set(STR_PREF_FS_AP_PWD, _pwd))
    {
      showToast(STR_FAIL);
      return;
    }

    openContext(new PrefSelectContext());
  }
  else if (_input.isPressed(BtnID::BTN_BACK) || _input.isReleased(BtnID::BTN_BACK))
  {
    openContext(new PrefSelectContext());
  }
  else if (_input.isHolded(BtnID::BTN_UP) || _input.isHolded(BtnID::BTN_DOWN))
  {
    changeTbFocus();
  }
  else if (_input.isReleased(BtnID::BTN_OK))
  {
    showDialogTmpl();
  }
}
