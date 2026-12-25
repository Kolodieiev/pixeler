#pragma once
#include "../../lua.h"

uint8_t lua_check_top(lua_State* L, std::initializer_list<uint8_t> args_assert);

inline bool lua_check_top_exact(lua_State* L, uint8_t expected)
{
  if (__builtin_expect(lua_gettop(L) == expected, 1))
    return true;

  return lua_check_top(L, {expected}) != 0;
}

const uint8_t* fontNameToFont(const char* font_name);
