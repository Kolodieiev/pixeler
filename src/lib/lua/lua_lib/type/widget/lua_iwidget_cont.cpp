#include "lua_iwidget_cont.h"

#include "./lua_iwidget.h"
#include "./lua_widget_helper.h"
#include "./lua_arc_bar.h"
#include "./lua_combo_item.h"
#include "./lua_empty_layout.h"
#include "./lua_grid_item.h"
#include "./lua_grid_menu.h"
#include "./lua_image.h"
#include "./lua_keyboard.h"
#include "./lua_keyboard_row.h"
#include "./lua_label.h"
#include "./lua_linear_layout.h"
#include "./lua_menu.h"
#include "./lua_menu_item.h"
#include "./lua_notification.h"
#include "./lua_progress.h"
#include "./lua_scrollbar.h"
#include "./lua_spin_item.h"
#include "./lua_spinbox.h"
#include "./lua_table.h"
#include "./lua_textbox.h"
#include "./lua_toggle_item.h"
#include "./lua_toggle_switch.h"
#include "lib/lua/res/lua_strs.h"
#include "widget/IWidgetContainer.h"
#include "vector"

using namespace pixeler;

void lua_push_widget_or_nil(lua_State* L, IWidget* widget)
{
  if (!widget)
  {
    lua_pushnil(L);
  }
  else
  {
    IWidget** r_widget = static_cast<IWidget**>(lua_newuserdata(L, sizeof(IWidget*)));
    *r_widget = widget;
    const char* type_name = STR_TYPE_NAME_IWIDGET;
    switch (widget->getTypeID())
    {
      case IWidget::TYPE_IMAGE: type_name = STR_TYPE_NAME_IMAGE; break;
      case IWidget::TYPE_KEYBOARD: type_name = STR_TYPE_NAME_KEYBOARD; break;
      case IWidget::TYPE_KB_ROW: type_name = STR_TYPE_NAME_KEYBOARD_ROW; break;
      case IWidget::TYPE_EMPTY_LAYOUT: type_name = STR_TYPE_NAME_EMPTY_LAYOUT; break;
      case IWidget::TYPE_MENU_ITEM: type_name = STR_TYPE_NAME_MENU_ITEM; break;
      case IWidget::TYPE_TOGGLE_ITEM: type_name = STR_TYPE_NAME_TOGGLE_ITEM; break;
      case IWidget::TYPE_SPIN_ITEM: type_name = STR_TYPE_NAME_SPIN_ITEM; break;
      case IWidget::TYPE_COMBO_ITEM: type_name = STR_TYPE_NAME_COMBO_ITEM; break;
      case IWidget::TYPE_FIX_MENU: type_name = STR_TYPE_NAME_MENU; break;
      case IWidget::TYPE_NOTIFICATION: type_name = STR_TYPE_NAME_NOTIFICATION; break;
      case IWidget::TYPE_PROGRESSBAR: type_name = STR_TYPE_NAME_PROGRESS; break;
      case IWidget::TYPE_SCROLLBAR: type_name = STR_TYPE_NAME_SCROLLBAR; break;
      case IWidget::TYPE_SPINBOX: type_name = STR_TYPE_NAME_SPINBOX; break;
      case IWidget::TYPE_LABEL: type_name = STR_TYPE_NAME_LABEL; break;
      case IWidget::TYPE_TEXTBOX: type_name = STR_TYPE_NAME_TEXTBOX; break;
      case IWidget::TYPE_TOGGLE_SWITCH: type_name = STR_TYPE_NAME_TOGGLE_SWITCH; break;
      case IWidget::TYPE_LINEAR_LAYOUT: type_name = STR_TYPE_NAME_LINEAR_LAYOUT; break;
      case IWidget::TYPE_ARC_BAR: type_name = STR_TYPE_NAME_ARC_BAR; break;
      case IWidget::TYPE_TABLE: type_name = STR_TYPE_NAME_TABLE; break;
      case IWidget::TYPE_GRID_MENU: type_name = STR_TYPE_NAME_GRID_MENU; break;
      case IWidget::TYPE_GRID_ITEM: type_name = STR_TYPE_NAME_GRID_ITEM; break;
      default: break;
    }
    luaL_getmetatable(L, type_name);
    if (lua_isnil(L, -1))
    {
      lua_pop(L, 1);
      luaL_getmetatable(L, STR_TYPE_NAME_IWIDGET);
    }
    lua_setmetatable(L, -2);
  }
}

int lua_cont_add_widget(lua_State* L)
{
  IWidgetContainer* container = *static_cast<IWidgetContainer**>(lua_check_instance(L, 1, STR_TYPE_NAME_IWIDGET_CONT));
  IWidget* widget = *static_cast<IWidget**>(lua_check_instance(L, 2, STR_TYPE_NAME_IWIDGET));
  if (container->getTypeID() == IWidget::TYPE_KEYBOARD && widget->getTypeID() != IWidget::TYPE_KB_ROW)
    return luaL_argerror(L, 2, "для клавіатури потрібен KeyboardRow");
  if (container->getTypeID() == IWidget::TYPE_KB_ROW && widget->getTypeID() != IWidget::TYPE_LABEL)
    return luaL_argerror(L, 2, "для рядка клавіатури потрібен Label");
  if ((container->getTypeID() == IWidget::TYPE_FIX_MENU || container->getTypeID() == IWidget::TYPE_GRID_MENU) &&
      widget->getTypeID() != IWidget::TYPE_MENU_ITEM &&
      widget->getTypeID() != IWidget::TYPE_TOGGLE_ITEM &&
      widget->getTypeID() != IWidget::TYPE_SPIN_ITEM &&
      widget->getTypeID() != IWidget::TYPE_COMBO_ITEM &&
      widget->getTypeID() != IWidget::TYPE_GRID_ITEM)
    return luaL_argerror(L, 2, "для меню потрібен MenuItem");
  container->addWidget(widget);
  return 0;
}

int lua_cont_delete_widget_by_id(lua_State* L)
{
  IWidgetContainer* container = *static_cast<IWidgetContainer**>(lua_check_instance(L, 1, STR_TYPE_NAME_IWIDGET_CONT));
  uint16_t id = luaL_checkinteger(L, 2);
  bool result = container->delWidgetByID(id);
  lua_pushboolean(L, result);
  return 1;
}

int lua_cont_get_widget_by_id(lua_State* L)
{
  IWidgetContainer* container = *static_cast<IWidgetContainer**>(lua_check_instance(L, 1, STR_TYPE_NAME_IWIDGET_CONT));
  uint16_t id = luaL_checkinteger(L, 2);
  IWidget* widget = container->getWidgetByID(id);
  lua_push_widget_or_nil(L, widget);
  return 1;
}

int lua_cont_get_widget_by_indx(lua_State* L)
{
  IWidgetContainer* container = *static_cast<IWidgetContainer**>(lua_check_instance(L, 1, STR_TYPE_NAME_IWIDGET_CONT));
  uint16_t indx = luaL_checkinteger(L, 2);
  IWidget* widget = container->getWidgetByIndx(indx);
  lua_push_widget_or_nil(L, widget);
  return 1;
}

int lua_cont_find_touchable_at(lua_State* L)
{
  IWidgetContainer* container = *static_cast<IWidgetContainer**>(lua_check_instance(L, 1, STR_TYPE_NAME_IWIDGET_CONT));
  uint16_t x = luaL_checkinteger(L, 2);
  uint16_t y = luaL_checkinteger(L, 3);
  IWidget* widget = container->findTouchableAt(x, y);
  lua_push_widget_or_nil(L, widget);
  return 1;
}

int lua_cont_delete_widgets(lua_State* L)
{
  IWidgetContainer* container = *static_cast<IWidgetContainer**>(lua_check_instance(L, 1, STR_TYPE_NAME_IWIDGET_CONT));
  container->delWidgets();
  return 0;
}

int lua_cont_get_size(lua_State* L)
{
  IWidgetContainer* container = *static_cast<IWidgetContainer**>(lua_check_instance(L, 1, STR_TYPE_NAME_IWIDGET_CONT));
  uint16_t size = container->getSize();
  lua_pushinteger(L, size);
  return 1;
}

int lua_cont_enable(lua_State* L)
{
  IWidgetContainer* container = *static_cast<IWidgetContainer**>(lua_check_instance(L, 1, STR_TYPE_NAME_IWIDGET_CONT));
  container->enable();
  return 0;
}

int lua_cont_disable(lua_State* L)
{
  IWidgetContainer* container = *static_cast<IWidgetContainer**>(lua_check_instance(L, 1, STR_TYPE_NAME_IWIDGET_CONT));
  container->disable();
  return 0;
}

int lua_cont_unload(lua_State* L)
{
  lua_pushnil(L);
  lua_setfield(L, LUA_REGISTRYINDEX, STR_TYPE_NAME_IWIDGET_CONT);
  return 0;
}

const struct luaL_Reg TYPE_METH_IWIDGET_CONT[] = {
    {"addWidget", lua_cont_add_widget},
    {"delWidgetByID", lua_cont_delete_widget_by_id},
    {"getWidgetByID", lua_cont_get_widget_by_id},
    {"getWidgetByIndx", lua_cont_get_widget_by_indx},
    {"findTouchableAt", lua_cont_find_touchable_at},
    {"delWidgets", lua_cont_delete_widgets},
    {"getSize", lua_cont_get_size},
    {"enable", lua_cont_enable},
    {"disable", lua_cont_disable},
    {STR_LUA_UNLOAD, lua_cont_unload},
    {nullptr, nullptr},
};

void lua_init_iwidget_cont(lua_State* L)
{
  luaL_newmetatable(L, STR_TYPE_NAME_IWIDGET_CONT);
  lua_newtable(L);
  luaL_setfuncs(L, TYPE_METH_IWIDGET_CONT, 0);
  luaL_getmetatable(L, STR_TYPE_NAME_IWIDGET);
  lua_setmetatable(L, -2);
  lua_setfield(L, -2, STR_LUA_INDEX);
  lua_pop(L, 1);
}
