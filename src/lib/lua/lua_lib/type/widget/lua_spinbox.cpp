#include "lua_spinbox.h"

#include "lua_label.h"
#include "lib/lua/res/lua_strs.h"
#include "widget/spinbox/SpinBox.h"

using namespace pixeler;

int lua_spinbox_new(lua_State* L)
{
  const uint16_t id = luaL_checkinteger(L, 2);
  SpinBox** widget = static_cast<SpinBox**>(lua_newuserdata(L, sizeof(SpinBox*)));
  *widget = new SpinBox(id);
  luaL_getmetatable(L, STR_TYPE_NAME_SPINBOX);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_spinbox_clone(lua_State* L)
{
  SpinBox* widget = *static_cast<SpinBox**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SPINBOX));
  const uint16_t id = luaL_checkinteger(L, 2);
  SpinBox** clone = static_cast<SpinBox**>(lua_newuserdata(L, sizeof(SpinBox*)));
  *clone = widget->clone(id);
  luaL_getmetatable(L, STR_TYPE_NAME_SPINBOX);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_spinbox_up(lua_State* L)
{
  SpinBox* widget = *static_cast<SpinBox**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SPINBOX));
  widget->up();
  return 0;
}

int lua_spinbox_down(lua_State* L)
{
  SpinBox* widget = *static_cast<SpinBox**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SPINBOX));
  widget->down();
  return 0;
}

int lua_spinbox_set_min(lua_State* L)
{
  SpinBox* widget = *static_cast<SpinBox**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SPINBOX));
  widget->setMin(luaL_checknumber(L, 2));
  return 0;
}

int lua_spinbox_get_min(lua_State* L)
{
  SpinBox* widget = *static_cast<SpinBox**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SPINBOX));
  lua_pushnumber(L, widget->getMin());
  return 1;
}

int lua_spinbox_set_max(lua_State* L)
{
  SpinBox* widget = *static_cast<SpinBox**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SPINBOX));
  widget->setMax(luaL_checknumber(L, 2));
  return 0;
}

int lua_spinbox_get_max(lua_State* L)
{
  SpinBox* widget = *static_cast<SpinBox**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SPINBOX));
  lua_pushnumber(L, widget->getMax());
  return 1;
}

int lua_spinbox_set_value(lua_State* L)
{
  SpinBox* widget = *static_cast<SpinBox**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SPINBOX));
  widget->setValue(luaL_checknumber(L, 2));
  return 0;
}

int lua_spinbox_get_value(lua_State* L)
{
  SpinBox* widget = *static_cast<SpinBox**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SPINBOX));
  lua_pushnumber(L, widget->getValue());
  return 1;
}

int lua_spinbox_set_step(lua_State* L)
{
  SpinBox* widget = *static_cast<SpinBox**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SPINBOX));
  widget->setStep(luaL_checknumber(L, 2));
  return 0;
}

int lua_spinbox_get_step(lua_State* L)
{
  SpinBox* widget = *static_cast<SpinBox**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SPINBOX));
  lua_pushnumber(L, widget->getStep());
  return 1;
}

int lua_spinbox_set_type(lua_State* L)
{
  SpinBox* widget = *static_cast<SpinBox**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SPINBOX));
  const lua_Integer type = luaL_checkinteger(L, 2);
  if (type < SpinBox::TYPE_INT || type > SpinBox::TYPE_FLOAT)
    return luaL_argerror(L, 2, "invalid spin type");
  widget->setType(static_cast<SpinBox::SpinType>(type));
  return 0;
}

int lua_spinbox_get_type(lua_State* L)
{
  SpinBox* widget = *static_cast<SpinBox**>(luaL_checkudata(L, 1, STR_TYPE_NAME_SPINBOX));
  lua_pushinteger(L, widget->getType());
  return 1;
}

int lua_spinbox_unload(lua_State* L)
{
  lua_pushnil(L);
  lua_setfield(L, LUA_REGISTRYINDEX, STR_TYPE_NAME_SPINBOX);
  return 0;
}

const struct luaL_Reg TYPE_METH_SPINBOX[] = {
    {"up", lua_spinbox_up},
    {"down", lua_spinbox_down},
    {"setMin", lua_spinbox_set_min},
    {"getMin", lua_spinbox_get_min},
    {"setMax", lua_spinbox_set_max},
    {"getMax", lua_spinbox_get_max},
    {"setValue", lua_spinbox_set_value},
    {"getValue", lua_spinbox_get_value},
    {"setStep", lua_spinbox_set_step},
    {"getStep", lua_spinbox_get_step},
    {"setType", lua_spinbox_set_type},
    {"getType", lua_spinbox_get_type},
    {STR_LUA_WIDGET_CLONE, lua_spinbox_clone},
    {STR_LUA_UNLOAD, lua_spinbox_unload},
    {nullptr, nullptr},
};

void lua_init_spinbox(lua_State* L)
{
  luaL_newmetatable(L, STR_TYPE_NAME_SPINBOX);
  lua_newtable(L);
  luaL_setfuncs(L, TYPE_METH_SPINBOX, 0);
  const char* hidden_methods[] = {
      "initWidthToFit", "updateWidthToFit", "setText", "setAlign", "setGravity",
      "setAutoscroll", "setAutoscrollInFocus", "setMultiline",
  };
  for (const char* name : hidden_methods)
  {
    lua_pushboolean(L, false);
    lua_setfield(L, -2, name);
  }
  luaL_getmetatable(L, STR_TYPE_NAME_LABEL);
  lua_setmetatable(L, -2);
  lua_setfield(L, -2, STR_LUA_INDEX);
  lua_pop(L, 1);

  lua_newtable(L);
  lua_pushcfunction(L, lua_spinbox_new);
  lua_setfield(L, -2, STR_LUA_NEW);
  lua_pushinteger(L, SpinBox::TYPE_INT);
  lua_setfield(L, -2, "TYPE_INT");
  lua_pushinteger(L, SpinBox::TYPE_FLOAT);
  lua_setfield(L, -2, "TYPE_FLOAT");
  lua_setglobal(L, STR_TYPE_NAME_SPINBOX);
}
