#include "LuaState.h"
#include "LuaObjects/LuaObjects.h"

extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}

#include <iostream>
#include <filesystem>
#include <memory>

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

	LuaState::~LuaState() noexcept
	{
		// When a ref is destroyed, the lua_State is not destroyed
		if (m_IsRef)
		{
			m_Stack->delete_state_ref();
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

	LuaReturn<LuaValue> LuaState::load_file(const std::filesystem::path& file) noexcept
	{
		if (!std::filesystem::exists(file))
		{
			return std::unexpected(std::format("File {} does not exist!", file.string()));
		}

		return std::move(m_Stack->load_file(file));
	}

	LuaReturn<LuaValue> LuaState::do_string(const std::string& code) noexcept
	{
		return std::move(m_Stack->do_string(code));
	}

	LuaReturn<LuaValue> LuaState::call_func_with_value(const std::string& name, std::initializer_list<LuaValue> args) noexcept
	{
		return std::move(m_Stack->call_func_with_value(name, args));
	}

	LuaTable LuaState::get_registry() noexcept
	{
		m_Stack->push_registry_table();
		auto registry = LuaTable(m_Stack);
		m_Stack->pop_from_stack(1);

		return std::move(registry);
	}

	LuaTable LuaState::new_table()
	{
		m_Stack->push_new_table();
		auto table = LuaTable(m_Stack);
		m_Stack->pop_from_stack(1);

		return std::move(table);
	}

	void LuaState::close_state()
	{
		if (m_IsRef)
		{
			throw std::logic_error("ref LuaState cannot close the state");
		}

		std::optional<std::logic_error> error = std::nullopt;

		// multiple calls to close_state are valid behaviour, so account for nullptrs
		if (m_Stack != nullptr)
		{
			if (!m_Stack->can_safely_close())
			{
				auto type = lua_type(m_State, -1);
				error = std::logic_error(std::format("Closing with {} objects alive and {} leak(s) in lua stack",
					m_Stack->get_dependant_count(),
					m_Stack->get_count_over_clean()));
			}
		
			if (m_State != nullptr)
			{
				lua_close(m_State);
				m_State = nullptr;
			}

			m_Stack = nullptr;
		}

		// Since the method is called by the noexcept destructor, which will absord and ignore the exception
		// The state must be closed before it can be thrown
		if (error.has_value())
		{
			throw error.value();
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