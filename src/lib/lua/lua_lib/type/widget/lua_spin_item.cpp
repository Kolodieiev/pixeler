#include "lua_spin_item.h"

#include "lua_menu_item.h"
#include "lua_spinbox.h"
#include "lib/lua/res/lua_strs.h"
#include "widget/menu/item/SpinItem.h"

using namespace pixeler;

int lua_spin_item_new(lua_State* L)
{
  const uint16_t id = luaL_checkinteger(L, 2);
  SpinItem** item = static_cast<SpinItem**>(lua_newuserdata(L, sizeof(SpinItem*)));
  *item = new SpinItem(id);
  luaL_getmetatable(L, STR_TYPE_NAME_SPIN_ITEM);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_spin_item_clone(lua_State* L)
{
  SpinItem* item = *static_cast<SpinItem**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SPIN_ITEM));
  const uint16_t id = luaL_checkinteger(L, 2);
  SpinItem** clone = static_cast<SpinItem**>(lua_newuserdata(L, sizeof(SpinItem*)));
  *clone = item->clone(id);
  luaL_getmetatable(L, STR_TYPE_NAME_SPIN_ITEM);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_spin_item_set_spin(lua_State* L)
{
  SpinItem* item = *static_cast<SpinItem**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SPIN_ITEM));
  SpinBox* spin = *static_cast<SpinBox**>(luaL_checkudata(L, 2, STR_TYPE_NAME_SPINBOX));
  item->setSpin(spin);
  return 0;
}

int lua_spin_item_get_spin(lua_State* L)
{
  SpinItem* item = *static_cast<SpinItem**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SPIN_ITEM));
  SpinBox** spin = static_cast<SpinBox**>(lua_newuserdata(L, sizeof(SpinBox*)));
  *spin = item->getSpin();
  luaL_getmetatable(L, STR_TYPE_NAME_SPINBOX);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_spin_item_up(lua_State* L)
{
  SpinItem* item = *static_cast<SpinItem**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SPIN_ITEM));
  item->up();
  return 0;
}

int lua_spin_item_down(lua_State* L)
{
  SpinItem* item = *static_cast<SpinItem**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SPIN_ITEM));
  item->down();
  return 0;
}

int lua_spin_item_set_min(lua_State* L)
{
  SpinItem* item = *static_cast<SpinItem**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SPIN_ITEM));
  item->setMin(luaL_checknumber(L, 2));
  return 0;
}

int lua_spin_item_set_max(lua_State* L)
{
  SpinItem* item = *static_cast<SpinItem**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SPIN_ITEM));
  item->setMax(luaL_checknumber(L, 2));
  return 0;
}

int lua_spin_item_set_value(lua_State* L)
{
  SpinItem* item = *static_cast<SpinItem**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SPIN_ITEM));
  item->setValue(luaL_checknumber(L, 2));
  return 0;
}

int lua_spin_item_get_value(lua_State* L)
{
  SpinItem* item = *static_cast<SpinItem**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SPIN_ITEM));
  lua_pushnumber(L, item->getValue());
  return 1;
}

int lua_spin_item_unload(lua_State* L)
{
  lua_pushnil(L);
  lua_setfield(L, LUA_REGISTRYINDEX, STR_TYPE_NAME_SPIN_ITEM);
  return 0;
}

const struct luaL_Reg TYPE_METH_SPIN_ITEM[] = {
    {"setSpin", lua_spin_item_set_spin},
    {"getSpin", lua_spin_item_get_spin},
    {"up", lua_spin_item_up},
    {"down", lua_spin_item_down},
    {"setMin", lua_spin_item_set_min},
    {"setMax", lua_spin_item_set_max},
    {"setValue", lua_spin_item_set_value},
    {"getValue", lua_spin_item_get_value},
    {STR_LUA_WIDGET_CLONE, lua_spin_item_clone},
    {STR_LUA_UNLOAD, lua_spin_item_unload},
    {nullptr, nullptr},
};

void lua_init_spin_item(lua_State* L)
{
  luaL_newmetatable(L, STR_TYPE_NAME_SPIN_ITEM);
  lua_newtable(L);
  luaL_setfuncs(L, TYPE_METH_SPIN_ITEM, 0);
  luaL_getmetatable(L, STR_TYPE_NAME_MENU_ITEM);
  lua_setmetatable(L, -2);
  lua_setfield(L, -2, STR_LUA_INDEX);
  lua_pop(L, 1);

  lua_newtable(L);
  lua_pushcfunction(L, lua_spin_item_new);
  lua_setfield(L, -2, STR_LUA_NEW);
  lua_setglobal(L, STR_TYPE_NAME_SPIN_ITEM);
}
