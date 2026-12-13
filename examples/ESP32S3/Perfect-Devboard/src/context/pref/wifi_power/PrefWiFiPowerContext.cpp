#include "PrefWiFiPowerContext.h"

#include "../../WidgetCreator.h"
#include "../PrefSelectContext.h"
#include "manager/SettingsManager.h"
#include "manager/WiFiManager.h"

static constexpr const char* PREF_WIFI_POWER_LABELS[]{"Мінімальна", "Середня", "Максимальна"};

PrefWiFiPowerContext::PrefWiFiPowerContext()
{
  if (!_fs.isMounted())
  {
    showSDErrTmpl();
    return;
  }

  showMainTmpl();
}

void PrefWiFiPowerContext::showSDErrTmpl()
{
  _mode = MODE_SD_UNCONN;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);
  layout->addWidget(WidgetCreator::getStatusMsgLable(ID_ERR_LBL, STR_SD_ERR));
}

void PrefWiFiPowerContext::showMainTmpl()
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  layout->addWidget(WidgetCreator::getWindowHeader(ID_HEADER, STR_WIFI_POWER));
  //
  _menu = new FixedMenu(ID_MENU);
  layout->addWidget(_menu);
  _menu->setBackColor(COLOR_MENU_ITEM);
  _menu->setWidth(UI_WIDTH - SCROLLBAR_WIDTH - 2);
  _menu->setHeight(UI_HEIGHT);
  _menu->setItemHeight((_menu->getHeight() - 2) / 5);
  for (uint8_t i = 0; i < sizeof(PREF_WIFI_POWER_LABELS) / sizeof(PREF_WIFI_POWER_LABELS[0]); ++i)
  {
    MenuItem* item = WidgetCreator::getMenuItem(ITEM_ID_MIN + i);
    _menu->addItem(item);
    item->setLabel(WidgetCreator::getItemLabel(PREF_WIFI_POWER_LABELS[i], font_10x20));
  }
}

bool PrefWiFiPowerContext::loop()
{
  return true;
}

void PrefWiFiPowerContext::update()
{
  if (_mode == MODE_SD_UNCONN)
  {
    if (_input.isReleased(BtnID::BTN_BACK))
      openContext(new PrefSelectContext());

    return;
  }

  if (_input.isReleased(BtnID::BTN_OK))
  {
    const uint16_t power = _menu->getCurrItemID() - 1;

    //TODO: WiFiManager::savePower не повідомляє про помилку застосування потужності до увімкненого модуля.
    if (!_wifi.savePower(static_cast<WiFiManager::WiFiPowerLevel>(power)))
    {
      showToast(STR_FAIL);
      return;
    }

    showToast(STR_SUCCESS);
  }
  else if (_input.isReleased(BtnID::BTN_BACK))
  {
    openContext(new PrefSelectContext());
  }
  else if (_input.isHolded(BtnID::BTN_UP))
  {
    _menu->focusUp();
  }
  else if (_input.isHolded(BtnID::BTN_DOWN))
  {
    _menu->focusDown();
  }
}
