module;

extern "C" {
#include <lua.h>
#include <lauxlib.h>
}

#include <format>
#include <unordered_map>
#include <stdexcept>

module LunarTelescope;

import :LuaTable;

namespace LT {

	LuaStack* LuaStack::create_stack_manager_for_state(lua_State* state)
	{
		// Make sure state doesn't alredy have a stack manager 
		lua_pushstring(state, STACK_REGISTRY_KEY);
		lua_gettable(state, LUA_REGISTRYINDEX);
		
		bool hasStack = !(lua_isnil(state, -1));

		// Pop the result
		lua_pop(state, 1);

		if (hasStack)
		{
			throw std::logic_error("State alredy has a LuaStack");
		}

		lua_pushstring(state, STACK_REGISTRY_KEY);
		auto uData = reinterpret_cast<LuaStack*>(lua_newuserdata(state, sizeof(LuaStack)));
		// in-place constructor call
		new (uData) LuaStack(state);

		luaL_newmetatable(state, STACK_METATABLE_NAME);
		lua_setmetatable(state, -2);

		lua_settable(state, LUA_REGISTRYINDEX);

		return uData;
	}

	LuaStack* LuaStack::get_stack(lua_State* state)
	{
		lua_pushstring(state, STACK_REGISTRY_KEY);
		lua_gettable(state, LUA_REGISTRYINDEX);

		auto stack = reinterpret_cast<LuaStack*>(luaL_checkudata(state, -1, STACK_METATABLE_NAME));
		if (stack == nullptr)
		{
			throw std::runtime_error("State does not have a LuaStack");
		}

		// LuaL_checkudata doesn't push if it returns nullptr
		lua_pop(state, 1);

		return stack;
	}

	void LuaStack::load_file(const std::filesystem::path& file)
	{
		if (luaL_dofile(m_State, file.string().c_str()))
		{
			throw std::runtime_error(*get_from_stack<std::string>(-1));
		}
	}

	void LuaStack::do_string(const std::string& code)
	{
		if (luaL_dostring(m_State, code.c_str()))
		{
			throw std::runtime_error(*get_from_stack<std::string>(-1));
		}
	}

	void LuaStack::push_from_global(const std::string& name)
	{
		lua_getglobal(m_State, name.c_str());
	}

	LuaTable LuaStack::new_table()
	{
		lua_newtable(m_State);

		return LuaTable(m_State);
	}

	void LuaStack::insert_stack_object(std::intptr_t key)
	{
		if (m_DependObjStackPos.contains(key))
		{
			throw std::logic_error("Stack object has alredy been registered");
		}

		// If stack is unclean, copy top of the stack into top of stack objects
		if (lua_gettop(m_State) != m_DependObjStackPos.size())
		{
			lua_copy(m_State, -1, -1 - get_count_over_clean());

			// Cleans original from stack
			pop_from_stack(1);
		}

		for (auto& ite : m_DependObjStackPos)
		{
			ite.second -= 1;
		}
		m_DependObjStackPos.insert(std::pair(key, -1));

		m_DependantObjectsCount += 1;
	}

	void LuaStack::remove_stack_object(std::intptr_t key)
	{
		auto ite = m_DependObjStackPos.find(key);
		if (ite == m_DependObjStackPos.end())
		{
			throw std::logic_error("Stack object has not been registered");
		}

		int idx = ite->second;
		m_DependObjStackPos.erase(idx);

		for (auto& rest : m_DependObjStackPos)
		{
			if (rest.second < idx)
			{
				rest.second += 1;
			}
		}
		lua_remove(m_State, idx - get_count_over_clean());

		m_DependantObjectsCount -= 1;
	}

	void LuaStack::move_stack_object(std::intptr_t oldKey, std::intptr_t newKey)
	{
		auto ext = m_DependObjStackPos.extract(oldKey);
		ext.key() = newKey;
		m_DependObjStackPos.insert(std::move(ext));
	}

	void LuaStack::push_stack_obj(std::intptr_t obj)
	{
		auto ite = m_DependObjStackPos.find(obj);
		if (ite == m_DependObjStackPos.end())
		{
			throw std::logic_error("Stack object has not been registered");
		}
		
		lua_pushvalue(m_State, ite->second - get_count_over_clean());
	}

	void LuaStack::pop_from_stack(int32_t count)
	{
		if (count < 0 || count > get_count_over_clean())
		{
			throw std::logic_error(std::format("{} is not a valid amount to pop from stack", count));
		}

		lua_pop(m_State, count);
	}

	void LuaStack::clean_stack()
	{
		lua_pop(m_State, get_count_over_clean());
	}

	LuaStack::LuaStack(lua_State* state)
		: m_State(state)
	{
	}

}