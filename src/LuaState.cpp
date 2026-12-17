module;

extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h> 
}

#include <iostream>
#include <atomic>
#include <filesystem>
#include <memory>

module LunarTelescope;

import :LuaStateData;

namespace LT {

	LuaState::LuaState()
	{
		m_State = luaL_newstate();
		if (m_State == nullptr)
		{
			throw std::runtime_error("Failed to create Lua State");
		}

		// TODO: ability to not open desired libraries for sandboxing
		luaL_openlibs(m_State);

		lua_pushstring(m_State, LuaStateData::DataKey);
		auto* data = lua_newuserdata(m_State, sizeof(LuaStateData));
		lua_settable(m_State, LUA_REGISTRYINDEX);
		// in-place constructor call
		new (data) LuaStateData();

		m_StateData = reinterpret_cast<LuaStateData*>(data);
	}

	LuaState::~LuaState()
	{
		// When a ref is destroyed, the lua_State is not destroyed
		if (m_IsRef)
		{
			m_StateData->DependantObjectsCount -= 1;
			return;
		}

		try
		{
			close_state();
		}
		catch (std::exception e)
		{
			std::cerr << e.what() << std::endl;
		}
	}

	void LuaState::load_file(const std::filesystem::path& file)
	{
		if (!std::filesystem::exists(file))
		{
			throw std::invalid_argument(std::format("File {} does not exist!", file.string()));
		}

		luaL_dofile(m_State, file.string().c_str());
	}

	LuaTable LuaState::new_table()
	{
		lua_newtable(m_State);

		return std::move(LuaTable(m_State));
	}

	void LuaState::close_state()
	{
		if (m_IsRef)
		{
			throw std::logic_error("ref LuaState cannot close the state");
		}

		// multiple calls to close_state are valid behaviour, so account for nullptrs
		if (m_StateData != nullptr)
		{
			if (m_StateData->DependantObjectsCount != 0)
			{
				throw std::logic_error
				(std::format("Attempt to close LuaState with {} dependant objects alive", m_StateData->DependantObjectsCount));
			}

			m_StateData->~LuaStateData();
			m_StateData = nullptr;
		}

		if (m_State != nullptr)
		{
			lua_close(m_State);
			m_State = nullptr;
		}
	}

	LuaState::LuaState(lua_State* lState)
	{
		m_State = lState;
		m_IsRef = true;

		m_StateData = LuaStateData::get_state_data(m_State);
		m_StateData->DependantObjectsCount += 1;
	}

	LuaStateData* LuaStateData::get_state_data(lua_State* state)
	{
		lua_pushstring(state, LuaStateData::DataKey);
		lua_gettable(state, LUA_REGISTRYINDEX);
		auto data = reinterpret_cast<LuaStateData*>(lua_touserdata(state, -1));
		// Return stack to its previous state
		lua_pop(state, 1);
		return data;
	}

}