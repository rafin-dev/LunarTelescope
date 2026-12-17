module;

extern "C" {
#include <lua.h>
}
#include <string>
#include <optional>
#include <variant>
#include <stdexcept>
#include <format>

export module LunarTelescope:LuaTable;

import :LuaStateData;

namespace LT {

	template<typename... ARGS>
	void push_args(lua_State* state, ARGS... args);

	// To be used when passing table as argument or value to set variable
	export struct LUA_TABLE_ARG {};

	export class LuaTable
	{
	public:
		LuaTable(const LuaTable& table);
		~LuaTable();

		LuaTable(LuaTable&& table);

		LuaTable& operator=(LuaTable&& table);

		template<typename K, typename V>
		std::optional<V> get_field(const K& key);

		bool is_global() const { return m_Identifier.has_value(); }

	private:
		// Creates a LuaTable based on a global table with thee given name
		// Throws if name is not a global table
		LuaTable(lua_State* state, const std::string& name);
		// Creates a stack based LuaTable around the table currently on top of the stack
		// Throws if the top of the stack does not have a table
		LuaTable(lua_State* state);

		int get_stack_table_index() const;
		std::intptr_t get_stack_map_key() const;

		lua_State* m_State = nullptr;
		LuaStateData* m_StateData = nullptr;
		std::optional<std::string> m_Identifier;

		friend class LuaState;

		template<typename... ARGS>
		friend void push_args(lua_State* state, ARGS... args);
	};

	template<typename K, typename V>
	std::optional<V> LuaTable::get_field(const K& key)
	{
		int tableLocation = -1;
		// Global table
		if (m_Identifier.has_value())
		{
			// Push table on the top of the stack
			lua_getglobal(m_State, m_Identifier->c_str());
			// Check if table is still valid
			if (!lua_istable(m_State, -1))
			{
				throw std::logic_error(std::format("Global table {} is no longer a table", *m_Identifier));
			}
		} // Stack based table
		else
		{
			// If StackTablePositions should not be able to not have this as a valid key
			// Unless LuaStateData has been messed with by propositaly incorret use of the library
			tableLocation = m_StateData->StackTablePositions.at(reinterpret_cast<std::intptr_t>(this));
		}

		// Push key
		if constexpr (std::is_same<K, std::string>::value)
		{
			lua_pushstring(m_State, key.c_str());
		}
		else if constexpr (std::is_same<K, const char*>::value)
		{
			lua_pushstring(m_State, key);
		}
		else if constexpr (std::is_integral<K>::value)
		{
			lua_pushinteger(m_State, key);
		}

		// Pop key and push value
		lua_gettable(m_State, tableLocation - 1);

		std::optional<V> value = std::nullopt;
		if constexpr (std::is_same<V, bool>::value)
		{
			if (lua_isboolean(m_State, -1))
			{
				value = lua_toboolean(m_State, -1);
			}
		}
		else if constexpr (std::is_integral<V>::value)
		{
			if (lua_isinteger(m_State, -1))
			{
				value = static_cast<V>(lua_tointeger(m_State, -1));
			}
		}
		else if constexpr (std::is_floating_point<V>::value)
		{
			if (lua_isnumber(m_State, -1))
			{
				value = lua_tonumber(m_State, -1);
			}
		}
		else if constexpr (std::is_same<V, std::string>::value)
		{
			if (lua_isstring(m_State, -1))
			{
				value = std::string(lua_tostring(m_State, -1));
			}
		}
		else if constexpr (std::is_same<V, LuaTable>::value)
		{
			if (lua_istable(m_State, -1))
			{
				value.emplace(LuaTable(m_State));
				// Stack tables require the table ref to be at the top of the stack:
				
				// Clone retrieved table ref it so its not poped at the end of this method
				lua_pushvalue(m_State, -1);
				// If the owner table is global, swap the copied ref and the table position
				// So the expected values are poped, but leaves a ref to the table on top
				if (m_Identifier.has_value())
				{
					lua_replace(m_State, -3);
				}
			}
		}

		// If it's a global table, pop the field and the table, if its a stack table, only pop the value
		lua_pop(m_State, m_Identifier.has_value() ? 2 : 1);

		return value;
	}

}