#include "lua_i2c.h"

#include "bus/I2C_Bus.h"

static pixeler::I2C_Bus* getBusArg(lua_State* L, int arg_idx)
{
  const lua_Integer bus_num = luaL_optinteger(L, arg_idx, 0);
  if (bus_num < 0 || bus_num > UINT8_MAX)
    return nullptr;

  return pixeler::I2C_Bus::getBus(static_cast<uint8_t>(bus_num));
}

int lua_i2c_begin(lua_State* L)
{
  pixeler::I2C_Bus* bus = getBusArg(L, 1);
  const int8_t sda = static_cast<int8_t>(luaL_optinteger(L, 2, PIN_I2C_SDA));
  const int8_t scl = static_cast<int8_t>(luaL_optinteger(L, 3, PIN_I2C_SCL));
  const lua_Integer raw_freq = luaL_optinteger(L, 4, 0);
  if (!bus || raw_freq < 0)
  {
    lua_pushboolean(L, false);
    return 1;
  }

  lua_pushboolean(L, bus->begin(sda, scl, static_cast<uint32_t>(raw_freq)));
  return 1;
}

int lua_i2c_end(lua_State* L)
{
  pixeler::I2C_Bus* bus = getBusArg(L, 1);
  if (bus)
    bus->end();

  return 0;
}

int lua_i2c_has_connect(lua_State* L)
{
  const int addr = luaL_checkinteger(L, 1);
  pixeler::I2C_Bus* bus = getBusArg(L, 2);
  lua_pushboolean(L, bus && bus->hasConnect(addr));
  return 1;
}

int lua_i2c_scan_bus(lua_State* L)
{
  pixeler::I2C_Bus* bus = getBusArg(L, 1);
  const auto addresses = bus ? bus->scanBus() : std::vector<uint8_t>{};
  lua_createtable(L, addresses.size(), 0);
  int index = 1;
  for (const uint8_t address : addresses)
  {
    lua_pushinteger(L, address);
    lua_rawseti(L, -2, index++);
  }
  return 1;
}

int lua_i2c_write(lua_State* L)
{
  const int addr = luaL_checkinteger(L, 1);
  size_t len;
  const uint8_t* data = reinterpret_cast<const uint8_t*>(luaL_checklstring(L, 2, &len));
  pixeler::I2C_Bus* bus = getBusArg(L, 3);

  lua_pushboolean(L, bus && bus->write(addr, data, len));
  return 1;
}

int lua_i2c_read(lua_State* L)
{
  const int addr = luaL_checkinteger(L, 1);
  const int len = luaL_checkinteger(L, 2);
  if (len < 1)
    return luaL_error(L, "Кількість байтів повинна бути > 0");

  pixeler::I2C_Bus* bus = getBusArg(L, 3);
  char* out_data = static_cast<char*>(malloc(len));
  if (!out_data)
    return luaL_error(L, "Помилка алокації %i байтів", len);

  if (!bus || !bus->read(addr, out_data, len))
  {
    log_e("Помилка читання з i2c за адресою %i", addr);
    lua_pushlstring(L, "", 0);
  }
  else
  {
    lua_pushlstring(L, out_data, len);
  }

  free(out_data);
  return 1;
}

int lua_i2c_begin_tr(lua_State* L)
{
  const int addr = luaL_checkinteger(L, 1);
  pixeler::I2C_Bus* bus = getBusArg(L, 2);
  if (bus)
    bus->beginTransmission(addr);

  return 0;
}

int lua_i2c_send(lua_State* L)
{
  size_t len;
  const uint8_t* data = reinterpret_cast<const uint8_t*>(luaL_checklstring(L, 1, &len));
  if (len < 1)
    return luaL_error(L, "Не може приймати порожній рядок");

  pixeler::I2C_Bus* bus = getBusArg(L, 2);
  lua_pushboolean(L, bus && bus->send(data, len));
  return 1;
}

int lua_i2c_receive(lua_State* L)
{
  const int len = luaL_checkinteger(L, 1);
  if (len < 1)
    return luaL_error(L, "Не може приймати порожній рядок");

  pixeler::I2C_Bus* bus = getBusArg(L, 2);
  char* out_data = static_cast<char*>(malloc(len));
  if (!out_data)
    return luaL_error(L, "Помилка алокації %i байтів", len);

  if (!bus || !bus->receive(out_data, len))
    lua_pushlstring(L, "", 0);
  else
    lua_pushlstring(L, out_data, len);

  free(out_data);
  return 1;
}

int lua_i2c_end_tr(lua_State* L)
{
  pixeler::I2C_Bus* bus = getBusArg(L, 1);
  lua_pushboolean(L, bus && bus->endTransmission());
  return 1;
}

const struct luaL_Reg LIB_I2C[] = {
    {"begin", lua_i2c_begin},
    {"end", lua_i2c_end},
    {"hasConnect", lua_i2c_has_connect},
    {"scanBus", lua_i2c_scan_bus},
    {"write", lua_i2c_write},
    {"read", lua_i2c_read},
    {"beginTr", lua_i2c_begin_tr},
    {"send", lua_i2c_send},
    {"receive", lua_i2c_receive},
    {"endTr", lua_i2c_end_tr},
    {nullptr, nullptr},
};

int lua_open_i2c(lua_State* L)
{
  luaL_newlib(L, LIB_I2C);
  return 1;
}
