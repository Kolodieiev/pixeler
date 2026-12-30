#include "SokobanContext.h"
//
#include "../../WidgetCreator.h"
#include "./SceneID.h"
#include "context/games/GameListContext.h"
#include "scene/SokobanScene.h"

static constexpr uint8_t MENU_ITEMS_NUM{10};
static constexpr uint8_t LEVEL_NUM{70};
static constexpr char STR_LVL[]{"Рівень "};

namespace sokoban
{
  SokobanContext::SokobanContext()
  {
    setCpuFrequency(FREQ_MAX);

    EmptyLayout* layout = WidgetCreator::getEmptyLayout();
    setLayout(layout);
    showLvlMenu();
  }

  SokobanContext::~SokobanContext()
  {
    delete _scene;
  }

  bool SokobanContext::loop()
  {
    return true;
  }

  void SokobanContext::update()
  {
    if (_is_game_started)
    {
      if (!_scene->isFinished())
      {
        if (!_scene->isReleased())
        {
          _scene->update();
        }
        else
        {
          const uint8_t next_lvl = _scene->getNextSceneID();
          delete _scene;
          _scene = new SokobanScene(_stored_objs, false, next_lvl);
          _is_game_started = true;
        }
      }
      else
      {
        delete _scene;
        _scene = nullptr;
        _is_game_started = false;
        showLvlMenu();
      }
    }
    else
    {
      if (_input.isReleased(BtnID::BTN_BACK))
      {
        openContext(new GameListContext());
      }
      else if (_input.isHolded(BtnID::BTN_UP))
      {
        _lvl_menu->focusUp();
        _scrollbar->scrollUp();
      }
      else if (_input.isHolded(BtnID::BTN_DOWN))
      {
        _lvl_menu->focusDown();
        _scrollbar->scrollDown();
      }
      else if (_input.isReleased(BtnID::BTN_OK))
      {
        _prev_lvl = _lvl_menu->getCurrItemID();
        getLayout()->delWidgets();
        _scene = new SokobanScene(_stored_objs, false, _prev_lvl);
        _is_game_started = true;
      }
    }
  }

  void SokobanContext::showLvlMenu()
  {
    EmptyLayout* layout = getLayout()->castTo<EmptyLayout>();

    _lvl_menu = new FixedMenu(ID_LVL_LIST);
    layout->addWidget(_lvl_menu);
    _lvl_menu->setBackColor(COLOR_MENU_ITEM);
    _lvl_menu->setWidth(UI_WIDTH - SCROLLBAR_WIDTH);
    _lvl_menu->setHeight(UI_HEIGHT);
    _lvl_menu->setItemHeight((UI_HEIGHT - 2) / MENU_ITEMS_NUM);

    _scrollbar = new ScrollBar(ID_SCROLL);
    _scrollbar->setSliderColor(THEME_SCROLLBAR_SLIDER);
    layout->addWidget(_scrollbar);
    _scrollbar->setWidth(SCROLLBAR_WIDTH);
    _scrollbar->setHeight(UI_HEIGHT);
    _scrollbar->setPos(UI_WIDTH - SCROLLBAR_WIDTH, 0);
    _scrollbar->setBackColor(COLOR_MAIN_BACK);

    for (uint8_t i{1}; i <= LEVEL_NUM; ++i)
    {
      MenuItem* lvl_item = WidgetCreator::getMenuItem(i);
      _lvl_menu->addItem(lvl_item);

      String lbl = STR_LVL;
      lbl += i;

      Label* lvl_lbl = WidgetCreator::getItemLabel(lbl.c_str());
      lvl_item->setLabel(lvl_lbl);
      lvl_lbl->setFont(font_10x20);
    }

    _scrollbar->setMax(_lvl_menu->getSize());

    if (_prev_lvl > _lvl_menu->getSize())
      _prev_lvl = _lvl_menu->getSize();

    _lvl_menu->setCurrFocusPos(_prev_lvl - 1);
    _scrollbar->setValue(_prev_lvl - 1);
  }
}  // namespace sokoban
