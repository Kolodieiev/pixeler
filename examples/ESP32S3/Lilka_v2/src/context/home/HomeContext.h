#pragma once

#include "context/IContext.h"
#include "widget/text/Label.h"
#include "manager/res/BmpLoader.h"

using namespace pixeler;

class HomeContext : public IContext
{
public:
  HomeContext();
  virtual ~HomeContext() override;

protected:
  virtual bool loop() override;
  virtual void update() override;
  //
private:
  enum WidgetId : uint8_t
  {
    ID_WALLPAPER = 1,
    ID_BAT_LVL,
    ID_TIME_LBL,
    ID_DATE_LBL,
    ID_DAY_LBL,
  };

  /**
   * @brief Оновлює напругу акумулятора на екрані.
   */
  void updateBattVoltage();

private:
  Image* _batt_ico;
  Label* _batt_volt_lbl{nullptr};
  ImageResource* _wall_res{nullptr};
  unsigned long _upd_timer{0};
};
