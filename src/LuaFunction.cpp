#include "LuaObjects.h"
#include "LuaValue.h"

#include <iostream>

namespace LT {
	
	LuaFunction::LuaFunction(const LuaFunction& func) noexcept
	{
		m_Stack = func.m_Stack;

		func.push_to_stack();
		m_Stack->insert_stack_object(get_id());
		m_Stack->pop_from_stack(1);
	}

	LuaFunction& LuaFunction::operator=(const LuaFunction& func) noexcept
	{
		this->~LuaFunction();

		m_Stack = func.m_Stack;

		func.push_to_stack();
		m_Stack->insert_stack_object(get_id());
		m_Stack->pop_from_stack(1);

		return *this;
	}

	LuaFunction::LuaFunction(LuaFunction&& func) noexcept
	{
		m_Stack = func.m_Stack;
		try
		{
			m_Stack->move_stack_object(func.get_id(), get_id());
		}
		catch (std::exception e)
		{
			std::cerr << e.what() << std::endl;
			// Invalidate table for safety
			m_Stack = nullptr;
		}

		func.m_Stack = nullptr;
	}

	LuaFunction& LuaFunction::operator=(LuaFunction&& func) noexcept
	{
		if (&func != this)
		{
			*this = std::move(func);
		}
		return *this;
	}

	LuaValue LuaFunction::call_with_value(std::initializer_list<LuaValue> args)
	{
		return std::move((*this)());
	}

	LuaValue LuaFunction::operator()(std::initializer_list<LuaValue> args) const
	{
		push_to_stack();

		return std::move(m_Stack->call_top_of_stack_with_value(std::move(args)));
	}

	LuaFunction::LuaFunction(LuaStack* stack)
	{
		m_Stack = stack;
		if (!m_Stack->check_type<LuaFunction>(-1))
		{
			throw std::logic_error("Top of the stack is not a function");
		}

		m_Stack->insert_stack_object(get_id());
	}

}