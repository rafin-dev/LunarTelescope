#include "LuaTable.h"

#include <format>
#include <iostream>
#include <stdexcept>

namespace LT {
	
	LuaTable::LuaTable(const LuaTable& table) noexcept
	{
		m_Stack = table.m_Stack;
		table.push_to_stack();

		m_Stack->insert_stack_object(get_id());
		m_Stack->pop_from_stack(1);
	}

	LuaTable& LuaTable::operator=(const LuaTable& table) noexcept
	{
		m_Stack->remove_stack_object(get_id());

		table.push_to_stack();
		m_Stack->insert_stack_object(get_id());
		m_Stack->pop_from_stack(1);

		return *this;
	}

	LuaTable::~LuaTable() noexcept
	{
		// if table has been moved
		if (m_Stack == nullptr)
		{
			return;
		}

		try
		{
			m_Stack->remove_stack_object(get_id());
		}
		catch (std::exception e)
		{
			std::cerr << e.what() << std::endl;
		}
		m_Stack = nullptr;
	}
	
	LuaTable::LuaTable(LuaTable&& table) noexcept
	{
		m_Stack = table.m_Stack;
		try
		{
			m_Stack->move_stack_object(table.get_id(), get_id());
		}
		catch (std::exception e)
		{
			std::cerr << e.what() << std::endl;
			// Invalidate table for safety
			m_Stack = nullptr;
		}

		table.m_Stack = nullptr;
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

		m_Stack->insert_stack_object(get_id());
	}

	void LuaTable::push_to_stack() const
	{
		m_Stack->push_stack_obj(get_id());
	}

}