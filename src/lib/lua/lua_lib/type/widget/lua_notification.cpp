#include "lua_notification.h"

#include "lua_iwidget.h"
#include "lua_label.h"
#include "lib/lua/lua_lib/helper/lua_helper.h"
#include "lib/lua/res/lua_strs.h"
#include "widget/notification/Notification.h"

using namespace pixeler;

int lua_notification_new(lua_State* L)
{
  const uint16_t id = luaL_checkinteger(L, 2);
  Notification** widget = static_cast<Notification**>(lua_newuserdata(L, sizeof(Notification*)));
  *widget = new Notification(id);
  luaL_getmetatable(L, STR_TYPE_NAME_NOTIFICATION);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_notification_set_title_text(lua_State* L)
{
  Notification* widget = *static_cast<Notification**>(luaL_checkudata(L, 1, STR_TYPE_NAME_NOTIFICATION));
  widget->setTitleText(luaL_checkstring(L, 2));
  return 0;
}

int lua_notification_set_msg_text(lua_State* L)
{
  Notification* widget = *static_cast<Notification**>(luaL_checkudata(L, 1, STR_TYPE_NAME_NOTIFICATION));
  widget->setMsgText(luaL_checkstring(L, 2));
  return 0;
}

int lua_notification_set_left_text(lua_State* L)
{
  Notification* widget = *static_cast<Notification**>(luaL_checkudata(L, 1, STR_TYPE_NAME_NOTIFICATION));
  widget->setLeftText(luaL_checkstring(L, 2));
  return 0;
}

int lua_notification_set_right_text(lua_State* L)
{
  Notification* widget = *static_cast<Notification**>(luaL_checkudata(L, 1, STR_TYPE_NAME_NOTIFICATION));
  widget->setRightText(luaL_checkstring(L, 2));
  return 0;
}

int lua_notification_set_text_color(lua_State* L)
{
  Notification* widget = *static_cast<Notification**>(luaL_checkudata(L, 1, STR_TYPE_NAME_NOTIFICATION));
  widget->setTextColor(luaL_checkinteger(L, 2));
  return 0;
}

int lua_notification_set_font(lua_State* L)
{
  Notification* widget = *static_cast<Notification**>(luaL_checkudata(L, 1, STR_TYPE_NAME_NOTIFICATION));
  widget->setFont(fontNameToFont(luaL_checkstring(L, 2)));
  return 0;
}

int lua_notification_set_padding(lua_State* L)
{
  Notification* widget = *static_cast<Notification**>(luaL_checkudata(L, 1, STR_TYPE_NAME_NOTIFICATION));
  widget->setPadding(luaL_checkinteger(L, 2));
  return 0;
}

int lua_notification_set_divider_color(lua_State* L)
{
  Notification* widget = *static_cast<Notification**>(luaL_checkudata(L, 1, STR_TYPE_NAME_NOTIFICATION));
  widget->setDividerColor(luaL_checkinteger(L, 2));
  return 0;
}

int lua_notification_set_show_dividers(lua_State* L)
{
  Notification* widget = *static_cast<Notification**>(luaL_checkudata(L, 1, STR_TYPE_NAME_NOTIFICATION));
  widget->setShowDividers(lua_toboolean(L, 2));
  return 0;
}

int lua_notification_center(lua_State* L)
{
  Notification* widget = *static_cast<Notification**>(luaL_checkudata(L, 1, STR_TYPE_NAME_NOTIFICATION));
  widget->center();
  return 0;
}

int lua_notification_get_title_lbl(lua_State* L)
{
  Notification* widget = *static_cast<Notification**>(luaL_checkudata(L, 1, STR_TYPE_NAME_NOTIFICATION));
  Label** label = static_cast<Label**>(lua_newuserdata(L, sizeof(Label*)));
  *label = widget->getTitleLbl();
  luaL_getmetatable(L, STR_TYPE_NAME_LABEL);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_notification_get_msg_lbl(lua_State* L)
{
  Notification* widget = *static_cast<Notification**>(luaL_checkudata(L, 1, STR_TYPE_NAME_NOTIFICATION));
  Label** label = static_cast<Label**>(lua_newuserdata(L, sizeof(Label*)));
  *label = widget->getMsgLbl();
  luaL_getmetatable(L, STR_TYPE_NAME_LABEL);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_notification_get_left_lbl(lua_State* L)
{
  Notification* widget = *static_cast<Notification**>(luaL_checkudata(L, 1, STR_TYPE_NAME_NOTIFICATION));
  Label** label = static_cast<Label**>(lua_newuserdata(L, sizeof(Label*)));
  *label = widget->getLeftLbl();
  luaL_getmetatable(L, STR_TYPE_NAME_LABEL);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_notification_get_right_lbl(lua_State* L)
{
  Notification* widget = *static_cast<Notification**>(luaL_checkudata(L, 1, STR_TYPE_NAME_NOTIFICATION));
  Label** label = static_cast<Label**>(lua_newuserdata(L, sizeof(Label*)));
  *label = widget->getRightLbl();
  luaL_getmetatable(L, STR_TYPE_NAME_LABEL);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_notification_unload(lua_State* L)
{
  lua_pushnil(L);
  lua_setfield(L, LUA_REGISTRYINDEX, STR_TYPE_NAME_NOTIFICATION);
  return 0;
}

const struct luaL_Reg TYPE_METH_NOTIFICATION[] = {
    {"setTitleText", lua_notification_set_title_text},
    {"setMsgText", lua_notification_set_msg_text},
    {"setLeftText", lua_notification_set_left_text},
    {"setRightText", lua_notification_set_right_text},
    {"setTextColor", lua_notification_set_text_color},
    {"setFont", lua_notification_set_font},
    {"setPadding", lua_notification_set_padding},
    {"setDividerColor", lua_notification_set_divider_color},
    {"setShowDividers", lua_notification_set_show_dividers},
    {"center", lua_notification_center},
    {"getTitleLbl", lua_notification_get_title_lbl},
    {"getMsgLbl", lua_notification_get_msg_lbl},
    {"getLeftLbl", lua_notification_get_left_lbl},
    {"getRightLbl", lua_notification_get_right_lbl},
    {STR_LUA_UNLOAD, lua_notification_unload},
    {nullptr, nullptr},
};

void lua_init_notification(lua_State* L)
{
  luaL_newmetatable(L, STR_TYPE_NAME_NOTIFICATION);
  lua_newtable(L);
  luaL_setfuncs(L, TYPE_METH_NOTIFICATION, 0);
  luaL_getmetatable(L, STR_TYPE_NAME_IWIDGET);
  lua_setmetatable(L, -2);
  lua_setfield(L, -2, STR_LUA_INDEX);
  lua_pop(L, 1);

  lua_newtable(L);
  lua_pushcfunction(L, lua_notification_new);
  lua_setfield(L, -2, STR_LUA_NEW);
  lua_setglobal(L, STR_TYPE_NAME_NOTIFICATION);
}
