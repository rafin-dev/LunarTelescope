#include "LuaObjects.h"

#include <format>
#include <iostream>
#include <stdexcept>

namespace LT {
	
	LuaTable::LuaTable(const LuaTable& table) noexcept
	{
		m_Stack = table.m_Stack;
		table.push_to_stack();

		m_RefKey = m_Stack->insert_stack_object();
		m_Stack->pop_from_stack(1);
	}

	LuaTable& LuaTable::operator=(const LuaTable& table) noexcept
	{
		this->~LuaTable();

		m_Stack = table.m_Stack;

		table.push_to_stack();
		m_RefKey = m_Stack->insert_stack_object();
		m_Stack->pop_from_stack(1);

		return *this;
	}
	
	LuaTable::LuaTable(LuaTable&& table) noexcept
	{
		m_Stack = table.m_Stack;
		m_RefKey = table.m_RefKey;

		table.m_Stack = nullptr;
		table.m_RefKey = LUA_NOREF;
	}
	
	LuaTable& LuaTable::operator=(LuaTable&& table) noexcept
	{
		if (&table != this)
		{
			*this = std::move(table);
		}
		return *this;
	}
	
	LuaTable::LuaTable(LuaStack* stack)
	{
		m_Stack = stack;
		if (!m_Stack->check_type<LuaTable>(-1))
		{
			throw std::logic_error("Top of stack is not a Table");
		}

		m_RefKey = m_Stack->insert_stack_object();
	}

}