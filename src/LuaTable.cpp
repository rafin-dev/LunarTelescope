module;

extern "C" {
#include <lua.h>
#include <lauxlib.h>
}

#include <format>
#include <optional>
#include <string>
#include <stdexcept>
#include <iostream>

module LunarTelescope;

import :LuaTable;

namespace LT {
	
	LuaTable::LuaTable(const LuaTable& table)
	{
		m_Stack = table.m_Stack;
		table.push_to_stack();

		m_Stack->insert_stack_object(get_id());
	}

	LuaTable::~LuaTable()
	{
		// if table has been moved
		if (m_Stack == nullptr)
		{
			return;
		}

		m_Stack->remove_stack_object(get_id());

		m_Stack = nullptr;
	}
	
	LuaTable::LuaTable(LuaTable&& table)
	{
		m_Stack = table.m_Stack;
		m_Stack->move_stack_object(table.get_id(), get_id());

		table.m_Stack = nullptr;
	}
	
	LuaTable& LuaTable::operator=(LuaTable&& table)
	{
		*this = std::move(table);
		return *this;
	}
	
	LuaTable::LuaTable(LuaStack* stack)
	{
		m_Stack = stack;
		if (!m_Stack->check_type<LuaTypeTable>(-1))
		{
			throw std::logic_error("Top of stack is not a Table");
		}

		m_Stack->insert_stack_object(get_id());
	}

	void LuaTable::push_to_stack() const
	{
		m_Stack->push_stack_obj(get_id());
	}

}