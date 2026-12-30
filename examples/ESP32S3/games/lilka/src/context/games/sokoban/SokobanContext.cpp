#include "SokobanContext.h"
//
#include "../../WidgetCreator.h"
#include "./SceneID.h"
#include "context/games/GameListContext.h"
#include "scene/SokobanScene.h"

static constexpr uint8_t FIRST_LEVEL{6};
static constexpr uint8_t LAST_LEVEL{70};
static constexpr char STR_LVL[]{"Рівень "};

namespace sokoban
{
  SokobanContext::SokobanContext()
  {
    setCpuFrequency(FREQ_BALANCED);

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
        _level_pos = _lvl_menu->getCurrFocusPos();
        const uint8_t level = _lvl_menu->getCurrItemID();
        getLayout()->delWidgets();
        _scene = new SokobanScene(_stored_objs, false, level);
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
    _lvl_menu->setHeight(UI_HEIGHT - DISPLAY_CUTOUT * 2);
    _lvl_menu->setPos(0, DISPLAY_CUTOUT);
    _lvl_menu->setItemHeight((_lvl_menu->getHeight() - 2) / MENU_ITEMS_NUM);

    _scrollbar = new ScrollBar(ID_SCROLL);
    _scrollbar->setSliderColor(THEME_SCROLLBAR_SLIDER);
    layout->addWidget(_scrollbar);
    _scrollbar->setWidth(SCROLLBAR_WIDTH);
    _scrollbar->setHeight(_lvl_menu->getHeight());
    _scrollbar->setPos(UI_WIDTH - SCROLLBAR_WIDTH, DISPLAY_CUTOUT);
    _scrollbar->setBackColor(COLOR_MAIN_BACK);

    for (uint8_t i{FIRST_LEVEL}; i <= LAST_LEVEL; ++i)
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

    _lvl_menu->setCurrFocusPos(_level_pos);
    _scrollbar->setValue(_level_pos);
  }
}  // namespace sokoban
