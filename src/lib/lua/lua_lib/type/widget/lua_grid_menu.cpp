#include "lua_grid_menu.h"

#include "./lua_iwidget_cont.h"
#include "./lua_menu_item.h"
#include "./lua_widget_helper.h"
#include "lib/lua/res/lua_strs.h"
#include "widget/menu/GridMenu.h"

using namespace pixeler;

int lua_grid_menu_new(lua_State* L)
{
  const uint16_t id = luaL_checkinteger(L, 2);
  GridMenu** widget = static_cast<GridMenu**>(lua_newuserdata(L, sizeof(GridMenu*)));
  *widget = new GridMenu(id);
  luaL_getmetatable(L, STR_TYPE_NAME_GRID_MENU);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_grid_menu_clone(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  const uint16_t id = luaL_checkinteger(L, 2);
  GridMenu* clone = menu->clone(id);

  GridMenu** menu_clone = static_cast<GridMenu**>(lua_newuserdata(L, sizeof(GridMenu*)));
  *menu_clone = clone;
  luaL_getmetatable(L, STR_TYPE_NAME_GRID_MENU);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_grid_menu_add_item(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  MenuItem* item = *static_cast<MenuItem**>(lua_check_instance(L, 2, STR_TYPE_NAME_MENU_ITEM));
  menu->addItem(item);
  return 0;
}

int lua_grid_menu_del_widgets(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  menu->delWidgets();
  return 0;
}

int lua_grid_menu_del_widget_by_id(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  lua_pushboolean(L, menu->delWidgetByID(luaL_checkinteger(L, 2)));
  return 1;
}

int lua_grid_menu_set_columns(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  menu->setColumns(luaL_checkinteger(L, 2));
  return 0;
}

int lua_grid_menu_get_columns(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  lua_pushinteger(L, menu->getColumns());
  return 1;
}

int lua_grid_menu_set_rows(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  menu->setRows(luaL_checkinteger(L, 2));
  return 0;
}

int lua_grid_menu_get_rows(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  lua_pushinteger(L, menu->getRows());
  return 1;
}

int lua_grid_menu_set_spacing(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  menu->setSpacing(luaL_checkinteger(L, 2));
  return 0;
}

int lua_grid_menu_set_h_spacing(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  menu->setHSpacing(luaL_checkinteger(L, 2));
  return 0;
}

int lua_grid_menu_set_v_spacing(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  menu->setVSpacing(luaL_checkinteger(L, 2));
  return 0;
}

int lua_grid_menu_set_padding(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  menu->setPadding(luaL_checkinteger(L, 2));
  return 0;
}

int lua_grid_menu_focus_up(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  lua_pushboolean(L, menu->focusUp());
  return 1;
}

int lua_grid_menu_focus_down(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  lua_pushboolean(L, menu->focusDown());
  return 1;
}

int lua_grid_menu_focus_left(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  lua_pushboolean(L, menu->focusLeft());
  return 1;
}

int lua_grid_menu_focus_right(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  lua_pushboolean(L, menu->focusRight());
  return 1;
}

int lua_grid_menu_page_up(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  lua_pushboolean(L, menu->pageUp());
  return 1;
}

int lua_grid_menu_page_down(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  lua_pushboolean(L, menu->pageDown());
  return 1;
}

int lua_grid_menu_set_looped(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  menu->setLooped(lua_toboolean(L, 2));
  return 0;
}

int lua_grid_menu_set_curr_focus_pos(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  menu->setCurrFocusPos(luaL_checkinteger(L, 2));
  return 0;
}

int lua_grid_menu_get_curr_item_id(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  lua_pushinteger(L, menu->getCurrItemID());
  return 1;
}

int lua_grid_menu_get_curr_focus_pos(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  lua_pushinteger(L, menu->getCurrFocusPos());
  return 1;
}

int lua_grid_menu_get_curr_item_text(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  lua_pushstring(L, menu->getCurrItemText().c_str());
  return 1;
}

int lua_grid_menu_get_items_per_page(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  lua_pushinteger(L, menu->getItemsPerPage());
  return 1;
}

int lua_grid_menu_get_pages_count(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  lua_pushinteger(L, menu->getPagesCount());
  return 1;
}

int lua_grid_menu_get_page_num(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  lua_pushinteger(L, menu->getPageNum());
  return 1;
}

int lua_grid_menu_set_page_num(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  menu->setPageNum(luaL_checkinteger(L, 2));
  return 0;
}

int lua_grid_menu_set_touch_support(lua_State* L)
{
  GridMenu* menu = *static_cast<GridMenu**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_MENU));
  menu->setTouchSupport(lua_toboolean(L, 2));
  return 0;
}

int lua_grid_menu_unload(lua_State* L)
{
  lua_pushnil(L);
  lua_setfield(L, LUA_REGISTRYINDEX, STR_TYPE_NAME_GRID_MENU);
  return 0;
}

const struct luaL_Reg TYPE_METH_GRID_MENU[] = {
    {"addItem", lua_grid_menu_add_item},
    {"delWidgets", lua_grid_menu_del_widgets},
    {"delWidgetByID", lua_grid_menu_del_widget_by_id},
    {"setColumns", lua_grid_menu_set_columns},
    {"getColumns", lua_grid_menu_get_columns},
    {"setRows", lua_grid_menu_set_rows},
    {"getRows", lua_grid_menu_get_rows},
    {"setSpacing", lua_grid_menu_set_spacing},
    {"setHSpacing", lua_grid_menu_set_h_spacing},
    {"setVSpacing", lua_grid_menu_set_v_spacing},
    {"setPadding", lua_grid_menu_set_padding},
    {"focusUp", lua_grid_menu_focus_up},
    {"focusDown", lua_grid_menu_focus_down},
    {"focusLeft", lua_grid_menu_focus_left},
    {"focusRight", lua_grid_menu_focus_right},
    {"pageUp", lua_grid_menu_page_up},
    {"pageDown", lua_grid_menu_page_down},
    {"setLooped", lua_grid_menu_set_looped},
    {"setCurrFocusPos", lua_grid_menu_set_curr_focus_pos},
    {"getCurrItemID", lua_grid_menu_get_curr_item_id},
    {"getCurrFocusPos", lua_grid_menu_get_curr_focus_pos},
    {"getCurrItemText", lua_grid_menu_get_curr_item_text},
    {"getItemsPerPage", lua_grid_menu_get_items_per_page},
    {"getPagesCount", lua_grid_menu_get_pages_count},
    {"getPageNum", lua_grid_menu_get_page_num},
    {"setPageNum", lua_grid_menu_set_page_num},
    {"setTouchSupport", lua_grid_menu_set_touch_support},
    {STR_LUA_WIDGET_CLONE, lua_grid_menu_clone},
    {STR_LUA_UNLOAD, lua_grid_menu_unload},
    {nullptr, nullptr},
};

void lua_init_grid_menu(lua_State* L)
{
  luaL_newmetatable(L, STR_TYPE_NAME_GRID_MENU);
  lua_newtable(L);
  luaL_setfuncs(L, TYPE_METH_GRID_MENU, 0);
  luaL_getmetatable(L, STR_TYPE_NAME_IWIDGET_CONT);
  lua_setmetatable(L, -2);
  lua_setfield(L, -2, STR_LUA_INDEX);
  lua_pop(L, 1);

  lua_newtable(L);
  lua_pushcfunction(L, lua_grid_menu_new);
  lua_setfield(L, -2, STR_LUA_NEW);
  lua_setglobal(L, STR_TYPE_NAME_GRID_MENU);
}
