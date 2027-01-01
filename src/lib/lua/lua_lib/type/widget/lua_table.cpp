#include "lua_table.h"

#include "./lua_iwidget.h"
#include "lib/lua/lua_lib/helper/lua_helper.h"
#include "lib/lua/res/lua_strs.h"
#include "widget/table/Table.h"

using namespace pixeler;

int lua_table_new(lua_State* L)
{
  const uint16_t id = luaL_checkinteger(L, 2);
  Table** widget = static_cast<Table**>(lua_newuserdata(L, sizeof(Table*)));
  *widget = new Table(id);
  luaL_getmetatable(L, STR_TYPE_NAME_TABLE);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_table_clone(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  const uint16_t id = luaL_checkinteger(L, 2);
  Table* clone = table->clone(id);

  Table** table_clone = static_cast<Table**>(lua_newuserdata(L, sizeof(Table*)));
  *table_clone = clone;
  luaL_getmetatable(L, STR_TYPE_NAME_TABLE);
  lua_setmetatable(L, -2);
  return 1;
}

int lua_table_set_columns(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  table->setColumns(luaL_checkinteger(L, 2));
  return 0;
}

int lua_table_get_columns(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  lua_pushinteger(L, table->getColumns());
  return 1;
}

int lua_table_set_column_weight(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  table->setColumnWeight(luaL_checkinteger(L, 2), luaL_checkinteger(L, 3));
  return 0;
}

int lua_table_set_column_align(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  const uint8_t col = luaL_checkinteger(L, 2);
  const lua_Integer raw_value = luaL_checkinteger(L, 3);
  if (raw_value < IWidget::ALIGN_START || raw_value > IWidget::ALIGN_END)
    return luaL_argerror(L, 3, "invalid alignment value");

  table->setColumnAlign(col, static_cast<IWidget::Alignment>(raw_value));
  return 0;
}

int lua_table_set_header(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  table->setHeader(luaL_checkinteger(L, 2), luaL_checkstring(L, 3));
  return 0;
}

int lua_table_set_show_header(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  table->setShowHeader(lua_toboolean(L, 2));
  return 0;
}

int lua_table_add_row(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  if (lua_istable(L, 2))
  {
    const lua_Integer len = luaL_len(L, 2);
    std::vector<String> cells;
    cells.reserve(len > 0 ? static_cast<size_t>(len) : 0);
    for (lua_Integer i = 1; i <= len; ++i)
    {
      lua_geti(L, 2, i);
      const char* s = lua_tostring(L, -1);
      cells.push_back(s ? String(s) : emptyString);
      lua_pop(L, 1);
    }
    table->addRow(cells);
  }
  else
  {
    const char* key = luaL_checkstring(L, 2);
    const char* val = luaL_optstring(L, 3, "");
    table->addRow(key, val);
  }
  return 0;
}

int lua_table_set_cell(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  table->setCell(luaL_checkinteger(L, 2), luaL_checkinteger(L, 3), luaL_checkstring(L, 4));
  return 0;
}

int lua_table_get_cell(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  lua_pushstring(L, table->getCell(luaL_checkinteger(L, 2), luaL_checkinteger(L, 3)).c_str());
  return 1;
}

int lua_table_clear_rows(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  table->clearRows();
  return 0;
}

int lua_table_get_row_count(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  lua_pushinteger(L, table->getRowCount());
  return 1;
}

int lua_table_get_visible_rows(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  lua_pushinteger(L, table->getVisibleRows());
  return 1;
}

int lua_table_scroll_up(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  lua_pushboolean(L, table->scrollUp());
  return 1;
}

int lua_table_scroll_down(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  lua_pushboolean(L, table->scrollDown());
  return 1;
}

int lua_table_set_selectable(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  table->setSelectable(lua_toboolean(L, 2));
  return 0;
}

int lua_table_focus_up(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  lua_pushboolean(L, table->focusUp());
  return 1;
}

int lua_table_focus_down(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  lua_pushboolean(L, table->focusDown());
  return 1;
}

int lua_table_get_selected_row(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  lua_pushinteger(L, table->getSelectedRow());
  return 1;
}

int lua_table_set_selected_row(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  table->setSelectedRow(luaL_checkinteger(L, 2));
  return 0;
}

int lua_table_set_font(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  table->setFont(fontNameToFont(luaL_checkstring(L, 2)));
  return 0;
}

int lua_table_set_text_size(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  table->setTextSize(luaL_checkinteger(L, 2));
  return 0;
}

int lua_table_set_text_color(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  table->setTextColor(luaL_checkinteger(L, 2));
  return 0;
}

int lua_table_set_header_back_color(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  table->setHeaderBackColor(luaL_checkinteger(L, 2));
  return 0;
}

int lua_table_set_header_text_color(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  table->setHeaderTextColor(luaL_checkinteger(L, 2));
  return 0;
}

int lua_table_set_alt_row_back_color(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  table->setAltRowBackColor(luaL_checkinteger(L, 2));
  return 0;
}

int lua_table_set_use_alt_row_color(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  table->setUseAltRowColor(lua_toboolean(L, 2));
  return 0;
}

int lua_table_set_grid_color(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  table->setGridColor(luaL_checkinteger(L, 2));
  return 0;
}

int lua_table_set_show_grid(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  table->setShowGrid(lua_toboolean(L, 2));
  return 0;
}

int lua_table_set_row_height(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  table->setRowHeight(luaL_checkinteger(L, 2));
  return 0;
}

int lua_table_set_cell_padding(lua_State* L)
{
  Table* table = *static_cast<Table**>(luaL_checkudata(L, 1, STR_TYPE_NAME_TABLE));
  table->setCellPadding(luaL_checkinteger(L, 2));
  return 0;
}

int lua_table_unload(lua_State* L)
{
  lua_pushnil(L);
  lua_setfield(L, LUA_REGISTRYINDEX, STR_TYPE_NAME_TABLE);
  return 0;
}

const struct luaL_Reg TYPE_METH_TABLE[] = {
    {"setColumns", lua_table_set_columns},
    {"getColumns", lua_table_get_columns},
    {"setColumnWeight", lua_table_set_column_weight},
    {"setColumnAlign", lua_table_set_column_align},
    {"setHeader", lua_table_set_header},
    {"setShowHeader", lua_table_set_show_header},
    {"addRow", lua_table_add_row},
    {"setCell", lua_table_set_cell},
    {"getCell", lua_table_get_cell},
    {"clearRows", lua_table_clear_rows},
    {"getRowCount", lua_table_get_row_count},
    {"getVisibleRows", lua_table_get_visible_rows},
    {"scrollUp", lua_table_scroll_up},
    {"scrollDown", lua_table_scroll_down},
    {"setSelectable", lua_table_set_selectable},
    {"focusUp", lua_table_focus_up},
    {"focusDown", lua_table_focus_down},
    {"getSelectedRow", lua_table_get_selected_row},
    {"setSelectedRow", lua_table_set_selected_row},
    {"setFont", lua_table_set_font},
    {"setTextSize", lua_table_set_text_size},
    {"setTextColor", lua_table_set_text_color},
    {"setHeaderBackColor", lua_table_set_header_back_color},
    {"setHeaderTextColor", lua_table_set_header_text_color},
    {"setAltRowBackColor", lua_table_set_alt_row_back_color},
    {"setUseAltRowColor", lua_table_set_use_alt_row_color},
    {"setGridColor", lua_table_set_grid_color},
    {"setShowGrid", lua_table_set_show_grid},
    {"setRowHeight", lua_table_set_row_height},
    {"setCellPadding", lua_table_set_cell_padding},
    {STR_LUA_WIDGET_CLONE, lua_table_clone},
    {STR_LUA_UNLOAD, lua_table_unload},
    {nullptr, nullptr},
};

void lua_init_table(lua_State* L)
{
  luaL_newmetatable(L, STR_TYPE_NAME_TABLE);
  lua_newtable(L);
  luaL_setfuncs(L, TYPE_METH_TABLE, 0);
  luaL_getmetatable(L, STR_TYPE_NAME_IWIDGET);
  lua_setmetatable(L, -2);
  lua_setfield(L, -2, STR_LUA_INDEX);
  lua_pop(L, 1);

  lua_newtable(L);
  lua_pushcfunction(L, lua_table_new);
  lua_setfield(L, -2, STR_LUA_NEW);
  lua_setglobal(L, STR_TYPE_NAME_TABLE);
}
