#include "LuaObjects.h"

namespace LT {

	uint32_t MetaIndexBase::s_CurrentIndex = 0;

	LT::LuaUserData::LuaUserData(const LuaUserData& data) noexcept
	{
		m_Stack = data.m_Stack;
		
		data.push_to_stack();
		m_Stack->insert_stack_object(get_id());
		m_Stack->pop_from_stack(1);
	}

	LuaUserData& LuaUserData::operator=(const LuaUserData& data) noexcept
	{
		this->~LuaUserData();

		data.push_to_stack();
		m_Stack->insert_stack_object(get_id());
		m_Stack->pop_from_stack(1);

		return *this;
	}

	LuaUserData::LuaUserData(LuaUserData&& data) noexcept
	{
		m_Stack = data.m_Stack;
		try
		{
			m_Stack->move_stack_object(data.get_id(), get_id());
		}
		catch (std::exception e)
		{
			std::cerr << e.what() << std::endl;
			m_Stack = nullptr;
		}

		data.m_Stack = nullptr;
	}

	LuaUserData& LuaUserData::operator=(LuaUserData&& data) noexcept
	{
		if (&data != this)
		{
			*this = std::move(data);
		}
		return *this;
	}

	LuaUserData::LuaUserData(LuaStack* stack)
	{
		m_Stack = stack;
		if (!m_Stack->check_type<LuaUserData>(-1))
		{
			throw std::logic_error("Top of the stack is not a userdata");
		}

		m_Stack->insert_stack_object(get_id());
	}

}