#pragma once

#include "context/IContext.h"
#include "widget/menu/FixedMenu.h"

using namespace pixeler;

class PrefWiFiPowerContext : public IContext
{
public:
  PrefWiFiPowerContext();
  virtual ~PrefWiFiPowerContext() override {}

protected:
  virtual bool loop() override;
  virtual void update() override;

private:
  enum WidgetId : uint8_t
  {
    ID_HEADER = 1,
    ID_MENU,
    ID_ERR_LBL,
  };

  enum Mode : uint8_t
  {
    MODE_NORMAL = 0,
    MODE_SD_UNCONN
  };

  enum ItemID : uint8_t
  {
    ITEM_ID_MIN = 1,
    ITEM_ID_MID,
    ITEM_ID_MAX
  };

  FixedMenu* _menu{nullptr};
  Mode _mode{MODE_NORMAL};

  /** @brief Показує повідомлення про відсутню карту пам'яті. */
  void showSDErrTmpl();

  /** @brief Показує рівні потужності Wi-Fi. */
  void showMainTmpl();
};
