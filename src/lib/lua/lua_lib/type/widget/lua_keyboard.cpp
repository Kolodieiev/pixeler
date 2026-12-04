#include "lua_keyboard.h"

#include "lua_iwidget_cont.h"
#include "lib/lua/res/lua_strs.h"
#include "widget/keyboard/Keyboard.h"

using namespace pixeler;

int lua_keyboard_new(lua_State* L)
{
  const uint16_t id = luaL_checkinteger(L, 2);
  Keyboard** keyboard = static_cast<Keyboard**>(lua_newuserdata(L, sizeof(Keyboard*)));
  *keyboard = new Keyboard(id);
  luaL_getmetatable(L, STR_TYPE_NAME_KEYBOARD);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_keyboard_clone(lua_State* L)
{
  Keyboard* keyboard = *static_cast<Keyboard**>(luaL_checkudata(L, 1, STR_TYPE_NAME_KEYBOARD));
  const uint16_t id = luaL_checkinteger(L, 2);
  Keyboard** clone = static_cast<Keyboard**>(lua_newuserdata(L, sizeof(Keyboard*)));
  *clone = keyboard->clone(id);
  luaL_getmetatable(L, STR_TYPE_NAME_KEYBOARD);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_keyboard_get_curr_btn_id(lua_State* L)
{
  Keyboard* keyboard = *static_cast<Keyboard**>(luaL_checkudata(L, 1, STR_TYPE_NAME_KEYBOARD));
  if (keyboard->getSize() == 0 || keyboard->getFocusYPos() >= keyboard->getSize())
    return luaL_error(L, "у клавіатурі немає рядка у фокусі");
  KeyboardRow* row = static_cast<KeyboardRow*>(keyboard->getWidgetByIndx(keyboard->getFocusYPos()));
  if (row->getSize() == 0 || row->getCurFocusPos() >= row->getSize())
    return luaL_error(L, "у рядку немає кнопки у фокусі");
  lua_pushinteger(L, keyboard->getCurrBtnID());
  return 1;
}

int lua_keyboard_get_curr_btn_txt(lua_State* L)
{
  Keyboard* keyboard = *static_cast<Keyboard**>(luaL_checkudata(L, 1, STR_TYPE_NAME_KEYBOARD));
  if (keyboard->getSize() == 0 || keyboard->getFocusYPos() >= keyboard->getSize())
    return luaL_error(L, "у клавіатурі немає рядка у фокусі");
  KeyboardRow* row = static_cast<KeyboardRow*>(keyboard->getWidgetByIndx(keyboard->getFocusYPos()));
  if (row->getSize() == 0 || row->getCurFocusPos() >= row->getSize())
    return luaL_error(L, "у рядку немає кнопки у фокусі");
  lua_pushstring(L, keyboard->getCurrBtnTxt().c_str());
  return 1;
}

int lua_keyboard_focus_up(lua_State* L)
{
  Keyboard* keyboard = *static_cast<Keyboard**>(luaL_checkudata(L, 1, STR_TYPE_NAME_KEYBOARD));
  keyboard->focusUp();
  return 0;
}

int lua_keyboard_focus_down(lua_State* L)
{
  Keyboard* keyboard = *static_cast<Keyboard**>(luaL_checkudata(L, 1, STR_TYPE_NAME_KEYBOARD));
  keyboard->focusDown();
  return 0;
}

int lua_keyboard_focus_left(lua_State* L)
{
  Keyboard* keyboard = *static_cast<Keyboard**>(luaL_checkudata(L, 1, STR_TYPE_NAME_KEYBOARD));
  keyboard->focusLeft();
  return 0;
}

int lua_keyboard_focus_right(lua_State* L)
{
  Keyboard* keyboard = *static_cast<Keyboard**>(luaL_checkudata(L, 1, STR_TYPE_NAME_KEYBOARD));
  keyboard->focusRight();
  return 0;
}

int lua_keyboard_get_focus_x_pos(lua_State* L)
{
  Keyboard* keyboard = *static_cast<Keyboard**>(luaL_checkudata(L, 1, STR_TYPE_NAME_KEYBOARD));
  if (keyboard->getSize() == 0 || keyboard->getFocusYPos() >= keyboard->getSize())
    return luaL_error(L, "у клавіатурі немає рядка у фокусі");
  lua_pushinteger(L, keyboard->getFocusXPos());
  return 1;
}

int lua_keyboard_get_focus_y_pos(lua_State* L)
{
  Keyboard* keyboard = *static_cast<Keyboard**>(luaL_checkudata(L, 1, STR_TYPE_NAME_KEYBOARD));
  lua_pushinteger(L, keyboard->getFocusYPos());
  return 1;
}

int lua_keyboard_set_focus_pos(lua_State* L)
{
  Keyboard* keyboard = *static_cast<Keyboard**>(luaL_checkudata(L, 1, STR_TYPE_NAME_KEYBOARD));
  const uint16_t x = luaL_checkinteger(L, 2);
  const uint16_t y = luaL_checkinteger(L, 3);
  keyboard->setFocusPos(x, y);
  return 0;
}

int lua_keyboard_unload(lua_State* L)
{
  lua_pushnil(L);
  lua_setfield(L, LUA_REGISTRYINDEX, STR_TYPE_NAME_KEYBOARD);
  return 0;
}

const struct luaL_Reg TYPE_METH_KEYBOARD[] = {
    {"getCurrBtnID", lua_keyboard_get_curr_btn_id},
    {"getCurrBtnTxt", lua_keyboard_get_curr_btn_txt},
    {"focusUp", lua_keyboard_focus_up},
    {"focusDown", lua_keyboard_focus_down},
    {"focusLeft", lua_keyboard_focus_left},
    {"focusRight", lua_keyboard_focus_right},
    {"getFocusXPos", lua_keyboard_get_focus_x_pos},
    {"getFocusYPos", lua_keyboard_get_focus_y_pos},
    {"setFocusPos", lua_keyboard_set_focus_pos},
    {STR_LUA_WIDGET_CLONE, lua_keyboard_clone},
    {STR_LUA_UNLOAD, lua_keyboard_unload},
    {nullptr, nullptr},
};

void lua_init_keyboard(lua_State* L)
{
  luaL_newmetatable(L, STR_TYPE_NAME_KEYBOARD);
  lua_newtable(L);
  luaL_setfuncs(L, TYPE_METH_KEYBOARD, 0);
  luaL_getmetatable(L, STR_TYPE_NAME_IWIDGET_CONT);
  lua_setmetatable(L, -2);
  lua_setfield(L, -2, STR_LUA_INDEX);
  lua_pop(L, 1);

  lua_newtable(L);
  lua_pushcfunction(L, lua_keyboard_new);
  lua_setfield(L, -2, STR_LUA_NEW);
  lua_setglobal(L, STR_TYPE_NAME_KEYBOARD);
}
