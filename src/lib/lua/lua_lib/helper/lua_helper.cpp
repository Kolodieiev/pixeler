#include "lua_helper.h"

#include "driver/graphics/DisplayWrapper.h"

const char STR_INCORRECT_ARGS_NUMBER_BTW[] = "Некоректна кількість аргументів. Очікується [%s], отримано %d";

uint8_t lua_check_top(lua_State* L, std::initializer_list<uint8_t> args_assert)
{
  uint8_t args_num = lua_gettop(L);
  bool result = false;

  for (uint8_t a : args_assert)
  {
    if (args_num == a)
    {
      result = true;
      break;
    }
  }

  if (!result)
  {
    char expected_buf[64] = {0};
    char* ptr = expected_buf;
    for (uint8_t a : args_assert)
      ptr += snprintf(ptr, expected_buf + sizeof(expected_buf) - ptr, "%u,", a);
    if (ptr != expected_buf && ptr[-1] == ',')
      ptr[-1] = '\0';

    return luaL_error(L, STR_INCORRECT_ARGS_NUMBER_BTW, expected_buf, args_num);
  }

  return args_num;
}

const uint8_t* fontNameToFont(const char* font_name)
{
  if (!font_name || strncmp(font_name, "font_", 5) != 0)
    return font_unifont;

  const char* p = font_name + 5;
  switch (p[0])
  {
    case '4':
      if (strcmp(p + 1, "x6") == 0)
        return font_4x6;
      break;
    case '5':
      if (p[1] == 'x' && p[3] == '\0')
      {
        if (p[2] == '7')
          return font_5x7;
        if (p[2] == '8')
          return font_5x8;
      }
      break;
    case '6':
      if (p[1] == 'x' && p[2] == '1')
      {
        if (p[3] == '2' && p[4] == '\0')
          return font_6x12;
        if (p[3] == '3')
        {
          if (p[4] == '\0')
            return font_6x13;
          if (p[4] == 'B' && p[5] == '\0')
            return font_6x13B;
        }
      }
      break;
    case '7':
      if (strcmp(p + 1, "x13") == 0)
        return font_7x13;
      break;
    case '8':
      if (strcmp(p + 1, "x13") == 0)
        return font_8x13;
      break;
    case '9':
      if (strcmp(p + 1, "x15") == 0)
        return font_9x15;
      break;
    case '1':
      if (strcmp(p + 1, "0x20") == 0)
        return font_10x20;
      break;
    case 'c':
      if (strcmp(p + 1, "u12") == 0)
        return font_cu12;
      break;
    case 'i':
      if (p[1] == 'n' && p[2] == 'r' && p[5] == '\0')
      {
        if (p[3] == '2')
        {
          if (p[4] == '4')
            return font_inr24;
          if (p[4] == '7')
            return font_inr27;
        }
        else if (p[3] == '3')
        {
          if (p[4] == '0')
            return font_inr30;
          if (p[4] == '3')
            return font_inr33;
          if (p[4] == '8')
            return font_inr38;
        }
        else if (p[3] == '4')
        {
          if (p[4] == '2')
            return font_inr42;
          if (p[4] == '6')
            return font_inr46;
          if (p[4] == '9')
            return font_inr49;
        }
        else if (p[3] == '5' && p[4] == '3')
        {
          return font_inr53;
        }
      }
      break;
    default:
      break;
  }

  return font_unifont;
}
