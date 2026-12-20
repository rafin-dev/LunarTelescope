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

import :LuaStack;

namespace LT {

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

		std::intptr_t get_id() const { return std::intptr_t(this); }

	private:
		LuaTable(LuaStack* stack);

		void push_to_stack() const;

		LuaStack* m_Stack = nullptr;

		friend class LuaState;
		friend class LuaStack;
	};

	template<>
	void LuaStack::push_to_stack(const LuaTable& value)
	{
		push_stack_obj(value.get_id());
	}

	template<>
	std::optional<LuaTable> LuaStack::get_from_stack(int idx)
	{
		if (check_type<LuaTypeTable>(idx))
		{
			lua_pushvalue(m_State, idx);
			return std::move(LuaTable(this));
		}
		return std::nullopt;
	}

	template<typename K, typename V>
	std::optional<V> LuaTable::get_field(const K& key)
	{
		push_to_stack();
		auto field = m_Stack->get_table_field<K, V>(key);
		m_Stack->pop_from_stack(1);
		return std::move(field);
	}

	template<typename K, typename V>
	void LuaTable::set_field(const K& key, const V& value)
	{
		m_Stack->set_table_field(key, value);
	}

}