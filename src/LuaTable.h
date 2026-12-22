#pragma once

#include "LuaStack.h"

extern "C" {
#include <lua.h>
}

#include <optional>
#include <variant>
#include <format>

namespace LT {

	class LuaTable
	{
	public:
		LuaTable() = default;
		LuaTable(const LuaTable& table) noexcept;
		LuaTable& operator=(const LuaTable& table) noexcept;
		~LuaTable() noexcept;

		LuaTable(LuaTable&& table) noexcept;
		LuaTable& operator=(LuaTable&& table) noexcept;

		template<typename K, typename V>
		[[nodiscard]] std::optional<V> get_field(const K& key);

		template<typename K, typename V>
		void set_field(const K& key, const V& value);

		[[nodiscard]] std::intptr_t get_id() const { return std::intptr_t(this); }

	private:
		LuaTable(LuaStack* stack);

		void push_to_stack() const;

		LuaStack* m_Stack = nullptr;

		friend class LuaState;
		friend class LuaStack;
	};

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
		push_to_stack();
		m_Stack->set_table_field(key, value);
		m_Stack->pop_from_stack(1);
	}

}

#include "LuaValue.h"