#include "lua_linear_layout.h"

#include "./lua_iwidget_cont.h"
#include "./lua_widget_helper.h"
#include "lib/lua/res/lua_strs.h"
#include "widget/layout/LinearLayout.h"

using namespace pixeler;

int lua_ll_new(lua_State* L)
{
  const uint16_t id = luaL_checkinteger(L, 2);
  LinearLayout** widget = static_cast<LinearLayout**>(lua_newuserdata(L, sizeof(LinearLayout*)));
  *widget = new LinearLayout(id);
  luaL_getmetatable(L, STR_TYPE_NAME_LINEAR_LAYOUT);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_ll_clone(lua_State* L)
{
  LinearLayout* layout = *static_cast<LinearLayout**>(lua_check_instance(L, 1, STR_TYPE_NAME_LINEAR_LAYOUT));
  const uint16_t id = luaL_checkinteger(L, 2);
  LinearLayout* clone = layout->clone(id);

  LinearLayout** layout_clone = static_cast<LinearLayout**>(lua_newuserdata(L, sizeof(LinearLayout*)));
  *layout_clone = clone;
  luaL_getmetatable(L, STR_TYPE_NAME_LINEAR_LAYOUT);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_ll_set_orientation(lua_State* L)
{
  LinearLayout* layout = *static_cast<LinearLayout**>(lua_check_instance(L, 1, STR_TYPE_NAME_LINEAR_LAYOUT));
  const lua_Integer raw_value = luaL_checkinteger(L, 2);
  if (raw_value < IWidget::HORIZONTAL || raw_value > IWidget::VERTICAL)
    return luaL_argerror(L, 2, "invalid orientation value");

  layout->setOrientation(static_cast<IWidget::Orientation>(raw_value));
  return 0;
}

int lua_ll_get_orientation(lua_State* L)
{
  LinearLayout* layout = *static_cast<LinearLayout**>(lua_check_instance(L, 1, STR_TYPE_NAME_LINEAR_LAYOUT));
  lua_pushinteger(L, layout->getOrientation());
  return 1;
}

int lua_ll_set_spacing(lua_State* L)
{
  LinearLayout* layout = *static_cast<LinearLayout**>(lua_check_instance(L, 1, STR_TYPE_NAME_LINEAR_LAYOUT));
  layout->setSpacing(luaL_checkinteger(L, 2));
  return 0;
}

int lua_ll_get_spacing(lua_State* L)
{
  LinearLayout* layout = *static_cast<LinearLayout**>(lua_check_instance(L, 1, STR_TYPE_NAME_LINEAR_LAYOUT));
  lua_pushinteger(L, layout->getSpacing());
  return 1;
}

int lua_ll_set_padding(lua_State* L)
{
  LinearLayout* layout = *static_cast<LinearLayout**>(lua_check_instance(L, 1, STR_TYPE_NAME_LINEAR_LAYOUT));
  layout->setPadding(luaL_checkinteger(L, 2));
  return 0;
}

int lua_ll_set_h_padding(lua_State* L)
{
  LinearLayout* layout = *static_cast<LinearLayout**>(lua_check_instance(L, 1, STR_TYPE_NAME_LINEAR_LAYOUT));
  layout->setHPadding(luaL_checkinteger(L, 2));
  return 0;
}

int lua_ll_set_v_padding(lua_State* L)
{
  LinearLayout* layout = *static_cast<LinearLayout**>(lua_check_instance(L, 1, STR_TYPE_NAME_LINEAR_LAYOUT));
  layout->setVPadding(luaL_checkinteger(L, 2));
  return 0;
}

int lua_ll_set_main_align(lua_State* L)
{
  LinearLayout* layout = *static_cast<LinearLayout**>(lua_check_instance(L, 1, STR_TYPE_NAME_LINEAR_LAYOUT));
  const lua_Integer raw_value = luaL_checkinteger(L, 2);
  if (raw_value < IWidget::ALIGN_START || raw_value > IWidget::ALIGN_END)
    return luaL_argerror(L, 2, "invalid alignment value");

  layout->setMainAlign(static_cast<IWidget::Alignment>(raw_value));
  return 0;
}

int lua_ll_get_main_align(lua_State* L)
{
  LinearLayout* layout = *static_cast<LinearLayout**>(lua_check_instance(L, 1, STR_TYPE_NAME_LINEAR_LAYOUT));
  lua_pushinteger(L, layout->getMainAlign());
  return 1;
}

int lua_ll_set_cross_align(lua_State* L)
{
  LinearLayout* layout = *static_cast<LinearLayout**>(lua_check_instance(L, 1, STR_TYPE_NAME_LINEAR_LAYOUT));
  const lua_Integer raw_value = luaL_checkinteger(L, 2);
  if (raw_value < IWidget::ALIGN_START || raw_value > IWidget::ALIGN_END)
    return luaL_argerror(L, 2, "invalid alignment value");

  layout->setCrossAlign(static_cast<IWidget::Alignment>(raw_value));
  return 0;
}

int lua_ll_get_cross_align(lua_State* L)
{
  LinearLayout* layout = *static_cast<LinearLayout**>(lua_check_instance(L, 1, STR_TYPE_NAME_LINEAR_LAYOUT));
  lua_pushinteger(L, layout->getCrossAlign());
  return 1;
}

int lua_ll_set_stretch_main(lua_State* L)
{
  LinearLayout* layout = *static_cast<LinearLayout**>(lua_check_instance(L, 1, STR_TYPE_NAME_LINEAR_LAYOUT));
  layout->setStretchMain(lua_toboolean(L, 2));
  return 0;
}

int lua_ll_is_stretch_main(lua_State* L)
{
  LinearLayout* layout = *static_cast<LinearLayout**>(lua_check_instance(L, 1, STR_TYPE_NAME_LINEAR_LAYOUT));
  lua_pushboolean(L, layout->isStretchMain());
  return 1;
}

int lua_ll_set_stretch_cross(lua_State* L)
{
  LinearLayout* layout = *static_cast<LinearLayout**>(lua_check_instance(L, 1, STR_TYPE_NAME_LINEAR_LAYOUT));
  layout->setStretchCross(lua_toboolean(L, 2));
  return 0;
}

int lua_ll_is_stretch_cross(lua_State* L)
{
  LinearLayout* layout = *static_cast<LinearLayout**>(lua_check_instance(L, 1, STR_TYPE_NAME_LINEAR_LAYOUT));
  lua_pushboolean(L, layout->isStretchCross());
  return 1;
}

int lua_ll_set_space_evenly(lua_State* L)
{
  LinearLayout* layout = *static_cast<LinearLayout**>(lua_check_instance(L, 1, STR_TYPE_NAME_LINEAR_LAYOUT));
  layout->setSpaceEvenly(lua_toboolean(L, 2));
  return 0;
}

int lua_ll_is_space_evenly(lua_State* L)
{
  LinearLayout* layout = *static_cast<LinearLayout**>(lua_check_instance(L, 1, STR_TYPE_NAME_LINEAR_LAYOUT));
  lua_pushboolean(L, layout->isSpaceEvenly());
  return 1;
}

int lua_ll_update_layout(lua_State* L)
{
  LinearLayout* layout = *static_cast<LinearLayout**>(lua_check_instance(L, 1, STR_TYPE_NAME_LINEAR_LAYOUT));
  layout->updateLayout();
  return 0;
}

int lua_ll_unload(lua_State* L)
{
  lua_pushnil(L);
  lua_setfield(L, LUA_REGISTRYINDEX, STR_TYPE_NAME_LINEAR_LAYOUT);
  return 0;
}

const struct luaL_Reg TYPE_METH_LINEAR_LAYOUT[] = {
    {"setOrientation", lua_ll_set_orientation},
    {"getOrientation", lua_ll_get_orientation},
    {"setSpacing", lua_ll_set_spacing},
    {"getSpacing", lua_ll_get_spacing},
    {"setPadding", lua_ll_set_padding},
    {"setHPadding", lua_ll_set_h_padding},
    {"setVPadding", lua_ll_set_v_padding},
    {"setMainAlign", lua_ll_set_main_align},
    {"getMainAlign", lua_ll_get_main_align},
    {"setCrossAlign", lua_ll_set_cross_align},
    {"getCrossAlign", lua_ll_get_cross_align},
    {"setStretchMain", lua_ll_set_stretch_main},
    {"isStretchMain", lua_ll_is_stretch_main},
    {"setStretchCross", lua_ll_set_stretch_cross},
    {"isStretchCross", lua_ll_is_stretch_cross},
    {"setSpaceEvenly", lua_ll_set_space_evenly},
    {"isSpaceEvenly", lua_ll_is_space_evenly},
    {"updateLayout", lua_ll_update_layout},
    {STR_LUA_WIDGET_CLONE, lua_ll_clone},
    {STR_LUA_UNLOAD, lua_ll_unload},
    {nullptr, nullptr},
};

void lua_init_linear_layout(lua_State* L)
{
  luaL_newmetatable(L, STR_TYPE_NAME_LINEAR_LAYOUT);
  lua_newtable(L);
  luaL_setfuncs(L, TYPE_METH_LINEAR_LAYOUT, 0);
  luaL_getmetatable(L, STR_TYPE_NAME_IWIDGET_CONT);
  lua_setmetatable(L, -2);
  lua_setfield(L, -2, STR_LUA_INDEX);
  lua_pop(L, 1);

  lua_newtable(L);
  lua_pushcfunction(L, lua_ll_new);
  lua_setfield(L, -2, STR_LUA_NEW);
  lua_setglobal(L, STR_TYPE_NAME_LINEAR_LAYOUT);
}
