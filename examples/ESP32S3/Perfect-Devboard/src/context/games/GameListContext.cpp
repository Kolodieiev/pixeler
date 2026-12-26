#include "GameListContext.h"

#include "../WidgetCreator.h"
#include "context/games/chess/ChessContext.h"
#include "lib/game/3D/config.hpp"
#if ENGINE3D_DEMO_ENABLED
#include "context/games/demo3d/Demo3DContext.h"
#endif
#include "context/games/jme/JmeLauncherContext.h"
#include "context/games/sokoban/SokobanContext.h"
#include "context/menu/MenuContext.h"
#include "icons/chess_ico.h"
#include "icons/jme_ico.h"
#include "icons/sokoban_ico.h"
#include "widget/layout/EmptyLayout.h"
#include "widget/menu/item/MenuItem.h"

static constexpr uint16_t ID_MENU{1};
static constexpr uint16_t ID_SCROLLBAR{2};
static constexpr uint16_t ID_ITEM_SOKOBAN{1};
static constexpr uint16_t ID_ITEM_CHESS{2};
static constexpr uint16_t ID_ITEM_JME{3};
#if ENGINE3D_DEMO_ENABLED
static constexpr uint16_t ID_ITEM_DEMO_3D{4};
#endif
static constexpr uint16_t ID_ICON{1};
static constexpr uint16_t ICON_SIZE{32};
static constexpr uint8_t ICON_RADIUS{5};
static constexpr uint8_t MENU_MARGIN{2};
static constexpr uint8_t MENU_PADDING{2};
static constexpr uint8_t VISIBLE_ROWS{4};
static constexpr char STR_SOKOBAN_ITEM[] = "Комірник";
static constexpr char STR_CHESS_ITEM[] = "Шахи";
static constexpr char STR_JME_ITEM[] = "Java ME";
#if ENGINE3D_DEMO_ENABLED
static constexpr char STR_DEMO_3D_ITEM[] = "3D Демо";
#endif
static constexpr char STR_UNKNOWN_CONTEXT[] = "Невідомий ідентифікатор контексту";

GameListContext::GameListContext()
{
  setCpuFrequency(FREQ_MIN);

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  _menu = new FixedMenu(ID_MENU);
  layout->addWidget(_menu);
  _menu->setBackColor(COLOR_MENU_ITEM);
  _menu->setWidth(UI_WIDTH - SCROLLBAR_WIDTH - MENU_MARGIN);
  _menu->setHeight(UI_HEIGHT - MENU_MARGIN);
  _menu->setItemHeight((_menu->getHeight() - MENU_PADDING) / VISIBLE_ROWS);

  _scrollbar = new ScrollBar(ID_SCROLLBAR);
  _scrollbar->setSliderColor(THEME_SCROLLBAR_SLIDER);
  layout->addWidget(_scrollbar);
  _scrollbar->setWidth(SCROLLBAR_WIDTH);
  _scrollbar->setHeight(UI_HEIGHT);
  _scrollbar->setPos(UI_WIDTH - SCROLLBAR_WIDTH, 0);

  addGame(ID_ITEM_JME, STR_JME_ITEM, ICO_JME.data());
  addGame(ID_ITEM_SOKOBAN, STR_SOKOBAN_ITEM, ICO_SOKOBAN);
  addGame(ID_ITEM_CHESS, STR_CHESS_ITEM, ICO_CHESS);
#if ENGINE3D_DEMO_ENABLED
  addGame(ID_ITEM_DEMO_3D, STR_DEMO_3D_ITEM, nullptr);
#endif

  _scrollbar->setMax(_menu->getSize());
}

void GameListContext::addGame(uint16_t id, const char* name, const uint16_t* icon)
{
  MenuItem* item = WidgetCreator::getMenuItem(id);
  _menu->addItem(item);

  if (icon)
  {
    Image* image = new Image(ID_ICON);
    item->setImage(image);
    image->setWidth(ICON_SIZE);
    image->setHeight(ICON_SIZE);
    image->setCornerRadius(ICON_RADIUS);
    image->setTransparent(true);
    image->setSrc(icon);
  }

  item->setLabel(WidgetCreator::getItemLabel(name, font_10x20));
}

bool GameListContext::loop()
{
  return true;
}

void GameListContext::update()
{
  if (_input.isHolded(BtnID::BTN_UP))
  {
    _menu->focusUp();
    _scrollbar->scrollUp();
  }
  else if (_input.isHolded(BtnID::BTN_DOWN))
  {
    _menu->focusDown();
    _scrollbar->scrollDown();
  }
  else if (_input.isReleased(BtnID::BTN_BACK))
  {
    openContext(new MenuContext());
  }
  else if (_input.isReleased(BtnID::BTN_OK))
  {
    switch (_menu->getCurrItemID())
    {
      case ID_ITEM_SOKOBAN:
        openContext(new sokoban::SokobanContext());
        break;

      case ID_ITEM_CHESS:
        openContext(new chess::ChessContext());
        break;

      case ID_ITEM_JME:
        openContext(new JmeLauncherContext());
        break;

#if ENGINE3D_DEMO_ENABLED
      case ID_ITEM_DEMO_3D:
        openContext(new demo3d_ctx::Demo3DContext());
        break;
#endif

      default:
        log_e("%s", STR_UNKNOWN_CONTEXT);
        break;
    }
  }
}
