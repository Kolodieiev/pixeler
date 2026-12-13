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

static constexpr char STR_WIFI_AUTOCONNECT[] = "Автопідключення до WiFi";
static constexpr char STR_LED_GREET[] = "Привітання LED";
static constexpr char STR_FILE_SERVER[] = "Файловий сервер";
static constexpr char PREF_VALUE_ONE[] = "1";
static constexpr char PREF_VALUE_ZERO[] = "0";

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
  addMenuItem(ITEM_ID_BRIGHT, STR_BRIGHT);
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

  const String wifi_autoconn = SettingsManager::get(STR_PREF_WIFI_AUTOCONNECT, STR_WIFI_SUBDIR);
  wifi_autoconn_item->getToggle()->setOn(wifi_autoconn.equals(PREF_VALUE_ONE));

  ToggleItem* led_greet_item = wifi_autoconn_item->clone(ITEM_ID_LED_GREET);
  _menu->addItem(led_greet_item);
  led_greet_item->getLabel()->setText(STR_LED_GREET);

  const String led_greet_str = SettingsManager::get(STR_PREF_LED_GREET);
  led_greet_item->getToggle()->setOn(led_greet_str.equals(PREF_VALUE_ONE));

  //

  addMenuItem(ITEM_ID_FILE_SERVER, STR_FILE_SERVER);

  //

  addMenuItem(ITEM_ID_WIFI_POWER, STR_WIFI_POWER);

  //

  _scrollbar = new ScrollBar(ID_SCROLLBAR);
  _scrollbar->setSliderColor(THEME_SCROLLBAR_SLIDER);
  layout->addWidget(_scrollbar);
  _scrollbar->setWidth(SCROLLBAR_WIDTH);
  _scrollbar->setHeight(UI_HEIGHT);
  _scrollbar->setPos(UI_WIDTH - SCROLLBAR_WIDTH, 0);
  _scrollbar->setMax(_menu->getSize());
}

void PrefSelectContext::addMenuItem(uint16_t id, const char* text)
{
  MenuItem* item = WidgetCreator::getMenuItem(id);
  _menu->addItem(item);
  item->setLabel(WidgetCreator::getItemLabel(text, font_10x20));
}

void PrefSelectContext::toggleSetting(const char* key, const String& subdir)
{
  ToggleItem* toggle = _menu->getCurrItem()->castTo<ToggleItem>();
  const bool enabled = !toggle->isOn();
  if (SettingsManager::set(key, enabled ? PREF_VALUE_ONE : PREF_VALUE_ZERO, subdir))
    toggle->setOn(enabled);
  else
    showToast(STR_FAIL);
}

bool PrefSelectContext::loop()
{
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
  const uint16_t id = _menu->getCurrItemID();

  if (id == ITEM_ID_WIFI_AUTOCONN)
  {
    toggleSetting(STR_PREF_WIFI_AUTOCONNECT, STR_WIFI_SUBDIR);
  }
  else if (id == ITEM_ID_LED_GREET)
  {
    toggleSetting(STR_PREF_LED_GREET, emptyString);
  }
  else if (id == ITEM_ID_BRIGHT)
  {
    openContext(new PrefBrightContext());
  }
  else if (id == ITEM_ID_FILE_SERVER)
  {
    openContext(new PrefFileServerContext());
  }
  else if (id == ITEM_ID_WIFI_POWER)
  {
    openContext(new PrefWiFiPowerContext());
  }
}
