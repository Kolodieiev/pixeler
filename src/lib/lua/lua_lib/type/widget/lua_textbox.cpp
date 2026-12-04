#include "lua_textbox.h"

#include "lua_label.h"
#include "lib/lua/res/lua_strs.h"
#include "widget/text/TextBox.h"

using namespace pixeler;

int lua_textbox_new(lua_State* L)
{
  const uint16_t id = luaL_checkinteger(L, 2);
  TextBox** widget = static_cast<TextBox**>(lua_newuserdata(L, sizeof(TextBox*)));
  *widget = new TextBox(id);
  luaL_getmetatable(L, STR_TYPE_NAME_TEXTBOX);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_textbox_clone(lua_State* L)
{
  TextBox* widget = *static_cast<TextBox**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TEXTBOX));
  const uint16_t id = luaL_checkinteger(L, 2);
  TextBox** clone = static_cast<TextBox**>(lua_newuserdata(L, sizeof(TextBox*)));
  *clone = widget->clone(id);
  luaL_getmetatable(L, STR_TYPE_NAME_TEXTBOX);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_textbox_set_type(lua_State* L)
{
  TextBox* widget = *static_cast<TextBox**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TEXTBOX));
  const lua_Integer type = luaL_checkinteger(L, 2);
  if (type < TextBox::TYPE_TEXT || type > TextBox::TYPE_PASSWORD)
    return luaL_argerror(L, 2, "invalid field type");
  widget->setType(static_cast<TextBox::FieldType>(type));
  return 0;
}

int lua_textbox_get_type(lua_State* L)
{
  TextBox* widget = *static_cast<TextBox**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TEXTBOX));
  lua_pushinteger(L, widget->getType());
  return 1;
}

int lua_textbox_set_hint(lua_State* L)
{
  TextBox* widget = *static_cast<TextBox**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TEXTBOX));
  widget->setHint(luaL_checkstring(L, 2));
  return 0;
}

int lua_textbox_get_hint(lua_State* L)
{
  TextBox* widget = *static_cast<TextBox**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TEXTBOX));
  lua_pushstring(L, widget->getHint().c_str());
  return 1;
}

int lua_textbox_set_hint_color(lua_State* L)
{
  TextBox* widget = *static_cast<TextBox**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TEXTBOX));
  widget->setHintColor(luaL_checkinteger(L, 2));
  return 0;
}

int lua_textbox_get_hint_color(lua_State* L)
{
  TextBox* widget = *static_cast<TextBox**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TEXTBOX));
  lua_pushinteger(L, widget->getHintColor());
  return 1;
}

int lua_textbox_set_hint_enabled(lua_State* L)
{
  TextBox* widget = *static_cast<TextBox**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TEXTBOX));
  widget->setHintEnabled(lua_toboolean(L, 2));
  return 0;
}

int lua_textbox_is_hint_enabled(lua_State* L)
{
  TextBox* widget = *static_cast<TextBox**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TEXTBOX));
  lua_pushboolean(L, widget->isHintEnabled());
  return 1;
}

int lua_textbox_remove_last_char(lua_State* L)
{
  TextBox* widget = *static_cast<TextBox**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TEXTBOX));
  lua_pushboolean(L, widget->removeLastChar());
  return 1;
}

int lua_textbox_add_chars(lua_State* L)
{
  TextBox* widget = *static_cast<TextBox**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TEXTBOX));
  widget->addChars(luaL_checkstring(L, 2));
  return 0;
}

int lua_textbox_add_char(lua_State* L)
{
  TextBox* widget = *static_cast<TextBox**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TEXTBOX));
  size_t len;
  const char* ch = luaL_checklstring(L, 2, &len);
  if (len != 1)
    return luaL_argerror(L, 2, "expected one byte");
  widget->addChar(ch[0]);
  return 0;
}

int lua_textbox_unload(lua_State* L)
{
  lua_pushnil(L);
  lua_setfield(L, LUA_REGISTRYINDEX, STR_TYPE_NAME_TEXTBOX);
  return 0;
}

const struct luaL_Reg TYPE_METH_TEXTBOX[] = {
    {"setType", lua_textbox_set_type},
    {"getType", lua_textbox_get_type},
    {"setHint", lua_textbox_set_hint},
    {"getHint", lua_textbox_get_hint},
    {"setHintColor", lua_textbox_set_hint_color},
    {"getHintColor", lua_textbox_get_hint_color},
    {"setHintEnabled", lua_textbox_set_hint_enabled},
    {"isHintEnabled", lua_textbox_is_hint_enabled},
    {"removeLastChar", lua_textbox_remove_last_char},
    {"addChars", lua_textbox_add_chars},
    {"addChar", lua_textbox_add_char},
    {STR_LUA_WIDGET_CLONE, lua_textbox_clone},
    {STR_LUA_UNLOAD, lua_textbox_unload},
    {nullptr, nullptr},
};

void lua_init_textbox(lua_State* L)
{
  luaL_newmetatable(L, STR_TYPE_NAME_TEXTBOX);
  lua_newtable(L);
  luaL_setfuncs(L, TYPE_METH_TEXTBOX, 0);
  const char* hidden_methods[] = {
      "initWidthToFit", "updateWidthToFit", "setAutoscroll", "setAutoscrollDelay",
      "setAutoscrollInFocus", "setGravity", "setMultiline",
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
  lua_pushcfunction(L, lua_textbox_new);
  lua_setfield(L, -2, STR_LUA_NEW);
  lua_pushinteger(L, TextBox::TYPE_TEXT);
  lua_setfield(L, -2, "TYPE_TEXT");
  lua_pushinteger(L, TextBox::TYPE_PASSWORD);
  lua_setfield(L, -2, "TYPE_PASSWORD");
  lua_setglobal(L, STR_TYPE_NAME_TEXTBOX);
}
