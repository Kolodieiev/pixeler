#include "lua_keyboard_row.h"

#include "lua_iwidget_cont.h"
#include "lib/lua/res/lua_strs.h"
#include "widget/keyboard/KeyboardRow.h"

using namespace pixeler;

int lua_keyboard_row_new(lua_State* L)
{
  const uint16_t id = luaL_checkinteger(L, 2);
  KeyboardRow** row = static_cast<KeyboardRow**>(lua_newuserdata(L, sizeof(KeyboardRow*)));
  *row = new KeyboardRow(id);
  luaL_getmetatable(L, STR_TYPE_NAME_KEYBOARD_ROW);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_keyboard_row_clone(lua_State* L)
{
  KeyboardRow* row = *static_cast<KeyboardRow**>(luaL_checkudata(L, 1, STR_TYPE_NAME_KEYBOARD_ROW));
  const uint16_t id = luaL_checkinteger(L, 2);
  KeyboardRow** clone = static_cast<KeyboardRow**>(lua_newuserdata(L, sizeof(KeyboardRow*)));
  *clone = row->clone(id);
  luaL_getmetatable(L, STR_TYPE_NAME_KEYBOARD_ROW);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_keyboard_row_get_curr_btn_id(lua_State* L)
{
  KeyboardRow* row = *static_cast<KeyboardRow**>(luaL_checkudata(L, 1, STR_TYPE_NAME_KEYBOARD_ROW));
  if (row->getSize() == 0 || row->getCurFocusPos() >= row->getSize())
    return luaL_error(L, "у рядку немає кнопки у фокусі");
  lua_pushinteger(L, row->getCurrBtnID());
  return 1;
}

int lua_keyboard_row_get_curr_btn_txt(lua_State* L)
{
  KeyboardRow* row = *static_cast<KeyboardRow**>(luaL_checkudata(L, 1, STR_TYPE_NAME_KEYBOARD_ROW));
  if (row->getSize() == 0 || row->getCurFocusPos() >= row->getSize())
    return luaL_error(L, "у рядку немає кнопки у фокусі");
  lua_pushstring(L, row->getCurrBtnTxt().c_str());
  return 1;
}

int lua_keyboard_row_focus_up(lua_State* L)
{
  KeyboardRow* row = *static_cast<KeyboardRow**>(luaL_checkudata(L, 1, STR_TYPE_NAME_KEYBOARD_ROW));
  lua_pushboolean(L, row->focusUp());
  return 1;
}

int lua_keyboard_row_focus_down(lua_State* L)
{
  KeyboardRow* row = *static_cast<KeyboardRow**>(luaL_checkudata(L, 1, STR_TYPE_NAME_KEYBOARD_ROW));
  lua_pushboolean(L, row->focusDown());
  return 1;
}

int lua_keyboard_row_set_btn_height(lua_State* L)
{
  KeyboardRow* row = *static_cast<KeyboardRow**>(luaL_checkudata(L, 1, STR_TYPE_NAME_KEYBOARD_ROW));
  row->setBtnHeight(luaL_checkinteger(L, 2));
  return 0;
}

int lua_keyboard_row_get_btns_height(lua_State* L)
{
  KeyboardRow* row = *static_cast<KeyboardRow**>(luaL_checkudata(L, 1, STR_TYPE_NAME_KEYBOARD_ROW));
  lua_pushinteger(L, row->getBtnsHeight());
  return 1;
}

int lua_keyboard_row_set_btns_spacing(lua_State* L)
{
  KeyboardRow* row = *static_cast<KeyboardRow**>(luaL_checkudata(L, 1, STR_TYPE_NAME_KEYBOARD_ROW));
  row->setBtnsSpacing(luaL_checkinteger(L, 2));
  return 0;
}

int lua_keyboard_row_get_btns_spacing(lua_State* L)
{
  KeyboardRow* row = *static_cast<KeyboardRow**>(luaL_checkudata(L, 1, STR_TYPE_NAME_KEYBOARD_ROW));
  lua_pushinteger(L, row->getBtnsSpacing());
  return 1;
}

int lua_keyboard_row_get_cur_focus_pos(lua_State* L)
{
  KeyboardRow* row = *static_cast<KeyboardRow**>(luaL_checkudata(L, 1, STR_TYPE_NAME_KEYBOARD_ROW));
  lua_pushinteger(L, row->getCurFocusPos());
  return 1;
}

int lua_keyboard_row_set_focus(lua_State* L)
{
  KeyboardRow* row = *static_cast<KeyboardRow**>(luaL_checkudata(L, 1, STR_TYPE_NAME_KEYBOARD_ROW));
  row->setFocus(luaL_checkinteger(L, 2));
  return 0;
}

int lua_keyboard_row_remove_focus(lua_State* L)
{
  KeyboardRow* row = *static_cast<KeyboardRow**>(luaL_checkudata(L, 1, STR_TYPE_NAME_KEYBOARD_ROW));
  row->removeFocus();
  return 0;
}

int lua_keyboard_row_unload(lua_State* L)
{
  lua_pushnil(L);
  lua_setfield(L, LUA_REGISTRYINDEX, STR_TYPE_NAME_KEYBOARD_ROW);
  return 0;
}

const struct luaL_Reg TYPE_METH_KEYBOARD_ROW[] = {
    {"getCurrBtnID", lua_keyboard_row_get_curr_btn_id},
    {"getCurrBtnTxt", lua_keyboard_row_get_curr_btn_txt},
    {"focusUp", lua_keyboard_row_focus_up},
    {"focusDown", lua_keyboard_row_focus_down},
    {"setBtnHeight", lua_keyboard_row_set_btn_height},
    {"getBtnsHeight", lua_keyboard_row_get_btns_height},
    {"setBtnsSpacing", lua_keyboard_row_set_btns_spacing},
    {"getBtnsSpacing", lua_keyboard_row_get_btns_spacing},
    {"getCurFocusPos", lua_keyboard_row_get_cur_focus_pos},
    {"setFocus", lua_keyboard_row_set_focus},
    {"removeFocus", lua_keyboard_row_remove_focus},
    {STR_LUA_WIDGET_CLONE, lua_keyboard_row_clone},
    {STR_LUA_UNLOAD, lua_keyboard_row_unload},
    {nullptr, nullptr},
};

void lua_init_keyboard_row(lua_State* L)
{
  luaL_newmetatable(L, STR_TYPE_NAME_KEYBOARD_ROW);
  lua_newtable(L);
  luaL_setfuncs(L, TYPE_METH_KEYBOARD_ROW, 0);
  luaL_getmetatable(L, STR_TYPE_NAME_IWIDGET_CONT);
  lua_setmetatable(L, -2);
  lua_setfield(L, -2, STR_LUA_INDEX);
  lua_pop(L, 1);

  lua_newtable(L);
  lua_pushcfunction(L, lua_keyboard_row_new);
  lua_setfield(L, -2, STR_LUA_NEW);
  lua_setglobal(L, STR_TYPE_NAME_KEYBOARD_ROW);
}
