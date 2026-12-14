module;

extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h> 
}

#include <iostream>
#include <filesystem>

module LunarTelescope;

namespace LT {

	LuaState::LuaState()
	{
		m_State = luaL_newstate();
		if (m_State == nullptr)
		{
			throw std::runtime_error("Failed to create Lua State");
		}

		// TODO: ability to not open desired libraries for sandboxxing
		luaL_openlibs(m_State);
	}

	LuaState::~LuaState()
	{
		lua_close(m_State);
		m_State = nullptr;
	}

	void LuaState::load_file(const std::filesystem::path& file)
	{
		if (!std::filesystem::exists(file))
		{
			throw std::invalid_argument(std::format("File {} does not exist!", file.string()));
		}

		luaL_dofile(m_State, file.string().c_str());
	}

}