#include "ChessContext.h"

#include "../../WidgetCreator.h"
#include "ClientChessContext.h"
#include "LocalChessContext.h"
#include "PrefChessContext.h"
#include "ServerChessContext.h"
#include "context/games/GameListContext.h"

namespace chess
{
  static constexpr uint16_t ID_MENU{1};
  static constexpr uint16_t ID_ITEM_ONE_PLAYER{1};
  static constexpr uint16_t ID_ITEM_TWO_PLAYERS{2};
  static constexpr uint16_t ID_ITEM_CLIENT{3};
  static constexpr uint16_t ID_ITEM_SERVER{4};
  static constexpr uint16_t ID_ITEM_PREFS{5};
  static constexpr uint16_t ID_ITEM_EASY{6};
  static constexpr uint16_t ID_ITEM_NORMAL{7};
  static constexpr uint8_t MENU_ROWS{5};
  static constexpr uint8_t ROW_HEIGHT_REDUCTION{2};
  static constexpr uint8_t ONE_PLAYER{1};
  static constexpr uint8_t TWO_PLAYERS{2};
  static constexpr char EASY_LABEL[] = "Легкий";
  static constexpr char NORMAL_LABEL[] = "Звичайний";

  ChessContext::ChessContext()
  {
    setCpuFrequency(FREQ_MIN);

    EmptyLayout* layout = WidgetCreator::getEmptyLayout();
    setLayout(layout);

    _menu = new FixedMenu(ID_MENU);
    layout->addWidget(_menu);
    _menu->setBackColor(COLOR_MAIN_BACK);
    _menu->setWidth(UI_WIDTH);
    _menu->setHeight(UI_HEIGHT - DISPLAY_CUTOUT * 2);
    _menu->setPos(0, DISPLAY_CUTOUT);
    _menu->setItemHeight(_menu->getHeight() / MENU_ROWS - ROW_HEIGHT_REDUCTION);
    _menu->setLooped(true);
    showMainMenu();
  }

  bool ChessContext::loop()
  {
    return true;
  }

  void ChessContext::update()
  {
    (this->*_state_handler)();
  }

  void ChessContext::addMenuItem(uint16_t id, const char* text)
  {
    MenuItem* item = WidgetCreator::getMenuItem(id);
    _menu->addItem(item);
    item->setLabel(WidgetCreator::getItemLabel(text, font_10x20));
  }

  void ChessContext::showMainMenu()
  {
    _menu->delWidgets();
    addMenuItem(ID_ITEM_ONE_PLAYER, STR_MODE_ONE_PL);
    addMenuItem(ID_ITEM_TWO_PLAYERS, STR_MODE_TWO_PL);
    addMenuItem(ID_ITEM_CLIENT, STR_MODE_CLIENT);
    addMenuItem(ID_ITEM_SERVER, STR_MODE_SERVER);
    addMenuItem(ID_ITEM_PREFS, STR_PREFERENCES);
    _state_handler = &ChessContext::handleMainInput;
  }

  void ChessContext::showDifficultyMenu()
  {
    _menu->delWidgets();
    addMenuItem(ID_ITEM_EASY, EASY_LABEL);
    addMenuItem(ID_ITEM_NORMAL, NORMAL_LABEL);
    _state_handler = &ChessContext::handleDifficultyInput;
  }

  ChessContext::MenuAction ChessContext::readMenuAction()
  {
    if (_input.isHolded(BtnID::BTN_UP))
      _menu->focusUp();
    else if (_input.isHolded(BtnID::BTN_DOWN))
      _menu->focusDown();
    else if (_input.isReleased(BtnID::BTN_OK))
      return MenuAction::SELECT;
    else if (_input.isReleased(BtnID::BTN_BACK))
      return MenuAction::BACK;

    return MenuAction::NONE;
  }

  void ChessContext::handleMainInput()
  {
    const MenuAction action = readMenuAction();
    if (action == MenuAction::NONE)
      return;

    if (action == MenuAction::BACK)
    {
      openContext(new GameListContext());
      return;
    }

    switch (_menu->getCurrItemID())
    {
      case ID_ITEM_ONE_PLAYER:
        showDifficultyMenu();
        break;

      case ID_ITEM_TWO_PLAYERS:
        openContext(new LocalChessContext(TWO_PLAYERS));
        break;

      case ID_ITEM_CLIENT:
        openContext(new ClientChessContext());
        break;

      case ID_ITEM_SERVER:
        openContext(new ServerChessContext());
        break;

      case ID_ITEM_PREFS:
        openContext(new PrefChessContext());
        break;
    }
  }

  void ChessContext::handleDifficultyInput()
  {
    const MenuAction action = readMenuAction();
    if (action == MenuAction::BACK)
    {
      showMainMenu();
    }
    else if (action == MenuAction::SELECT)
    {
      const AIChessScene::Difficulty difficulty =
          _menu->getCurrItemID() == ID_ITEM_EASY ? AIChessScene::EASY : AIChessScene::NORMAL;
      openContext(new LocalChessContext(ONE_PLAYER, difficulty));
    }
  }
}  // namespace chess
