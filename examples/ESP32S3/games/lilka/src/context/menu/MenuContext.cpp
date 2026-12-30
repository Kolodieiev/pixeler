#include "MenuContext.h"
//
#include "../WidgetCreator.h"
#include "./res/joystick.h"
#include "./res/settings.h"
#include "./res/wifi_ico.h"
#include "context/games/GameListContext.h"
#include "context/pref/PrefSelectContext.h"
#include "context/wifi/WiFiContext.h"
#include "manager/UsbManager.h"
#include "widget/layout/EmptyLayout.h"
#include "widget/menu/item/MenuItem.h"

static constexpr uint8_t MENU_ICON_SIZE{35};

static const char STR_GAME_ITEM[] = "Ігри";
static const char STR_WIFI_ITEM[] = "Підключення";
static constexpr char MENU_UNKNOWN_CONTEXT_PREFIX[] = "Невідомий ідентифікатор контексту: ";

uint8_t MenuContext::_last_sel_item_pos;

MenuContext::MenuContext()
{
  setCpuFrequency(FREQ_MIN);
  if (_usb.isMscHostEnabled())
    _usb.disableMscHost();

  //
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);
  //
  _menu = new FixedMenu(ID_MENU);
  layout->addWidget(_menu);
  _menu->setBackColor(COLOR_MAIN_BACK);
  _menu->setWidth(UI_WIDTH - SCROLLBAR_WIDTH - DISPLAY_PADDING * 2);
  _menu->setHeight(UI_HEIGHT - DISPLAY_CUTOUT * 2 - DISPLAY_PADDING * 2);
  _menu->setItemHeight(_menu->getHeight() / MENU_ITEMS_NUM - 2);
  _menu->setPos(DISPLAY_PADDING, DISPLAY_CUTOUT + DISPLAY_PADDING);
  //
  _scrollbar = new ScrollBar(ID_SCROLLBAR);
  _scrollbar->setSliderColor(THEME_SCROLLBAR_SLIDER);
  layout->addWidget(_scrollbar);
  _scrollbar->setWidth(SCROLLBAR_WIDTH);
  _scrollbar->setHeight(_menu->getHeight());
  _scrollbar->setPos(_menu->getWidth() + _menu->getXPos(), _menu->getYPos());
  _scrollbar->setBackColor(COLOR_MAIN_BACK);

  addMenuItem(ID_ITEM_GAMES, STR_GAME_ITEM, JOYSTICK_IMG);
  addMenuItem(ID_ITEM_WIFI, STR_WIFI_ITEM, WIFI_IMG);
  addMenuItem(ID_ITEM_PREF_SEL, STR_PREFERENCES, SETTINGS_IMG);
  //
  _scrollbar->setMax(_menu->getSize());

  _menu->setCurrFocusPos(_last_sel_item_pos);
  _scrollbar->setValue(_last_sel_item_pos);
}

void MenuContext::addMenuItem(uint16_t id, const char* text, const uint16_t* icon)
{
  MenuItem* item = WidgetCreator::getMenuItem(id);
  _menu->addItem(item);

  Image* image = new Image(1);
  item->setImage(image);
  image->setTransparent(true);
  image->setWidth(MENU_ICON_SIZE);
  image->setHeight(MENU_ICON_SIZE);
  image->setSrc(icon);
  item->setLabel(WidgetCreator::getItemLabel(text, font_10x20));
}

MenuContext::~MenuContext()
{
}

bool MenuContext::loop()
{
  return true;
}

void MenuContext::update()
{
  if (_input.isHolded(BtnID::BTN_UP))
  {
    up();
  }
  else if (_input.isHolded(BtnID::BTN_DOWN))
  {
    down();
  }
  else if (_input.isReleased(BtnID::BTN_OK))
  {
    ok();
  }
}

void MenuContext::up()
{
  _menu->focusUp();
  _scrollbar->scrollUp();
}

void MenuContext::down()
{
  _menu->focusDown();
  _scrollbar->scrollDown();
}

void MenuContext::ok()
{
  const uint16_t id = _menu->getCurrItemID();
  _last_sel_item_pos = _menu->getCurrFocusPos();

  IContext* context{nullptr};

  switch (id)
  {
    case ID_ITEM_GAMES:
      context = new GameListContext();
      break;
    case ID_ITEM_WIFI:
      context = new WiFiContext();
      break;
    case ID_ITEM_PREF_SEL:
      context = new PrefSelectContext();
      break;
    default:
      log_e("%s%u", MENU_UNKNOWN_CONTEXT_PREFIX, static_cast<unsigned>(id));
      break;
  }

  if (context)
    openContext(context);
}
