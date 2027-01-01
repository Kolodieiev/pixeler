#include "lua_grid_item.h"

#include "./lua_menu_item.h"
#include "lib/lua/res/lua_strs.h"
#include "widget/menu/item/GridItem.h"

using namespace pixeler;

int lua_grid_item_new(lua_State* L)
{
  const uint16_t id = luaL_checkinteger(L, 2);
  GridItem** widget = static_cast<GridItem**>(lua_newuserdata(L, sizeof(GridItem*)));
  *widget = new GridItem(id);
  luaL_getmetatable(L, STR_TYPE_NAME_GRID_ITEM);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_grid_item_clone(lua_State* L)
{
  GridItem* item = *static_cast<GridItem**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_ITEM));
  const uint16_t id = luaL_checkinteger(L, 2);
  GridItem* clone = item->clone(id);

  GridItem** item_clone = static_cast<GridItem**>(lua_newuserdata(L, sizeof(GridItem*)));
  *item_clone = clone;
  luaL_getmetatable(L, STR_TYPE_NAME_GRID_ITEM);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_grid_item_set_spacing(lua_State* L)
{
  GridItem* item = *static_cast<GridItem**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_ITEM));
  item->setSpacing(luaL_checkinteger(L, 2));
  return 0;
}

int lua_grid_item_set_padding(lua_State* L)
{
  GridItem* item = *static_cast<GridItem**>(luaL_checkudata(L, 1, STR_TYPE_NAME_GRID_ITEM));
  item->setPadding(luaL_checkinteger(L, 2));
  return 0;
}

int lua_grid_item_unload(lua_State* L)
{
  lua_pushnil(L);
  lua_setfield(L, LUA_REGISTRYINDEX, STR_TYPE_NAME_GRID_ITEM);
  return 0;
}

const struct luaL_Reg TYPE_METH_GRID_ITEM[] = {
    {"setSpacing", lua_grid_item_set_spacing},
    {"setPadding", lua_grid_item_set_padding},
    {STR_LUA_WIDGET_CLONE, lua_grid_item_clone},
    {STR_LUA_UNLOAD, lua_grid_item_unload},
    {nullptr, nullptr},
};

void lua_init_grid_item(lua_State* L)
{
  luaL_newmetatable(L, STR_TYPE_NAME_GRID_ITEM);
  lua_newtable(L);
  luaL_setfuncs(L, TYPE_METH_GRID_ITEM, 0);
  luaL_getmetatable(L, STR_TYPE_NAME_MENU_ITEM);
  lua_setmetatable(L, -2);
  lua_setfield(L, -2, STR_LUA_INDEX);
  lua_pop(L, 1);

  lua_newtable(L);
  lua_pushcfunction(L, lua_grid_item_new);
  lua_setfield(L, -2, STR_LUA_NEW);
  lua_setglobal(L, STR_TYPE_NAME_GRID_ITEM);
}
