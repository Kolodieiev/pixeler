#include "lua_scrollbar.h"

#include "lua_iwidget.h"
#include "lib/lua/res/lua_strs.h"
#include "widget/scrollbar/ScrollBar.h"

using namespace pixeler;

int lua_scrollbar_new(lua_State* L)
{
  const uint16_t id = luaL_checkinteger(L, 2);
  ScrollBar** widget = static_cast<ScrollBar**>(lua_newuserdata(L, sizeof(ScrollBar*)));
  *widget = new ScrollBar(id);
  luaL_getmetatable(L, STR_TYPE_NAME_SCROLLBAR);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_scrollbar_clone(lua_State* L)
{
  ScrollBar* widget = *static_cast<ScrollBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SCROLLBAR));
  const uint16_t id = luaL_checkinteger(L, 2);
  ScrollBar** clone = static_cast<ScrollBar**>(lua_newuserdata(L, sizeof(ScrollBar*)));
  *clone = widget->clone(id);
  luaL_getmetatable(L, STR_TYPE_NAME_SCROLLBAR);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_scrollbar_scroll_up(lua_State* L)
{
  ScrollBar* widget = *static_cast<ScrollBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SCROLLBAR));
  lua_pushboolean(L, widget->scrollUp());
  return 1;
}

int lua_scrollbar_scroll_down(lua_State* L)
{
  ScrollBar* widget = *static_cast<ScrollBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SCROLLBAR));
  lua_pushboolean(L, widget->scrollDown());
  return 1;
}

int lua_scrollbar_set_max(lua_State* L)
{
  ScrollBar* widget = *static_cast<ScrollBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SCROLLBAR));
  widget->setMax(luaL_checkinteger(L, 2));
  return 0;
}

int lua_scrollbar_get_max(lua_State* L)
{
  ScrollBar* widget = *static_cast<ScrollBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SCROLLBAR));
  lua_pushinteger(L, widget->getMax());
  return 1;
}

int lua_scrollbar_set_value(lua_State* L)
{
  ScrollBar* widget = *static_cast<ScrollBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SCROLLBAR));
  widget->setValue(luaL_checkinteger(L, 2));
  return 0;
}

int lua_scrollbar_get_value(lua_State* L)
{
  ScrollBar* widget = *static_cast<ScrollBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SCROLLBAR));
  lua_pushinteger(L, widget->getValue());
  return 1;
}

int lua_scrollbar_set_orientation(lua_State* L)
{
  ScrollBar* widget = *static_cast<ScrollBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SCROLLBAR));
  const lua_Integer value = luaL_checkinteger(L, 2);
  if (value < IWidget::HORIZONTAL || value > IWidget::VERTICAL)
    return luaL_argerror(L, 2, "invalid orientation");
  widget->setOrientation(static_cast<IWidget::Orientation>(value));
  return 0;
}

int lua_scrollbar_get_orientation(lua_State* L)
{
  ScrollBar* widget = *static_cast<ScrollBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SCROLLBAR));
  lua_pushinteger(L, widget->getOrientation());
  return 1;
}

int lua_scrollbar_set_slider_color(lua_State* L)
{
  ScrollBar* widget = *static_cast<ScrollBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SCROLLBAR));
  widget->setSliderColor(luaL_checkinteger(L, 2));
  return 0;
}

int lua_scrollbar_unload(lua_State* L)
{
  lua_pushnil(L);
  lua_setfield(L, LUA_REGISTRYINDEX, STR_TYPE_NAME_SCROLLBAR);
  return 0;
}

const struct luaL_Reg TYPE_METH_SCROLLBAR[] = {
    {"scrollUp", lua_scrollbar_scroll_up},
    {"scrollDown", lua_scrollbar_scroll_down},
    {"setMax", lua_scrollbar_set_max},
    {"getMax", lua_scrollbar_get_max},
    {"setValue", lua_scrollbar_set_value},
    {"getValue", lua_scrollbar_get_value},
    {"setOrientation", lua_scrollbar_set_orientation},
    {"getOrientation", lua_scrollbar_get_orientation},
    {"setSliderColor", lua_scrollbar_set_slider_color},
    {STR_LUA_WIDGET_CLONE, lua_scrollbar_clone},
    {STR_LUA_UNLOAD, lua_scrollbar_unload},
    {nullptr, nullptr},
};

void lua_init_scrollbar(lua_State* L)
{
  luaL_newmetatable(L, STR_TYPE_NAME_SCROLLBAR);
  lua_newtable(L);
  luaL_setfuncs(L, TYPE_METH_SCROLLBAR, 0);
  luaL_getmetatable(L, STR_TYPE_NAME_IWIDGET);
  lua_setmetatable(L, -2);
  lua_setfield(L, -2, STR_LUA_INDEX);
  lua_pop(L, 1);

  lua_newtable(L);
  lua_pushcfunction(L, lua_scrollbar_new);
  lua_setfield(L, -2, STR_LUA_NEW);
  lua_setglobal(L, STR_TYPE_NAME_SCROLLBAR);
}
