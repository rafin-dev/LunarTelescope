#pragma once

#include "LuaObject.h"
#include "LuaStack.h"

extern "C" {
#include <lua.h>
}

#include <optional>
#include <variant>
#include <format>

namespace LT {

	class LuaValue;

	class LuaTable : public LuaObject
	{
	public:
		LuaTable() = default;
		LuaTable(const LuaTable& table) noexcept;
		LuaTable& operator=(const LuaTable& table) noexcept;
		~LuaTable() noexcept override;

		LuaTable(LuaTable&& table) noexcept;
		LuaTable& operator=(LuaTable&& table) noexcept;

		template<LuaTypeOrValue K, LuaType V>
		[[nodiscard]] std::optional<V> get_field(const K& key);

		template<LuaTypeOrValue K>
		[[nodiscard]] LuaValue get_field_as_value(const K& key);

		template<LuaTypeOrValue K, LuaTypeOrValue V>
		void set_field(const K& key, const V& value);

	private:
		LuaTable(LuaStack* stack);

		void push_to_stack() const;

		LuaStack* m_Stack = nullptr;

		friend class LuaState;
		friend class LuaStack;
	};

	template<LuaTypeOrValue K, LuaType V>
	std::optional<V> LuaTable::get_field(const K& key)
	{
		push_to_stack();
		auto field = m_Stack->get_table_field<K, V>(key);
		m_Stack->pop_from_stack(1);
		return std::move(field);
	}

	template<LuaTypeOrValue K>
	LuaValue LuaTable::get_field_as_value(const K& key)
	{
		push_to_stack();
		LuaValue field = m_Stack->get_table_field_as_value(key);
		m_Stack->pop_from_stack(1);

		return std::move(field);
	}

	template<LuaTypeOrValue K, LuaTypeOrValue V>
	void LuaTable::set_field(const K& key, const V& value)
	{
		push_to_stack();
		m_Stack->set_table_field(key, value);
		m_Stack->pop_from_stack(1);
	}

}

#include "LuaValue.h"