#include "lua_combo_item.h"

#include "lua_menu_item.h"
#include "lib/lua/res/lua_strs.h"
#include "widget/menu/item/ComboItem.h"

using namespace pixeler;

int lua_combo_item_new(lua_State* L)
{
  const uint16_t id = luaL_checkinteger(L, 2);
  ComboItem** item = static_cast<ComboItem**>(lua_newuserdata(L, sizeof(ComboItem*)));
  *item = new ComboItem(id);
  luaL_getmetatable(L, STR_TYPE_NAME_COMBO_ITEM);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_combo_item_clone(lua_State* L)
{
  ComboItem* item = *static_cast<ComboItem**>(luaL_checkudata(L, 1, STR_TYPE_NAME_COMBO_ITEM));
  const uint16_t id = luaL_checkinteger(L, 2);
  ComboItem** clone = static_cast<ComboItem**>(lua_newuserdata(L, sizeof(ComboItem*)));
  *clone = item->clone(id);
  luaL_getmetatable(L, STR_TYPE_NAME_COMBO_ITEM);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_combo_item_set_range(lua_State* L)
{
  ComboItem* item = *static_cast<ComboItem**>(luaL_checkudata(L, 1, STR_TYPE_NAME_COMBO_ITEM));
  luaL_checktype(L, 2, LUA_TTABLE);
  const size_t count = lua_rawlen(L, 2);
  if (count == 0 || count > UINT16_MAX)
    return luaL_argerror(L, 2, "очікується непорожній список рядків");

  for (size_t i = 1; i <= count; ++i)
  {
    lua_rawgeti(L, 2, i);
    if (lua_type(L, -1) != LUA_TSTRING)
      return luaL_argerror(L, 2, "список повинен містити лише рядки");
    lua_pop(L, 1);
  }

  std::vector<String> range;
  range.reserve(count);
  for (size_t i = 1; i <= count; ++i)
  {
    lua_rawgeti(L, 2, i);
    range.emplace_back(lua_tostring(L, -1));
    lua_pop(L, 1);
  }
  item->setRange(range);
  return 0;
}

int lua_combo_item_select_pos(lua_State* L)
{
  ComboItem* item = *static_cast<ComboItem**>(luaL_checkudata(L, 1, STR_TYPE_NAME_COMBO_ITEM));
  item->selectPos(luaL_checkinteger(L, 2));
  return 0;
}

int lua_combo_item_get_pos(lua_State* L)
{
  ComboItem* item = *static_cast<ComboItem**>(luaL_checkudata(L, 1, STR_TYPE_NAME_COMBO_ITEM));
  lua_pushinteger(L, item->getPos());
  return 1;
}

int lua_combo_item_scroll_up(lua_State* L)
{
  ComboItem* item = *static_cast<ComboItem**>(luaL_checkudata(L, 1, STR_TYPE_NAME_COMBO_ITEM));
  item->scrollUp();
  return 0;
}

int lua_combo_item_scroll_down(lua_State* L)
{
  ComboItem* item = *static_cast<ComboItem**>(luaL_checkudata(L, 1, STR_TYPE_NAME_COMBO_ITEM));
  item->scrollDown();
  return 0;
}

int lua_combo_item_unload(lua_State* L)
{
  lua_pushnil(L);
  lua_setfield(L, LUA_REGISTRYINDEX, STR_TYPE_NAME_COMBO_ITEM);
  return 0;
}

const struct luaL_Reg TYPE_METH_COMBO_ITEM[] = {
    {"setRange", lua_combo_item_set_range},
    {"selectPos", lua_combo_item_select_pos},
    {"getPos", lua_combo_item_get_pos},
    {"scrollUp", lua_combo_item_scroll_up},
    {"scrollDown", lua_combo_item_scroll_down},
    {STR_LUA_WIDGET_CLONE, lua_combo_item_clone},
    {STR_LUA_UNLOAD, lua_combo_item_unload},
    {nullptr, nullptr},
};

void lua_init_combo_item(lua_State* L)
{
  luaL_newmetatable(L, STR_TYPE_NAME_COMBO_ITEM);
  lua_newtable(L);
  luaL_setfuncs(L, TYPE_METH_COMBO_ITEM, 0);
  luaL_getmetatable(L, STR_TYPE_NAME_MENU_ITEM);
  lua_setmetatable(L, -2);
  lua_setfield(L, -2, STR_LUA_INDEX);
  lua_pop(L, 1);

  lua_newtable(L);
  lua_pushcfunction(L, lua_combo_item_new);
  lua_setfield(L, -2, STR_LUA_NEW);
  lua_setglobal(L, STR_TYPE_NAME_COMBO_ITEM);
}
