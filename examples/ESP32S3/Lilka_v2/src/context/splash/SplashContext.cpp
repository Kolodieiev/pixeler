#include "SplashContext.h"

#include "../WidgetCreator.h"
#include "context/home/HomeContext.h"
#include "context/menu/MenuContext.h"
#include "manager/FileManager.h"
#include "manager/SettingsManager.h"
#include "manager/WiFiManager.h"

#define OFFSET_LBL_INFO 0
#define OFFSET_LBL_RESULT 70
#define SHOW_INIT_TIME 1500

SplashContext::SplashContext()
{
  _display.enableBackLight();
  _start_time = millis();

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);
  //
  uint16_t y_pos{DISPLAY_CUTOUT};

  // SDCARD
  if (_fs.mount(_display.getMutex()))
    addLabel(OFFSET_LBL_INFO, y_pos, STR_SUCCESS, THEME_SUCCESS);
  else
    addLabel(OFFSET_LBL_INFO, y_pos, STR_FAIL, THEME_ERROR);

  addLabel(OFFSET_LBL_RESULT, y_pos, "Ініціалізація SD", THEME_TEXT);

  y_pos += _display.getFontHeight(font_unifont) + 7;

  // PSRAM
  bool psram_ok = psramInit();
  if (psram_ok)
    addLabel(OFFSET_LBL_INFO, y_pos, STR_SUCCESS, THEME_SUCCESS);
  else
    addLabel(OFFSET_LBL_INFO, y_pos, STR_FAIL, THEME_ERROR);

  addLabel(OFFSET_LBL_RESULT, y_pos, "Ініціалізація PSRAM", THEME_TEXT);
}

bool SplashContext::loop()
{
  return true;
}

void SplashContext::update()
{
  if (millis() - _start_time > SHOW_INIT_TIME)
  {
    if (_fs.isMounted())
    {
      String wifi_autoconn = SettingsManager::get(STR_PREF_WIFI_AUTOCONNECT, STR_WIFI_SUBDIR);
      if (wifi_autoconn.equals("1"))
      {
        String last_ssid = SettingsManager::get(STR_PREF_WIFI_LAST_SSID, STR_WIFI_SUBDIR);
        if (!last_ssid.isEmpty())
        {
          if (_wifi.hasKnownSSID(last_ssid))
          {
            _wifi.enable();
            _wifi.tryConnectToKnown(last_ssid);
          }
        }
      }
    }

    openContext(new HomeContext());
  }
}

void SplashContext::addLabel(uint16_t x_pos, uint16_t y_pos, const char* str, uint16_t color)
{
  EmptyLayout* layout = getLayout()->castTo<EmptyLayout>();

  Label* lbl = new Label(_widget_id);
  layout->addWidget(lbl);
  lbl->setText(str);
  lbl->setBackColor(COLOR_MAIN_BACK);
  lbl->setTextColor(color);
  lbl->setPos(x_pos, y_pos);
  lbl->initWidthToFit();

  ++_widget_id;
}
