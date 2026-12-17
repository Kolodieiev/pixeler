#include "HomeContext.h"

#include "../WidgetCreator.h"
#include "../resources/ico/battery.h"
#include "context/menu/MenuContext.h"
#include "manager/SettingsManager.h"
#include "manager/res/JpegLoader.h"
#include "manager/res/PngLoader.h"
#include "res/def_wpp.h"
#include "util/string_util.h"
#include "util/volt_util.h"

static constexpr unsigned long UPD_DISPLAY_INTERVAL_MS{5000UL};
static constexpr uint8_t PIN_VOLT{4};
static constexpr float R_DIV_K{0.7268f};
static constexpr uint8_t SAMPLES_NUM{128};

HomeContext::HomeContext()
{
  setCpuFrequency(FREQ_MIN);

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  const String walpp_path = SettingsManager::get(STR_WALLPP_FILENAME);

  if (!walpp_path.isEmpty())
  {
    const bool png = endsWith(walpp_path.c_str(), STR_PNG_EXT) || endsWith(walpp_path.c_str(), STR_PNG_EXT_UPPER);
    if (png)
    {
      PngLoader loader;
      _wall_res = loader.load(walpp_path.c_str());
    }
    else if (endsWith(walpp_path.c_str(), STR_JPG_EXT) ||
             endsWith(walpp_path.c_str(), STR_JPEG_EXT) ||
             endsWith(walpp_path.c_str(), STR_JPG_EXT_UPPER) ||
             endsWith(walpp_path.c_str(), STR_JPEG_EXT_UPPER))
    {
      JpegLoader loader;
      _wall_res = loader.load(walpp_path.c_str());
    }
    else
    {
      BmpLoader loader;
      _wall_res = loader.load(walpp_path.c_str());
    }

    if (_wall_res)
    {
      Image* wallpp_img = new Image(ID_WALLPAPER);
      layout->addWidget(wallpp_img);
      wallpp_img->setWidth(_wall_res->getWidth());
      wallpp_img->setHeight(_wall_res->getHeight());
      wallpp_img->setTransparent(png);
      wallpp_img->setSrc(static_cast<const uint16_t*>(_wall_res->getData()));
    }
  }

  if (!_wall_res)
  {
    Image* wallpaper = new Image(ID_WALLPAPER);
    layout->addWidget(wallpaper);
    wallpaper->setWidth(UI_WIDTH);
    wallpaper->setHeight(UI_HEIGHT);
    wallpaper->setSrc(DEF_WPP_IMG);
  }

  _batt_volt_lbl = new Label(ID_BAT_LVL);
  _batt_volt_lbl->setTextColor(THEME_TEXT);
  layout->addWidget(_batt_volt_lbl);
  _batt_volt_lbl->setText(STR_EMPTY_BAT);
  _batt_volt_lbl->setWidth(ICO_BATTERY_WIDTH);
  _batt_volt_lbl->setHeight(ICO_BATTERY_HEIGHT);
  _batt_volt_lbl->setFont(font_5x7);
  _batt_volt_lbl->setAlign(Label::ALIGN_CENTER);
  _batt_volt_lbl->setGravity(Label::GRAVITY_CENTER);
  _batt_volt_lbl->setPos(UI_WIDTH - DISPLAY_PADDING - _batt_volt_lbl->getWidth() - DISPLAY_CUTOUT, DISPLAY_PADDING);
  _batt_volt_lbl->setTransparent(true);

  _batt_ico = new Image(1);
  _batt_volt_lbl->setBackImg(_batt_ico);
  _batt_ico->setWidth(_batt_volt_lbl->getWidth());
  _batt_ico->setHeight(_batt_volt_lbl->getHeight());
  _batt_ico->setSrc(ICO_BATTERY);
  _batt_ico->setTransparent(true);

  updateBattVoltage();
}

HomeContext::~HomeContext()
{
  delete _batt_ico;
  delete _wall_res;
}

bool HomeContext::loop()
{
  return true;
}

void HomeContext::update()
{
  if (_input.isReleased(BtnID::BTN_OK))
  {
    openContext(new MenuContext());
  }

  if (millis() - _upd_timer > UPD_DISPLAY_INTERVAL_MS)
  {
    _upd_timer = millis();
    updateBattVoltage();
  }
}

void HomeContext::updateBattVoltage()
{
  const float bat_voltage = readPinVoltage(PIN_VOLT, SAMPLES_NUM, R_DIV_K);
  const String volt_str = String(bat_voltage);
  _batt_volt_lbl->setText(volt_str);

  getLayout()->drawForced();
}
