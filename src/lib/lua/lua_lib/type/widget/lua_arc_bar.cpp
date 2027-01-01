#include "lua_arc_bar.h"

#include "./lua_iwidget.h"
#include "lib/lua/lua_lib/helper/lua_helper.h"
#include "lib/lua/res/lua_strs.h"
#include "widget/arc/ArcBar.h"

using namespace pixeler;

int lua_arc_new(lua_State* L)
{
  const uint16_t id = luaL_checkinteger(L, 2);
  ArcBar** widget = static_cast<ArcBar**>(lua_newuserdata(L, sizeof(ArcBar*)));
  *widget = new ArcBar(id);
  luaL_getmetatable(L, STR_TYPE_NAME_ARC_BAR);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_arc_clone(lua_State* L)
{
  ArcBar* arc = *static_cast<ArcBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_ARC_BAR));
  const uint16_t id = luaL_checkinteger(L, 2);
  ArcBar* clone = arc->clone(id);

  ArcBar** arc_clone = static_cast<ArcBar**>(lua_newuserdata(L, sizeof(ArcBar*)));
  *arc_clone = clone;
  luaL_getmetatable(L, STR_TYPE_NAME_ARC_BAR);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_arc_set_range(lua_State* L)
{
  ArcBar* arc = *static_cast<ArcBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_ARC_BAR));
  const int32_t min = luaL_checkinteger(L, 2);
  const int32_t max = luaL_checkinteger(L, 3);
  arc->setRange(min, max);
  return 0;
}

int lua_arc_get_min(lua_State* L)
{
  ArcBar* arc = *static_cast<ArcBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_ARC_BAR));
  lua_pushinteger(L, arc->getMin());
  return 1;
}

int lua_arc_get_max(lua_State* L)
{
  ArcBar* arc = *static_cast<ArcBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_ARC_BAR));
  lua_pushinteger(L, arc->getMax());
  return 1;
}

int lua_arc_set_value(lua_State* L)
{
  ArcBar* arc = *static_cast<ArcBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_ARC_BAR));
  arc->setValue(luaL_checkinteger(L, 2));
  return 0;
}

int lua_arc_get_value(lua_State* L)
{
  ArcBar* arc = *static_cast<ArcBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_ARC_BAR));
  lua_pushinteger(L, arc->getValue());
  return 1;
}

int lua_arc_set_angles(lua_State* L)
{
  ArcBar* arc = *static_cast<ArcBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_ARC_BAR));
  const float start_deg = static_cast<float>(luaL_checknumber(L, 2));
  const float sweep_deg = static_cast<float>(luaL_checknumber(L, 3));
  arc->setAngles(start_deg, sweep_deg);
  return 0;
}

int lua_arc_set_thickness(lua_State* L)
{
  ArcBar* arc = *static_cast<ArcBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_ARC_BAR));
  arc->setThickness(luaL_checkinteger(L, 2));
  return 0;
}

int lua_arc_get_thickness(lua_State* L)
{
  ArcBar* arc = *static_cast<ArcBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_ARC_BAR));
  lua_pushinteger(L, arc->getThickness());
  return 1;
}

int lua_arc_set_track_color(lua_State* L)
{
  ArcBar* arc = *static_cast<ArcBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_ARC_BAR));
  arc->setTrackColor(luaL_checkinteger(L, 2));
  return 0;
}

int lua_arc_set_fill_color(lua_State* L)
{
  ArcBar* arc = *static_cast<ArcBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_ARC_BAR));
  arc->setFillColor(luaL_checkinteger(L, 2));
  return 0;
}

int lua_arc_set_text_color(lua_State* L)
{
  ArcBar* arc = *static_cast<ArcBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_ARC_BAR));
  arc->setTextColor(luaL_checkinteger(L, 2));
  return 0;
}

int lua_arc_set_font(lua_State* L)
{
  ArcBar* arc = *static_cast<ArcBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_ARC_BAR));
  arc->setFont(fontNameToFont(luaL_checkstring(L, 2)));
  return 0;
}

int lua_arc_set_text_size(lua_State* L)
{
  ArcBar* arc = *static_cast<ArcBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_ARC_BAR));
  arc->setTextSize(luaL_checkinteger(L, 2));
  return 0;
}

int lua_arc_set_unit(lua_State* L)
{
  ArcBar* arc = *static_cast<ArcBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_ARC_BAR));
  arc->setUnit(luaL_checkstring(L, 2));
  return 0;
}

int lua_arc_set_label(lua_State* L)
{
  ArcBar* arc = *static_cast<ArcBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_ARC_BAR));
  arc->setLabel(luaL_checkstring(L, 2));
  return 0;
}

int lua_arc_set_show_value(lua_State* L)
{
  ArcBar* arc = *static_cast<ArcBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_ARC_BAR));
  arc->setShowValue(lua_toboolean(L, 2));
  return 0;
}

int lua_arc_set_round_caps(lua_State* L)
{
  ArcBar* arc = *static_cast<ArcBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_ARC_BAR));
  arc->setRoundCaps(lua_toboolean(L, 2));
  return 0;
}

int lua_arc_set_padding(lua_State* L)
{
  ArcBar* arc = *static_cast<ArcBar**>(luaL_checkudata(L, 1, STR_TYPE_NAME_ARC_BAR));
  arc->setPadding(luaL_checkinteger(L, 2));
  return 0;
}

int lua_arc_unload(lua_State* L)
{
  lua_pushnil(L);
  lua_setfield(L, LUA_REGISTRYINDEX, STR_TYPE_NAME_ARC_BAR);
  return 0;
}

const struct luaL_Reg TYPE_METH_ARC_BAR[] = {
    {"setRange", lua_arc_set_range},
    {"getMin", lua_arc_get_min},
    {"getMax", lua_arc_get_max},
    {"setValue", lua_arc_set_value},
    {"getValue", lua_arc_get_value},
    {"setAngles", lua_arc_set_angles},
    {"setThickness", lua_arc_set_thickness},
    {"getThickness", lua_arc_get_thickness},
    {"setTrackColor", lua_arc_set_track_color},
    {"setFillColor", lua_arc_set_fill_color},
    {"setTextColor", lua_arc_set_text_color},
    {"setFont", lua_arc_set_font},
    {"setTextSize", lua_arc_set_text_size},
    {"setUnit", lua_arc_set_unit},
    {"setLabel", lua_arc_set_label},
    {"setShowValue", lua_arc_set_show_value},
    {"setRoundCaps", lua_arc_set_round_caps},
    {"setPadding", lua_arc_set_padding},
    {STR_LUA_WIDGET_CLONE, lua_arc_clone},
    {STR_LUA_UNLOAD, lua_arc_unload},
    {nullptr, nullptr},
};

void lua_init_arc_bar(lua_State* L)
{
  luaL_newmetatable(L, STR_TYPE_NAME_ARC_BAR);
  lua_newtable(L);
  luaL_setfuncs(L, TYPE_METH_ARC_BAR, 0);
  luaL_getmetatable(L, STR_TYPE_NAME_IWIDGET);
  lua_setmetatable(L, -2);
  lua_setfield(L, -2, STR_LUA_INDEX);
  lua_pop(L, 1);

  lua_newtable(L);
  lua_pushcfunction(L, lua_arc_new);
  lua_setfield(L, -2, STR_LUA_NEW);
  lua_setglobal(L, STR_TYPE_NAME_ARC_BAR);
}
