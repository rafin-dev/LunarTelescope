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

	template<typename K>
	void push_key(lua_State* l, const K& key);

	export class LuaTable
	{
	public:
		LuaTable(const LuaTable& table);
		~LuaTable();

		LuaTable(LuaTable&& table);

		LuaTable& operator=(LuaTable&& table);

		template<typename K, typename V>
		std::optional<V> get_field(const K& key);

		template<typename K, typename V>
		void set_field(const K& key, const V& value);

		bool is_global() const { return m_Identifier.has_value(); }

		std::intptr_t get_id() const { return std::intptr_t(this); }

	private:
		// Creates a LuaTable based on a global table with thee given name
		// Throws if name is not a global table
		LuaTable(lua_State* state, const std::string& name);
		// Creates a stack based LuaTable around the table currently on top of the stack
		// Throws if the top of the stack does not have a table
		LuaTable(lua_State* state);

		int get_stack_table_index() const;
		std::intptr_t get_stack_map_key() const;

		// Only usable when the stack is "clean"
		void push_to_stack();

		lua_State* m_State = nullptr;
		LuaStateData* m_StateData = nullptr;
		std::optional<std::string> m_Identifier;

		friend class LuaState;
		friend class LuaStack;

		template<typename... ARGS>
		friend void push_args(lua_State* state, ARGS... args);
		
		template<typename K>
		friend void push_key(lua_State* l, const K& key);
	};

	template<typename K>
	void push_key(lua_State* l, const K& key)
	{
		if constexpr (std::is_same<K, std::string>::value)
		{
			lua_pushstring(l, key.c_str());
		}
		else if constexpr (std::is_same<K, const char*>::value)
		{
			lua_pushstring(l, key);
		}
		else if constexpr (std::is_integral<K>::value)
		{
			lua_pushinteger(l, key);
		}
		else if constexpr (std::is_floating_point<K>::value)
		{
			lua_pushnumber(l, key);
		}
		else if constexpr (std::is_same<K, LuaTable>::value)
		{
			// Cannot use "push_to_stack" since stack won't be clean when this is called
			if (key.is_global())
			{
				lua_getglobal(l, key.m_Identifier->c_str());
			}
			else
			{
				// Subtract index by one the account for tha table pushed before the key
				lua_pushvalue(l, key.get_stack_table_index() - 1);
			}
			if (!lua_istable(l, -1))
			{
				throw std::runtime_error("Table is no longer table");
			}
		}
		else
		{
			static_assert(false, "Invalid key type");
		}
	}

	template<typename K, typename V>
	std::optional<V> LuaTable::get_field(const K& key)
	{
		push_to_stack();

		// Push key
		push_key(m_State, key);

		// Pop key and push value
		lua_gettable(m_State, -2);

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
				// Swap the copied ref and the table position
				// So the expected values are poped, but leaves a ref to the table on top
				lua_replace(m_State, -3);
			}
		}

		// Pop the field and the table
		lua_pop(m_State, 2);

		return value;
	}

	template<typename K, typename V>
	void LuaTable::set_field(const K& key, const V& value)
	{
		push_to_stack();

		push_key(m_State, key);

		if constexpr (std::is_same<V, bool>::value)
		{
			lua_pushboolean(m_State, value);
		}
		else if constexpr (std::is_integral<V>::value)
		{
			lua_pushinteger(m_State, value);
		}
		else if constexpr (std::is_floating_point<V>::value)
		{
			lua_pushnumber(m_State, value);
		}
		else if constexpr (std::is_same<V, std::string>::value)
		{
			lua_pushstring(m_State, value.c_str());
		}
		else if constexpr (std::is_same<V, const char*>::value)
		{
			lua_pushstring(m_State, value);
		}
		else if constexpr (std::is_same<V, LuaTable>::value)
		{
			if (value.is_global())
			{
				lua_getglobal(m_State, value.m_Identifier->c_str());
			}
			else
			{
				lua_pushvalue(m_State, value.get_stack_table_index() - 2);
			}
		}
		else
		{
			static_assert(false, "Invalid field type");
		}

		lua_settable(m_State, -3);

		// pop table
		lua_pop(m_State, 1);
	}

}