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

import :LuaTable;
import :LuaStack;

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

		m_Stack = LuaStack::create_stack_manager_for_state(m_State);
	}

	LuaState::~LuaState()
	{
		// When a ref is destroyed, the lua_State is not destroyed
		if (m_IsRef)
		{
			m_Stack->delete_state_ref();
			return;
		}

		close_state();
	}

	void LuaState::load_file(const std::filesystem::path& file)
	{
		if (!std::filesystem::exists(file))
		{
			throw std::invalid_argument(std::format("File {} does not exist!", file.string()));
		}

		m_Stack->load_file(file);
	}

	LuaTable LuaState::new_table()
	{
		m_Stack->push_new_table();

		return std::move(LuaTable(m_Stack));
	}

	void LuaState::close_state()
	{
		if (m_IsRef)
		{
			throw std::logic_error("ref LuaState cannot close the state");
		}

		// multiple calls to close_state are valid behaviour, so account for nullptrs
		if (m_Stack != nullptr)
		{
			if (!m_Stack->can_safely_close())
			{
				std::cerr << std::format("Closing with {} objects alive and {} leak(s) in lua stack",
					m_Stack->get_dependant_count(),
					m_Stack->get_count_over_clean()) << std::endl;
			}

			m_Stack->~LuaStack();
			m_Stack = nullptr;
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
		m_Stack = LuaStack::get_stack(m_State);
		m_Stack->new_state_ref();
		m_IsRef = true;
	}

}