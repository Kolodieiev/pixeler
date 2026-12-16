#include "SplashContext.h"

#include "../WidgetCreator.h"
#include "context/home/HomeContext.h"
#include "lib/neo_pixel/Adafruit_NeoPixel.h"
#include "manager/FileManager.h"
#include "manager/SettingsManager.h"
#include "manager/WiFiManager.h"

static constexpr char STR_INIT_SD[] = "Ініціалізація SD";
static constexpr char STR_INIT_PSRAM[] = "Ініціалізація PSRAM";

#define OFFSET_LBL_INFO 0
#define OFFSET_LBL_RESULT 70
#define SHOW_INIT_TIME 1500

#define LED_DATA_PIN 40
#define LED_EN_PIN 41
#define LED_COUNT 3

SplashContext::SplashContext()
{
  _display.enableBackLight();
  _start_time = millis();

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);
  //
  uint16_t y_pos{0};

  // SDCARD
  if (_fs.mount())
  {
    addLabel(OFFSET_LBL_INFO, y_pos, STR_SUCCESS, THEME_SUCCESS);

    String bright = SettingsManager::get(STR_PREF_BRIGHT);

    if (bright.isEmpty() || bright.equals(STR_VALUE_ZERO))
      _display.setBrightness(240);
    else
      _display.setBrightness(atoi(bright.c_str()));
  }
  else
  {
    addLabel(OFFSET_LBL_INFO, y_pos, STR_FAIL, THEME_ERROR);
  }

  addLabel(OFFSET_LBL_RESULT, y_pos, STR_INIT_SD, THEME_TEXT);

  y_pos += _display.getFontHeight(font_unifont) + 7;

  // PSRAM
  bool psram_ok = psramInit();
  if (psram_ok)
    addLabel(OFFSET_LBL_INFO, y_pos, STR_SUCCESS, THEME_SUCCESS);
  else
    addLabel(OFFSET_LBL_INFO, y_pos, STR_FAIL, THEME_ERROR);

  addLabel(OFFSET_LBL_RESULT, y_pos, STR_INIT_PSRAM, THEME_TEXT);

  blinkLED();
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
      if (wifi_autoconn.equals(STR_VALUE_ONE))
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

void SplashContext::blinkLED()
{
  String led_greet_str = SettingsManager::get(STR_PREF_LED_GREET);
  if (led_greet_str.isEmpty() || led_greet_str.equals(STR_VALUE_ZERO))
    return;

  pinMode(LED_EN_PIN, OUTPUT);
  digitalWrite(LED_EN_PIN, HIGH);

  Adafruit_NeoPixel strip(LED_COUNT, LED_DATA_PIN, NEO_GRB + NEO_KHZ800);
  strip.setBrightness(110);
  strip.begin();

  strip.clear();
  strip.setPixelColor(0, THEME_LED_START_FIRST);
  strip.show();
  delay(200);

  strip.clear();
  for (int i = 0; i < 2; i++)
    strip.setPixelColor(i, THEME_LED_START_SECOND);
  strip.show();
  delay(200);

  for (int i = 0; i < LED_COUNT; i++)
    strip.setPixelColor(i, THEME_LED_START_DONE);
  strip.show();
  delay(200);

  digitalWrite(LED_EN_PIN, LOW);
  pinMode(LED_EN_PIN, INPUT);
  pinMode(LED_DATA_PIN, INPUT);
}
