#include "PrefSelectContext.h"

#include "../WidgetCreator.h"
#include "widget/menu/item/ToggleItem.h"
#include "widget/toggle/ToggleSwitch.h"
//
#include "bright/PrefBrightContext.h"
#include "context/menu/MenuContext.h"
#include "file_server/PrefFileServerContext.h"
#include "manager/SettingsManager.h"
#include "manager/WiFiManager.h"
#include "wifi_power/PrefWiFiPowerContext.h"

static const char STR_WIFI_AUTOCONNECT[] = "Автопідключення до WiFi";
static const char STR_LED_GREET[] = "Привітання LED";
static const char STR_FILE_SERVER[] = "Файловий сервер";

void PrefSelectContext::showSDErrTmpl()
{
  _mode = MODE_SD_UNCONN;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);
  layout->addWidget(WidgetCreator::getStatusMsgLable(ID_ERR_LBL, STR_SD_ERR));
}

PrefSelectContext::PrefSelectContext()
{
  setCpuFrequency(FREQ_MIN);

  if (!_fs.isMounted())
  {
    showSDErrTmpl();
    return;
  }

  showMainTmpl();
}

void PrefSelectContext::showMainTmpl()
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  _menu = new FixedMenu(ID_MENU);
  layout->addWidget(_menu);
  _menu->setBackColor(COLOR_MENU_ITEM);
  _menu->setWidth(UI_WIDTH - SCROLLBAR_WIDTH - 2);
  _menu->setHeight(UI_HEIGHT);
  _menu->setItemHeight((_menu->getHeight() - 2) / 5);

  //
  MenuItem* bright_item = WidgetCreator::getMenuItem(ITEM_ID_BRIGHT);
  _menu->addItem(bright_item);
  Label* bright_lbl = WidgetCreator::getItemLabel(STR_BRIGHT, font_10x20);
  bright_item->setLabel(bright_lbl);
  //
  ToggleItem* wifi_autoconn_item = new ToggleItem(ITEM_ID_WIFI_AUTOCONN);
  wifi_autoconn_item->setBackColor(COLOR_MENU_ITEM);
  _menu->addItem(wifi_autoconn_item);
  wifi_autoconn_item->setFocusBorderColor(THEME_FOCUS_BORDER);
  wifi_autoconn_item->setFocusBackColor(COLOR_FOCUS_BACK);
  wifi_autoconn_item->setChangingBorder(true);
  wifi_autoconn_item->setChangingBack(true);
  wifi_autoconn_item->setLabel(WidgetCreator::getItemLabel(STR_WIFI_AUTOCONNECT, font_10x20));
  ToggleSwitch* wifi_toggle = new ToggleSwitch(ID_TOGGLE);
  wifi_toggle->setLeverColor(THEME_TOGGLE_LEVER);
  wifi_toggle->setOnColor(THEME_TOGGLE_ON);
  wifi_toggle->setOffColor(THEME_TOGGLE_OFF);
  wifi_autoconn_item->setToggle(wifi_toggle);
  wifi_toggle->setWidth(40);
  wifi_toggle->setHeight(20);
  wifi_toggle->setCornerRadius(7);

  String wifi_autoconn = SettingsManager::get(STR_PREF_WIFI_AUTOCONNECT, STR_WIFI_SUBDIR);
  if (wifi_autoconn.equals("1"))
    wifi_autoconn_item->getToggle()->setOn(true);
  else
    wifi_autoconn_item->getToggle()->setOn(false);

  ToggleItem* led_greet_item = wifi_autoconn_item->clone(ITEM_ID_LED_GREET);
  _menu->addItem(led_greet_item);
  led_greet_item->getLabel()->setText(STR_LED_GREET);

  String led_greet_str = SettingsManager::get(STR_PREF_LED_GREET);
  if (led_greet_str.equals("1"))
    led_greet_item->getToggle()->setOn(true);
  else
    led_greet_item->getToggle()->setOn(false);

  //

  MenuItem* file_server_item = WidgetCreator::getMenuItem(ITEM_ID_FILE_SERVER);
  _menu->addItem(file_server_item);
  Label* file_server_lbl = WidgetCreator::getItemLabel(STR_FILE_SERVER, font_10x20);
  file_server_item->setLabel(file_server_lbl);

  //

  MenuItem* wifi_power_item = WidgetCreator::getMenuItem(ITEM_ID_WIFI_POWER);
  _menu->addItem(wifi_power_item);
  Label* wifi_power_lbl = WidgetCreator::getItemLabel(STR_WIFI_POWER, font_10x20);
  wifi_power_item->setLabel(wifi_power_lbl);

  //

  _scrollbar = new ScrollBar(ID_SCROLLBAR);
  _scrollbar->setSliderColor(THEME_SCROLLBAR_SLIDER);
  layout->addWidget(_scrollbar);
  _scrollbar->setWidth(SCROLLBAR_WIDTH);
  _scrollbar->setHeight(UI_HEIGHT);
  _scrollbar->setPos(UI_WIDTH - SCROLLBAR_WIDTH, 0);
  _scrollbar->setMax(_menu->getSize());
}

bool PrefSelectContext::loop()
{
  if (_mode == MODE_SUBCONTEXT)
  {
    if (!_sub_context->isReleased())
    {
      _sub_context->tick();
      return false;
    }
    else
    {
      delete _sub_context;
      _sub_context = nullptr;
      _mode = MODE_NORMAL;
      showMainTmpl();
      return true;
    }
  }

  return true;
}

void PrefSelectContext::update()
{
  if (_mode == MODE_SD_UNCONN)
  {
    if (_input.isReleased(BtnID::BTN_BACK))
      openContext(new MenuContext());

    return;
  }

  if (_input.isReleased(BtnID::BTN_OK))
  {
    ok();
  }
  else if (_input.isReleased(BtnID::BTN_BACK))
  {
    openContext(new MenuContext());
  }
  else if (_input.isHolded(BtnID::BTN_UP))
  {
    _menu->focusUp();
    _scrollbar->scrollUp();
  }
  else if (_input.isHolded(BtnID::BTN_DOWN))
  {
    _menu->focusDown();
    _scrollbar->scrollDown();
  }
}

void PrefSelectContext::ok()
{
  uint16_t id = _menu->getCurrItemID();

  if (id == ITEM_ID_WIFI_AUTOCONN)
  {
    ToggleItem* toggle = _menu->getCurrItem()->castTo<ToggleItem>();
    if (toggle->isOn())
    {
      if (SettingsManager::set(STR_PREF_WIFI_AUTOCONNECT, "0", STR_WIFI_SUBDIR))
        toggle->setOn(false);
    }
    else
    {
      if (SettingsManager::set(STR_PREF_WIFI_AUTOCONNECT, "1", STR_WIFI_SUBDIR))
        toggle->setOn(true);
    }
  }
  else if (id == ITEM_ID_LED_GREET)
  {
    ToggleItem* toggle = _menu->getCurrItem()->castTo<ToggleItem>();
    if (toggle->isOn())
    {
      if (SettingsManager::set(STR_PREF_LED_GREET, "0"))
        toggle->setOn(false);
    }
    else
    {
      if (SettingsManager::set(STR_PREF_LED_GREET, "1"))
        toggle->setOn(true);
    }
  }
  else if (id == ITEM_ID_BRIGHT)
  {
    _mode = MODE_SUBCONTEXT;
    getLayout()->delWidgets();
    _sub_context = new PrefBrightContext();
  }
  else if (id == ITEM_ID_FILE_SERVER)
  {
    _mode = MODE_SUBCONTEXT;
    getLayout()->delWidgets();
    _sub_context = new PrefFileServerContext();
  }
  else if (id == ITEM_ID_WIFI_POWER)
  {
    _mode = MODE_SUBCONTEXT;
    getLayout()->delWidgets();
    _sub_context = new PrefWiFiPowerContext();
  }
}
